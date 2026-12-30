// fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native of 2026-12-06 for FF XIII-2. LR's sub_82D8F278 is FF XIII-2's sub_82BACAC0,
// instruction for instruction (only the addresses of its constants differ, their values do not). Proven against FF XIII-2's
// generated code under qemu-aarch64: _claude/native_audio in this repo. The text below is LR's with FF XIII-2's
// addresses; its profile figures are LR's.
// fnxf_xiii_lr (2026-12-06, here for FF XIII-2): the game's sub_82BACAC0 in native code (fnxf_xiii_2_native_resample). Its audio engine
// thread's linear-interpolating resampler: 16-bit big-endian PCM in, floats out. Arguments: r3 the source, r4 the
// output, r5 the output's samples, r6 a float (the position's fraction, read and written back), f1 the step (source
// samples a output sample). Returns the whole source samples it moved on (r3).
//
// The game's code: the step and the fraction made 32.32 fixed point (times 2^32 in double, fctidz); output k reads the
// two samples at the position frac + k * step's whole part (a, b; each converted to float and scaled by 2^-15) and
// takes a + (b - a) * f, f = (the position's low 32 bits >> 1) converted to float and scaled by 2^-31, the last two as
// one fused multiply-add (VMX vmaddfp). Sixteen outputs a pass, then four, then one (each group's source read before its
// outputs are written); the whole parts are summed in the
// address, the fractions in vector lanes (u32 adds) — all the same numbers as frac + k * step in 64 bits. At the end
// the fraction (the low 32 bits) back to *r6 as float(double(low) * 2^-32). Here the same values per output, four at a
// time with NEON: the same bits. Shared with tools/native_audio/test_resample.cpp (the proof under qemu).
#pragma once
#include <arm_neon.h>

#include <cmath>
#include <cstdint>
#include <cstring>

namespace fnxf_xiii_2::native_resample {

inline uint32_t LoadU32(const uint8_t *p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return __builtin_bswap32(v);
}
inline void StoreU32(uint8_t *p, uint32_t v) {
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

struct Call {
  uint32_t src, out, count, frac_ea;
  uint64_t step, frac;  // 32.32
};

template <typename Ctx>
inline bool Decode(const Ctx &ctx, const uint8_t *base, Call &c) {
  c.src = ctx.r3.u32; c.out = ctx.r4.u32; c.count = ctx.r5.u32; c.frac_ea = ctx.r6.u32;
  if (!OneView(c.frac_ea, 4) || (c.out & 3)) return false;
  uint32_t fb = LoadU32(base + PhysOffset(c.frac_ea) + c.frac_ea);
  float frac;
  std::memcpy(&frac, &fb, 4);
  // the game's fctidz of step * 2^32 and frac * 2^32 (in double): taken here when both are plain numbers in
  // [0, 2^40) (the source then spans less than 2^8 * count samples; anything else is left to the game's code)
  const double s = ctx.f1.f64 * 4294967296.0, f = double(frac) * 4294967296.0;
  if (!(s >= 0.0 && s < 1099511627776.0) || !(f >= 0.0 && f < 1099511627776.0)) return false;
  c.step = uint64_t(s);  // truncation, as fctidz
  c.frac = uint64_t(f);
  const uint64_t last = (c.frac + uint64_t(c.count) * c.step) >> 32;  // the last position's whole part
  if (last >= 0x40000000ull || !OneView(c.src, (last + 2) * 2) || !OneView(c.out, uint64_t(c.count) * 4)) return false;
  return true;
}

// returns the game's r3 (the whole source samples moved on)
inline uint32_t Run(uint8_t *base, const Call &c) {
  const uint8_t *hs = base + PhysOffset(c.src) + c.src;
  uint8_t *ho = base + PhysOffset(c.out) + c.out;
  uint64_t acc = c.frac;
  uint32_t k = 0;
  // A group of outputs: all its source samples read, then its outputs written. The game's groups (sixteen, then four
  // while (count & 12) lasts, then one), kept: the game resamples in place (the 16-bit source inside the float output),
  // so a write may land on source samples a later group reads.
  auto group = [&](uint32_t size) {
    int32_t a[16], b[16];
    uint32_t lo[16];
    for (uint32_t j = 0; j < size; ++j) {
      const uint8_t *p = hs + 2 * (acc >> 32);
      a[j] = int16_t(uint16_t(p[0] << 8 | p[1]));
      b[j] = int16_t(uint16_t(p[2] << 8 | p[3]));
      lo[j] = uint32_t(acc) >> 1;
      acc += c.step;
    }
    for (uint32_t j = 0; j < size; j += 4) {
      const float32x4_t fa = vcvtq_n_f32_s32(vld1q_s32(a + j), 15), fb = vcvtq_n_f32_s32(vld1q_s32(b + j), 15);
      const float32x4_t f = vcvtq_n_f32_u32(vld1q_u32(lo + j), 31);
      const float32x4_t r = vfmaq_f32(fa, vsubq_f32(fb, fa), f);
      if (size >= 4) {
        vst1q_u8(ho + 4 * (k + j), vrev32q_u8(vreinterpretq_u8_f32(r)));
      } else {
        uint32_t bits;
        const float r0 = vgetq_lane_f32(r, 0);
        std::memcpy(&bits, &r0, 4);
        StoreU32(ho + 4 * k, bits);
      }
    }
    k += size;
  };
  for (uint32_t g = c.count / 16; g; --g) group(16);
  for (uint32_t g = (c.count & 12) / 4; g; --g) group(4);
  for (uint32_t g = c.count & 3; g; --g) group(1);
  // the fraction back: with no output the game passes the whole 32.32 value, else its low 32 bits
  const uint64_t rest = c.count ? uint64_t(uint32_t(acc)) : acc;
  const float frac = float(double(rest) * 2.3283064365386963e-10);  // * 2^-32, then frsp
  uint32_t fbits;
  std::memcpy(&fbits, &frac, 4);
  StoreU32(base + PhysOffset(c.frac_ea) + c.frac_ea, fbits);
  return c.count ? uint32_t(acc >> 32) : 0u;
}

template <typename Mark>
inline void MarkWrites(const Call &c, Mark mark) {
  if (c.count) mark(c.out, c.count * 4);
  mark(c.frac_ea, 4);
}

}  // namespace fnxf_xiii_2::native_resample
