// fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native of 2026-12-06 for FF XIII-2. LR's sub_82D967B8 is FF XIII-2's sub_82BB4008,
// instruction for instruction (only the addresses of its constants differ, their values do not). Proven against FF XIII-2's
// generated code under qemu-aarch64: _claude/native_audio in this repo. The text below is LR's with FF XIII-2's
// addresses; its profile figures are LR's.
// fnxf_xiii_lr (2026-12-06, here for FF XIII-2): the game's reverb sub_82BB4008 (its audio engine thread's hottest function at the save,
// about 5.5 % of a core) in native code (fnxf_xiii_2_native_reverb). A mono reverb: per sample about forty delay
// lines, all-passes and one-pole filters over one state block (t, 0x35AD0 bytes). The console's code reloads and
// stores every index and filter state of that block at every sample (about 300 guest accesses a sample); here the
// state at fixed offsets is held in locals for the whole call (loaded once, the written ones stored once at the end)
// and only the delay lines and the in/out samples touch guest memory. Arithmetic in double throughout, the values
// rounded to float only where they go to guest memory (the game's code rounds every fadds / fmuls / fmadds to float).
// The loop itself is generated from the function's listing (tools/native_audio/gen_reverb.py:
// fnxf_xiii_2_native_reverb_loop.inc). Shared with tools/native_audio/test_reverb.cpp (the proof under qemu).
#pragma once
#include <cstdint>
#include <cstring>

namespace fnxf_xiii_2::native_reverb {

inline uint32_t LoadU32(const uint8_t *p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return __builtin_bswap32(v);
}
inline void StoreU32(uint8_t *p, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(p, &v, 4);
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
  StoreU32(p, v);
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"
#include "fnxf_xiii_2_native_reverb_loop.inc"
#pragma GCC diagnostic pop

constexpr uint32_t kStateSize = 0x35AD0;  // the block's last field: 0x35AC8 (the late part's switch)
// The small two-sample delays whose tap is chosen by the word at +8 (0: the last sample, 1: the one before). The
// native loop holds their samples in locals, so it takes the call only when every tap is 0 or 1.
constexpr uint32_t kTaps[] = {0x157a0, 0x157b4, 0x157d0, 0x19810, 0x1a870, 0x1a884, 0x1a8a0, 0x1e8e0, 0x299a0, 0x34a60};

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
// [ea, ea + size) in one view and not wrapping
inline bool OneView(uint32_t ea, uint64_t size) {
  const uint64_t end = uint64_t(ea) + size;
  if (end > 0x100000000ull) return false;
  return (ea >= 0xE0000000u) == (end - 1 >= 0xE0000000ull) || size == 0;
}

struct Call {
  uint32_t t, b, o, a, count;
  double step;
};

// The call's arguments (r3 the state, r4 the second input, r5 the output, r6 the first input, r7 samples, f1 the
// fade's step) and whether the native loop takes it.
template <typename Ctx>
inline bool Decode(const Ctx &ctx, const uint8_t *base, Call &c) {
  c.t = ctx.r3.u32; c.b = ctx.r4.u32; c.o = ctx.r5.u32; c.a = ctx.r6.u32; c.count = ctx.r7.u32; c.step = ctx.f1.f64;
  if (!c.count) return true;
  if (!OneView(c.t, kStateSize) || !OneView(c.a, uint64_t(c.count) * 4) || !OneView(c.b, uint64_t(c.count) * 4) ||
      !OneView(c.o, uint64_t(c.count) * 4))
    return false;
  const uint8_t *ht = base + PhysOffset(c.t);
  for (uint32_t s : kTaps)
    if (LoadU32(ht + c.t + s + 8) > 1) return false;
  return true;
}

// After the game's two calls of the first input's preparation (sub_82BB1160, sub_82BB0B88): the loop.
template <bool kExact = false>
inline void Loop(uint8_t *base, const Call &c) {
  const uint8_t *htc = base + PhysOffset(c.t);
  // the fade: the word at +0x35AC0 (as a float), from 0 when the step is above 0 (the game's fcmpu / ble)
  double ramp = double(LoadF32(htc + c.t + 0x35AC0u));
  if (c.step > 0.0) ramp = 0.0;
  if (!c.count) return;
  uint8_t *ht = base + PhysOffset(c.t), *ha = base + PhysOffset(c.a), *hb = base + PhysOffset(c.b),
          *ho = base + PhysOffset(c.o);
  // the late part's switch (+0x35AC8): read at every sample by the game, written by no one in the call
  if (LoadU32(ht + c.t + 0x35AC8u) == 0)
    ReverbLoop<true, kExact>(ht, ha, hb, ho, c.t, c.a, c.b, c.o, c.count, ramp, c.step);
  else
    ReverbLoop<false, kExact>(ht, ha, hb, ho, c.t, c.a, c.b, c.o, c.count, ramp, c.step);
}

// The store cards of what the loop wrote (the state block and the output), as the game's stores would.
template <typename Mark>
inline void MarkWrites(const Call &c, Mark mark) {
  if (!c.count) return;
  mark(c.t + 0x10060u, kStateSize - 0x10060u);
  mark(c.o, c.count * 4);
}

}  // namespace fnxf_xiii_2::native_reverb
