// fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native of 2026-12-06 for FF XIII-2. LR's sub_82D3DE70 is FF XIII-2's sub_82B62AC0,
// instruction for instruction (only the addresses of its constants differ, their values do not). Proven against FF XIII-2's
// generated code under qemu-aarch64: _claude/native_audio in this repo. The text below is LR's with FF XIII-2's
// addresses; its profile figures are LR's.
// fnxf_xiii_lr (2026-12-06, here for FF XIII-2): the game's sub_82B62AC0 in native code (fnxf_xiii_2_native_memcpy): its XMemCpy-style forward
// copy (r3 the destination, r4 the source, r5 bytes; returns r3), 62 call sites, the audio engine thread's among them.
// The game's code: under 16 bytes a doubleword, words (sub_82B506B8) and a byte loop stepping by a word of its data
// (0x82CCF8A8, 1); from 16 bytes VMX: an aligning store, dcbzl of whole destination lines before they are written (only
// lines the copy writes whole), 128 bytes a pass, an unaligned source through sub_82B6A9B0, a tail; it stores its permute
// vector at r1 + 96 of a 176-byte frame (so it clears the store card of that stack page).
// Here: memcpy when the two ranges are apart and the step word is 1 (else the game's code), the store cards of the
// destination and, from 16 bytes, of the stack page. The same bytes (tools/native_audio/test_memcpy.cpp).
#pragma once
#include <cstdint>
#include <cstring>

namespace fnxf_xiii_2::native_memcpy {

inline uint32_t LoadU32(const uint8_t *p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return __builtin_bswap32(v);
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
constexpr uint32_t kStepWord = 0x82CCF8A8u;

struct Call {
  uint32_t dst, src, n, stack;
};

template <typename Ctx>
inline bool Decode(const Ctx &ctx, const uint8_t *base, Call &c) {
  c.dst = ctx.r3.u32; c.src = ctx.r4.u32; c.n = ctx.r5.u32; c.stack = ctx.r1.u32;
  if (!OneView(c.dst, c.n) || !OneView(c.src, c.n)) return false;
  if (c.n && uint64_t(c.dst) < uint64_t(c.src) + c.n && uint64_t(c.src) < uint64_t(c.dst) + c.n) return false;
  return LoadU32(base + kStepWord) == 1;
}

inline void Run(uint8_t *base, const Call &c) {
  if (c.n) std::memcpy(base + PhysOffset(c.dst) + c.dst, base + PhysOffset(c.src) + c.src, c.n);
}

template <typename Mark>
inline void MarkWrites(const Call &c, Mark mark) {
  if (c.n) mark(c.dst, c.n);
  if (c.n >= 16) mark(c.stack - 176 + 96, 16);
}

}  // namespace fnxf_xiii_2::native_memcpy
