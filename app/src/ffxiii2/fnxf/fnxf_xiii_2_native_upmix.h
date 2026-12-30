// fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native of 2026-12-06 for FF XIII-2. LR's sub_82D7C2C8 is FF XIII-2's sub_82B99990,
// instruction for instruction (only the addresses of its constants differ, their values do not). Proven against FF XIII-2's
// generated code under qemu-aarch64: _claude/native_audio in this repo. The text below is LR's with FF XIII-2's
// addresses; its profile figures are LR's.
// fnxf_xiii_lr (2026-12-06, here for FF XIII-2): the game's sub_82B99990 in native code (fnxf_xiii_2_native_upmix). Its audio engine
// thread's stereo-to-six-channel mix: each output channel c = L * G[2c] + R * G[2c + 1] (twelve gains, each stepping by
// its delta every frame), stored or added to the output (24 bytes a frame). The descriptor (r3): +0 the stereo input,
// +4 the output, +8 the gains, +12 the deltas (0: none), +20 the input's samples (two a frame), +32 add (not 0) or
// store.
//
// The game's VMX code, one frame a pass: channels 0-3 as (L * g_L [+ the output]) + R * g_R, channels 4-5 likewise from
// two more vectors (whose lanes 2-3, the next frame's channels 0-1, are never stored), every gain vector stepped by its
// delta after its use; single frames until the output is 16-byte aligned (when there are more than 7 samples), then the
// rest, (samples - 1) / 2 + 1 frames (an odd count makes one frame more). A frame is loaded with lvlx, up to the next
// 16-byte boundary: one that crosses it (the input 4 bytes off 8) is read with its right sample 0. Without deltas it
// clears 96 bytes of its stack frame with memset. The same here with NEON in the same order: the same bits. Shared with
// tools/native_audio/test_upmix.cpp (the proof under qemu).
#pragma once
#include <arm_neon.h>

#include <cstdint>
#include <cstring>

namespace fnxf_xiii_2::native_upmix {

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
inline float32x4_t Load4(const uint8_t *p) { return vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(p))); }
inline void Store4(uint8_t *p, float32x4_t v) { vst1q_u8(p, vrev32q_u8(vreinterpretq_u8_f32(v))); }
inline float32x2_t Load2(const uint8_t *p) { return vreinterpret_f32_u8(vrev32_u8(vld1_u8(p))); }
inline void Store2(uint8_t *p, float32x2_t v) { vst1_u8(p, vrev32_u8(vreinterpret_u8_f32(v))); }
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
  uint32_t in, out, samples, add, stack, frames_total;
  bool deltas;
  float32x4_t gl, gr, gl45, gr45, dl, dr, dl45, dr45;  // the game's v63, v62, v61, v60 and v53, v54, v55, v56
};

// the frames the game's two loops run for this many samples and this output address
inline uint32_t Frames(uint32_t samples, uint32_t out) {
  uint32_t n = samples, frames = 0;
  if ((out & 0xC) && n > 7)
    do {
      n -= 2;
      out += 24;
      ++frames;
    } while (out & 0xC);
  if (n) frames += (n - 1) / 2 + 1;
  return frames;
}

template <typename Ctx>
inline bool Decode(const Ctx &ctx, const uint8_t *base, Call &c) {
  const uint32_t s = ctx.r3.u32;
  if (!OneView(s, 36)) return false;
  const uint8_t *hs = base + PhysOffset(s) + s;
  c.in = LoadU32(hs + 0); c.out = LoadU32(hs + 4); c.samples = LoadU32(hs + 20); c.add = LoadU32(hs + 32);
  c.stack = ctx.r1.u32;
  const uint32_t gp = LoadU32(hs + 8), dp = LoadU32(hs + 12);
  c.deltas = dp != 0;
  if ((c.out & 7) || (c.in & 3) || c.samples > 0x10000000u) return false;
  c.frames_total = Frames(c.samples, c.out);
  if (!OneView(gp, 48) || (dp && !OneView(dp, 48)) || !OneView(c.out, uint64_t(c.frames_total) * 24) ||
      !OneView(c.in, uint64_t(c.frames_total) * 8))
    return false;
  float g[12], d[12] = {};
  for (int i = 0; i < 12; ++i) g[i] = LoadF32(base + PhysOffset(gp) + gp + 4 * i);
  if (dp)
    for (int i = 0; i < 12; ++i) d[i] = LoadF32(base + PhysOffset(dp) + dp + 4 * i);
  auto next = [&](int i) { return dp ? float(double(g[i]) + double(d[i])) : g[i]; };  // the game's fadds
  const float gl[4] = {g[0], g[2], g[4], g[6]}, gr[4] = {g[1], g[3], g[5], g[7]};
  const float gl45[4] = {g[8], g[10], next(0), next(2)}, gr45[4] = {g[9], g[11], next(1), next(3)};
  const float dl[4] = {d[0], d[2], d[4], d[6]}, dr[4] = {d[1], d[3], d[5], d[7]};
  const float dl45[4] = {d[8], d[10], d[0], d[2]}, dr45[4] = {d[9], d[11], d[1], d[3]};
  c.gl = vld1q_f32(gl); c.gr = vld1q_f32(gr); c.gl45 = vld1q_f32(gl45); c.gr45 = vld1q_f32(gr45);
  c.dl = vld1q_f32(dl); c.dr = vld1q_f32(dr); c.dl45 = vld1q_f32(dl45); c.dr45 = vld1q_f32(dr45);
  return true;
}

inline void Run(uint8_t *base, const Call &c) {
  const uint8_t *hi = base + PhysOffset(c.in) + c.in;
  uint32_t in = c.in;
  uint8_t *ho = base + PhysOffset(c.out) + c.out;
  float32x4_t gl = c.gl, gr = c.gr, gl45 = c.gl45, gr45 = c.gr45;
  const bool add = c.add != 0;
  for (uint32_t f = c.frames_total; f; --f) {
    // the game's lvlx loads up to the next 16-byte boundary: a frame across it is read with R = 0
    const float32x4_t l = vdupq_n_f32(LoadF32(hi)), r = vdupq_n_f32((in & 0xF) == 12 ? 0.0f : LoadF32(hi + 4));
    hi += 8;
    in += 8;
    const float32x4_t rr = vmulq_f32(r, gr);      // v58
    float32x4_t ll = vmulq_f32(l, gl);            // v57
    float32x2_t ll45 = vget_low_f32(vmulq_f32(l, gl45));  // v59
    gl = vaddq_f32(gl, c.dl);
    const float32x2_t rr45 = vget_low_f32(vmulq_f32(r, gr45));  // v52
    gr = vaddq_f32(gr, c.dr); gl45 = vaddq_f32(gl45, c.dl45); gr45 = vaddq_f32(gr45, c.dr45);
    if (add) {
      ll45 = vadd_f32(ll45, Load2(ho + 16));
      ll = vaddq_f32(ll, Load4(ho));
    }
    Store4(ho, vaddq_f32(ll, rr));
    Store2(ho + 16, vadd_f32(ll45, rr45));
    ho += 24;
  }
}

// the store cards: the output, and without deltas the game's memset of its stack frame (r1 - 416 + 192, 96 bytes)
template <typename Mark>
inline void MarkWrites(const Call &c, Mark mark) {
  if (!c.deltas) mark(c.stack - 416 + 192, 96);
  if (c.frames_total) mark(c.out, c.frames_total * 24);
}

}  // namespace fnxf_xiii_2::native_upmix
