// fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native of 2026-12-06 for FF XIII-2. LR's sub_82D918E8 is FF XIII-2's sub_82BAF138,
// instruction for instruction (only the addresses of its constants differ, their values do not). Proven against FF XIII-2's
// generated code under qemu-aarch64: _claude/native_audio in this repo. The text below is LR's with FF XIII-2's
// addresses; its profile figures are LR's.
// fnxf_xiii_lr (2026-12-06, here for FF XIII-2): the game's sub_82BAF138 in native code (fnxf_xiii_2_native_filter). Its audio engine
// thread's filter over interleaved channels, one state per channel: a state-variable filter (low / band / high / notch
// output, modes 0-3) or a one-pole low / high pass (modes 4, 5). The descriptor (r3): +0 the input, +4 the output (may
// be the input), +8 the low (one-pole: the) state per channel, +12 the band state per channel, +16 samples, +20
// channels, +24 the mode, +28 F, +32 Q (floats).
//   state-variable: h = (x - low) - Q * band; band' = band + F * h; low' = low + F * band'; out low' / band' / h / low' + h
//   one-pole low:   s' = x * F + s * (1 - F); out s'
//   one-pole high:  s' = s * (1 - F) + x * F; out x - s'
// The game's code rounds every operation to float and stores the states at every sample. Here the states are held in
// double for the whole call (stored once, as float, at the end) and the arithmetic is in double; only the outputs are
// rounded to float. kExact (the proof's only) rounds as the game does. Modes above 5 do nothing (as the game's code);
// no channels (the game's code traps on its division) and more than kMaxChannels are left to the game's code. Shared
// with tools/native_audio/test_filter.cpp (the proof under qemu).
#pragma once
#include <cstdint>
#include <cstring>

namespace fnxf_xiii_2::native_filter {

constexpr uint32_t kMaxChannels = 16;

inline uint32_t LoadU32(const uint8_t *p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return __builtin_bswap32(v);
}
inline float LoadF32(const uint8_t *p) {
  const uint32_t v = LoadU32(p);
  float f;
  std::memcpy(&f, &v, 4);
  return f;
}
inline void StoreF32(uint8_t *p, float f) {
  uint32_t v;
  std::memcpy(&v, &f, 4);
  v = __builtin_bswap32(v);
  std::memcpy(p, &v, 4);
}
// The host offset of a guest address, as the generated code's REX_PHYS_HOST_OFFSET: the 0xE0000000 view 4 KB on only on
// Windows and arm64 macOS; 0 on the Switch (an offset of 0x1000 there read and wrote 4 KB off: the XMA output at
// 0xE3F6xxxx, the audio glitches of 2026-12-06).
inline uint32_t PhysOffset(uint32_t ea) {
#if defined(_WIN32) || (defined(__APPLE__) && defined(__aarch64__))
  return ea >= 0xE0000000u ? 0x1000u : 0u;
#else
  (void)ea;
  return 0u;
#endif
}
inline bool OneView(uint32_t ea, uint64_t size) {
  if (!size) return true;
  const uint64_t end = uint64_t(ea) + size;
  if (end > 0x100000000ull) return false;
  return (ea >= 0xE0000000u) == (end - 1 >= 0xE0000000ull);
}
inline bool Apart(uint32_t a, uint64_t na, uint32_t b, uint64_t nb) {
  return !na || !nb || uint64_t(a) + na <= b || uint64_t(b) + nb <= a;
}

struct Call {
  uint32_t in, out, low, band, channels, frames, mode;
  float f, q;
};

template <typename Ctx>
inline bool Decode(const Ctx &ctx, const uint8_t *base, Call &c) {
  const uint32_t s = ctx.r3.u32;
  if (!OneView(s, 36)) return false;
  const uint8_t *hs = base + PhysOffset(s) + s;
  c.in = LoadU32(hs + 0); c.out = LoadU32(hs + 4); c.low = LoadU32(hs + 8); c.band = LoadU32(hs + 12);
  const uint32_t samples = LoadU32(hs + 16);
  c.channels = LoadU32(hs + 20); c.mode = LoadU32(hs + 24);
  c.f = LoadF32(hs + 28); c.q = LoadF32(hs + 32);
  if (c.channels == 0 || c.channels > kMaxChannels) return false;
  c.frames = samples / c.channels;
  if (c.mode > 5 || !c.frames) return true;  // the game's code does nothing
  const uint64_t bytes = uint64_t(c.frames) * c.channels * 4, sb = c.channels * 4;
  const bool svf = c.mode < 4;
  // the native loop holds the states in registers: they must not be the samples
  if ((c.in & 3) || (c.out & 3) || (c.low & 3) || (c.band & 3) || !OneView(c.in, bytes) || !OneView(c.out, bytes) ||
      !OneView(c.low, sb) || (svf && !OneView(c.band, sb)) || !Apart(c.low, sb, c.in, bytes) ||
      !Apart(c.low, sb, c.out, bytes) || (svf && (!Apart(c.band, sb, c.in, bytes) || !Apart(c.band, sb, c.out, bytes) ||
                                                  !Apart(c.band, sb, c.low, sb))))
    return false;
  // the input and the output the same buffer or apart (a sample is read before it is written in both)
  if (c.in != c.out && !Apart(c.in, bytes, c.out, bytes)) return false;
  return true;
}

template <bool kExact = false>
inline void Run(uint8_t *base, const Call &c) {
  if (c.mode > 5 || !c.frames) return;
  auto R = [](double x) -> double { if constexpr (kExact) return double(float(x)); else return x; };
  const uint8_t *hi = base + PhysOffset(c.in) + c.in;
  uint8_t *ho = base + PhysOffset(c.out) + c.out;
  uint8_t *hl = base + PhysOffset(c.low) + c.low, *hb = base + PhysOffset(c.band) + c.band;
  const uint32_t n = c.channels;
  const double F = c.f, Q = c.q, omF = R(1.0 - F);
  double low[kMaxChannels], band[kMaxChannels];
  for (uint32_t k = 0; k < n; ++k) low[k] = LoadF32(hl + 4 * k);
  if (c.mode < 4)
    for (uint32_t k = 0; k < n; ++k) band[k] = LoadF32(hb + 4 * k);
  const uint32_t mode = c.mode;
  for (uint32_t fr = 0; fr < c.frames; ++fr) {
    for (uint32_t k = 0; k < n; ++k) {
      const double x = LoadF32(hi + 4 * k);
      double out;
      if (mode < 4) {
        double h = R(x - low[k]);
        h = R(-__builtin_fma(band[k], Q, -h));  // fnmsubs: -(band * Q - h)
        const double b = R(__builtin_fma(h, F, band[k]));
        const double l = R(__builtin_fma(b, F, low[k]));
        band[k] = b;
        low[k] = l;
        out = mode == 0 ? l : mode == 1 ? b : mode == 2 ? h : R(l + h);
      } else if (mode == 4) {
        const double t = R(__builtin_fma(x, F, R(low[k] * omF)));
        low[k] = t;
        out = t;
      } else {
        const double t = R(__builtin_fma(low[k], omF, R(x * F)));
        low[k] = t;
        out = R(x - t);
      }
      StoreF32(ho + 4 * k, float(out));
    }
    hi += 4 * n;
    ho += 4 * n;
  }
  for (uint32_t k = 0; k < n; ++k) StoreF32(hl + 4 * k, float(low[k]));
  if (c.mode < 4)
    for (uint32_t k = 0; k < n; ++k) StoreF32(hb + 4 * k, float(band[k]));
}

template <typename Mark>
inline void MarkWrites(const Call &c, Mark mark) {
  if (c.mode > 5 || !c.frames) return;
  mark(c.out, c.frames * c.channels * 4);
  mark(c.low, c.channels * 4);
  if (c.mode < 4) mark(c.band, c.channels * 4);
}

}  // namespace fnxf_xiii_2::native_filter
