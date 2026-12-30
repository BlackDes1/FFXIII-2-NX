// fnxf_xiii_2 (2026-12-20): the effect workers' key-track walk, sub_828E2BA8, as native code (its three helpers
// sub_828E2B50 / sub_828E2B18 / sub_828E2B70 inlined). The hook: fnxf_xiii_2_native_effect_tracks.cpp. FF XIII-LR's
// sub_82C76D00 is the same function instruction for instruction except that FF XIII-2's has no stack cookie and its
// stack temporaries sit at other offsets; this file is LR's native of the same day (fnxf_xiii_lr_native_effect_tracks.h
// there) with FF XIII-2's addresses, offsets and return addresses. In FF XIII-2's memtrace census it was the effect
// workers' (threads 12-15) hottest function: 27 % of their model time, 79 % of it waiting for memory.
//
// What the function does. r3 is a track set (+4: the tracks' tables, +16: an array of pointers to the tracks' objects,
// 384 bytes apart in memory), r4 the effect's record (+0: a header with the number of tracks at +8; +8: the effect type,
// whose byte +1 bit 3 and bit 4 are flags and whose words +32 / +36 are the two functions it calls; +12: a word that
// selects the "objects with a word at +40" form; +36: a byte the functions get), r5 a time offset, r6 the current
// time. For each track: its key count (sub_82C76C58), its current key (the object's halfword +24, negative: not
// started) and the keys passed since the last call (+28); every key whose time (sub_82C76C20) is not after the current
// time is passed with the type's +36 function (the previous key's value and this key's, sub_82C76C78, and the time
// between them), then the type's +32 function evaluates the track at the current time (the object's float +20: the time
// since the current key). The functions are game code (indirect calls, as the game makes them).
//
// The four forms of the game's code (selector word zero or not, flag bit 3 clear or set) are four functions here, each
// the game's instructions in order: the same guest loads and stores (the stack slots the called functions get pointers
// to, the conversions' temporaries included, the store cards as the generated code marks them),
// the same values in the context's volatile registers (r3..r10, f1, f6..f13), lr and the flush mode at every call, and
// at the return (FF XIII-2's function makes no call at its end, so the helpers' return addresses are set too: the last
// one is the lr it returns with when its last tracks call no type function). What changes: the helpers are inlined,
// the guest's saved and loop registers are C++ locals, and at the start the objects of the first eight tracks (the
// game reads all their pointers) are prefetched, so the misses of
// the call's first loads and of its objects overlap instead of coming one after another (the memtrace census,
// 79 % of the function's time was waiting for memory, most of it the objects' halfword +24).
// The test: _claude/effect_tracks (qemu-aarch64, the generated function against this one, every call's context and the
// guest memory compared).
//
// Guest addresses in this file's code are written 0x828E'2C88u: tools/direct_calls.py takes any 8-digit 82/83 number
// in app/src's code for a hooked function's name. The called functions are named by their __imp__ names for the same
// reason.
#pragma once

#include <bit>
#include <cstdint>

REX_EXTERN(__imp__sub_828E6050);  // the type functions the generated code calls directly when the pointer is theirs
REX_EXTERN(__imp__sub_828E5F38);
REX_EXTERN(__imp__sub_828E6620);
REX_EXTERN(__imp__sub_828E98E0);

namespace fnxf_xiii_2::native_effect_tracks {

constexpr uint32_t kFunction = 0x828E'2BA8u;  // the census's name of the indirect call sites
constexpr uint32_t kKeysToPrefetch = 8;

// lfs f31,-31772(r11) and lfs f30,5008(r10): read-only constants (the generated code's REX_RO_CFG_F32 on the Switch)
inline double TimeScale() { return double(std::bit_cast<float>(0x3951B717u)); }
inline double Zero() { return double(std::bit_cast<float>(0u)); }

#define FX_STORE_U16_CARD(ea, v)               \
  do {                                         \
    const uint32_t fx_ea_ = (uint32_t)(ea);    \
    REX_STORE_U16(fx_ea_, (uint16_t)(v));      \
    REX_CARD(fx_ea_);                          \
  } while (0)
#define FX_STORE_U32_CARD(ea, v)               \
  do {                                         \
    const uint32_t fx_ea_ = (uint32_t)(ea);    \
    REX_STORE_U32(fx_ea_, (uint32_t)(v));      \
    REX_CARD(fx_ea_);                          \
  } while (0)
#define FX_STORE_F32(ea, d) REX_STORE_U32((ea), std::bit_cast<uint32_t>(float(d)))
// An indirect call as the generated code makes it (bctrl); with a promoted target, that function directly when the
// pointer is its address.
#define FX_CALL(target, site) REX_CALL_INDIRECT_FUNC_AT(kFunction, (site), (target))
#define FX_CALL_PROMOTED(target, site, address, imp)          \
  do {                                                        \
    const uint32_t fx_target_ = (uint32_t)(target);           \
    if (REX_PROMOTED_IS(fx_target_, (address))) [[likely]] {  \
      REX_PROMOTED_CALL((address), imp);                      \
      imp(ctx, base);                                         \
    } else {                                                  \
      FX_CALL(fx_target_, (site));                            \
    }                                                         \
  } while (0)

// sub_828E2B50: track r4's key count.
[[gnu::always_inline]] inline void KeyCount(PPCContext& __restrict ctx, uint8_t* base) {
  const uint64_t r11 = uint32_t(ctx.r4.u32 << 4);
  ctx.r10.u64 = REX_LOAD_U32(ctx.r3.u32 + 4);
  ctx.r9.u64 = REX_LOAD_U32(ctx.r10.u32 + 0);
  ctx.r10.u64 = REX_LOAD_U32(ctx.r9.u32 + 4);
  ctx.r8.u64 = ctx.r10.u64 + r11;
  ctx.r3.u64 = REX_LOAD_U16(ctx.r8.u32 + 12);
}

// sub_828E2B18: the time of track r4's key r5 (-1 past the last key).
[[gnu::always_inline]] inline void KeyTime(PPCContext& __restrict ctx, uint8_t* base) {
  ctx.r10.u64 = REX_LOAD_U32(ctx.r3.u32 + 4);
  uint64_t r11 = uint32_t(ctx.r4.u32 << 4);
  ctx.r9.u64 = REX_LOAD_U32(ctx.r10.u32 + 0);
  ctx.r10.u64 = REX_LOAD_U32(ctx.r9.u32 + 4);
  r11 = ctx.r10.u64 + r11;
  ctx.r8.u64 = REX_LOAD_U16(uint32_t(r11) + 12);
  if (ctx.r5.u32 < ctx.r8.u32) {
    r11 = REX_LOAD_U32(uint32_t(r11) + 4);
    ctx.r10.u64 = uint32_t(ctx.r5.u32 << 2);
    ctx.r3.u64 = REX_LOAD_U32(uint32_t(r11) + ctx.r10.u32);
  } else {
    ctx.r3.s64 = -1;
  }
}

// sub_828E2B70: the address of track r4's key r5's value.
[[gnu::always_inline]] inline void KeyValue(PPCContext& __restrict ctx, uint8_t* base) {
  uint64_t r11 = REX_LOAD_U32(ctx.r3.u32 + 4);
  ctx.r10.u64 = uint32_t(ctx.r4.u32 << 1);
  ctx.r9.u64 = uint32_t(ctx.r4.u32 << 4);
  ctx.r8.u64 = REX_LOAD_U32(uint32_t(r11) + 0);
  ctx.r7.u64 = REX_LOAD_U32(uint32_t(r11) + 28);
  ctx.r6.u64 = REX_LOAD_U32(ctx.r8.u32 + 4);
  ctx.r4.u64 = REX_LOAD_U16(ctx.r7.u32 + ctx.r10.u32);
  ctx.r3.s64 = ctx.r4.s16;
  r11 = REX_LOAD_U32(ctx.r6.u32 + ctx.r9.u32);
  ctx.r10.s64 = int64_t(ctx.r3.s32) * int64_t(ctx.r5.s32);
  r11 = REX_LOAD_U32(uint32_t(r11) + 0);
  ctx.r3.u64 = ctx.r10.u64 + r11;
}

// The values the four forms share.
struct Call {
  uint64_t r31;  // the track set
  uint64_t r25;  // the effect type
  uint64_t r21;  // the time offset
  uint64_t r20;  // the current time
  uint64_t r17;  // the tracks left
};

// The selector zero, flag bit 3 clear (the game's 828E2C20..828E2DA4): objects' functions get r1+80.
inline void FormA(PPCContext& __restrict ctx, uint8_t* base, Call c) {
  const double f30 = Zero(), f31 = TimeScale();
  uint64_t r30 = 0, r22 = 0;
  for (;;) {
    do {
      const uint64_t array = REX_LOAD_U32(uint32_t(c.r31) + 16);
      ctx.r4.u64 = r30;
      ctx.r3.u64 = c.r31;
      const uint64_t r27 = REX_LOAD_U32(uint32_t(r22) + uint32_t(array));
      const uint64_t r26 = uint64_t(int64_t(r27) + 32);
      ctx.lr = 0x828E'2C38u;
      KeyCount(ctx, base);
      ctx.r10.u64 = REX_LOAD_U16(uint32_t(r27) + 24);
      uint64_t r29 = ctx.r3.u32 & 0xFFFF;
      const int64_t key = ctx.r10.s16;
      uint64_t r23;
      if (int32_t(key) < 0) {
        if (int32_t(r29) == 0) break;
        FX_STORE_U16_CARD(uint32_t(r27) + 24, 0);
        ctx.r5.s64 = 0;
        ctx.r3.u64 = c.r31;
        r23 = 0;
        ctx.lr = 0x828E'2C68u;
        KeyValue(ctx, base);
        const uint32_t target = REX_LOAD_U32(uint32_t(c.r25) + 36);
        ctx.r5.u64 = ctx.r3.u64;
        ctx.fpscr.disableFlushMode();
        ctx.f1.f64 = f30;
        ctx.r4.u64 = ctx.r3.u64;
        ctx.r7.s64 = ctx.r1.s64 + 80;
        ctx.r3.u64 = r26;
        ctx.lr = 0x828E'2C88u;
        FX_CALL_PROMOTED(target, 0, 0x828E'6050u, __imp__sub_828E6050);
      } else {
        ctx.r10.u64 = REX_LOAD_U16(uint32_t(r27) + 28);
        REX_STORE_U16(uint32_t(r27) + 28, uint16_t(0));
        r23 = ctx.r10.u64 + uint64_t(key);
        FX_STORE_U16_CARD(uint32_t(r27) + 24, r23);
      }
      const int64_t r24 = int64_t(r29) - 1;
      uint64_t r28 = r23;
      if (int32_t(r23) < int32_t(r24)) {
        r29 = uint64_t(int64_t(r23) + 1);
        do {
          ctx.r5.u64 = r29;
          ctx.r4.u64 = r30;
          ctx.r3.u64 = c.r31;
          ctx.lr = 0x828E'2CC0u;
          KeyTime(ctx, base);
          ctx.r7.u64 = ctx.r3.u64;
          if (ctx.r3.s32 > int32_t(c.r20)) break;
          ctx.r5.s64 = int64_t(r29) - 1;
          ctx.r3.u64 = c.r31;
          ctx.lr = 0x828E'2CD8u;
          KeyTime(ctx, base);
          const uint64_t span = ctx.r7.u64 - ctx.r3.u64;
          ctx.r3.u64 = c.r31;
          ctx.r10.s64 = int32_t(span);
          REX_STORE_U64(ctx.r1.u32 + 88, ctx.r10.u64);
          ctx.fpscr.disableFlushMode();
          const uint64_t f0 = REX_LOAD_U64(ctx.r1.u32 + 88);
          ctx.f13.f64 = double(int64_t(f0));
          ctx.f12.f64 = double(float(ctx.f13.f64));
          ctx.f1.f64 = double(float(ctx.f12.f64 * f31));
          ctx.lr = 0x828E'2CFCu;
          KeyValue(ctx, base);
          const uint64_t previous = ctx.r3.u64;
          ctx.r5.u64 = r29;
          ctx.r4.u64 = r30;
          ctx.r3.u64 = c.r31;
          ctx.lr = 0x828E'2D10u;
          KeyValue(ctx, base);
          ctx.r9.u64 = REX_LOAD_U32(uint32_t(c.r25) + 36);
          ctx.r4.u64 = ctx.r3.u64;
          ctx.r3.u64 = r26;
          ctx.r5.u64 = previous;
          ctx.r7.s64 = ctx.r1.s64 + 80;
          ctx.lr = 0x828E'2D2Cu;
          FX_CALL(ctx.r9.u32, 1);
          r28 = uint64_t(int64_t(r28) + 1);
          r29 = uint64_t(int64_t(r29) + 1);
        } while (int32_t(r28) < int32_t(r24));
      }
      FX_STORE_U16_CARD(uint32_t(r27) + 28, r28 - r23);
      ctx.r5.u64 = r28;
      ctx.r4.u64 = r30;
      ctx.r3.u64 = c.r31;
      ctx.lr = 0x828E'2D54u;
      KeyTime(ctx, base);
      ctx.r9.u64 = c.r20 - ctx.r3.u64;
      ctx.r3.u64 = c.r31;
      ctx.r8.s64 = ctx.r9.s32;
      REX_STORE_U64(ctx.r1.u32 + 96, ctx.r8.u64);
      ctx.fpscr.disableFlushMode();
      const uint64_t f0 = REX_LOAD_U64(ctx.r1.u32 + 96);
      ctx.f13.f64 = double(int64_t(f0));
      ctx.f12.f64 = double(float(ctx.f13.f64));
      ctx.f1.f64 = double(float(ctx.f12.f64 * f31));
      ctx.lr = 0x828E'2D78u;
      KeyValue(ctx, base);
      ctx.fpscr.disableFlushMode();
      FX_STORE_U32_CARD(uint32_t(r27) + 20, std::bit_cast<uint32_t>(float(ctx.f1.f64)));
      ctx.r4.u64 = ctx.r3.u64;
      ctx.r6.s64 = ctx.r1.s64 + 80;
      ctx.r7.u64 = REX_LOAD_U32(uint32_t(c.r25) + 32);
      ctx.r3.u64 = r26;
      ctx.lr = 0x828E'2D94u;
      FX_CALL_PROMOTED(ctx.r7.u32, 2, 0x828E'5F38u, __imp__sub_828E5F38);
    } while (false);
    c.r17 = uint64_t(int64_t(c.r17) - 1);
    if (int32_t(c.r17) == 0) return;
    r30 = uint64_t(int64_t(r30) + 1);
    r22 = uint64_t(int64_t(r22) + 4);
  }
}

// The selector non-zero, flag bit 3 clear (828E3008..828E3198): only the objects whose word +40 is set; the functions
// get the object + 48.
inline void FormC(PPCContext& __restrict ctx, uint8_t* base, Call c) {
  const double f30 = Zero(), f31 = TimeScale();
  uint64_t r29 = 0, r22 = 0;
  for (;;) {
    do {
      const uint64_t array = REX_LOAD_U32(uint32_t(c.r31) + 16);
      const uint64_t r27 = REX_LOAD_U32(uint32_t(r22) + uint32_t(array));
      ctx.r10.u64 = REX_LOAD_U32(uint32_t(r27) + 40);
      if (ctx.r10.s32 == 0) break;
      ctx.r4.u64 = r29;
      ctx.r3.u64 = c.r31;
      const uint64_t r26 = uint64_t(int64_t(r27) + 48);
      ctx.lr = 0x828E'302Cu;
      KeyCount(ctx, base);
      const int64_t key = int16_t(REX_LOAD_U16(uint32_t(r27) + 24));
      uint64_t r30 = ctx.r3.u32 & 0xFFFF;
      uint64_t r23;
      if (int32_t(key) < 0) {
        if (int32_t(r30) == 0) break;
        FX_STORE_U16_CARD(uint32_t(r27) + 24, 0);
        ctx.r5.s64 = 0;
        ctx.r3.u64 = c.r31;
        r23 = 0;
        ctx.lr = 0x828E'305Cu;
        KeyValue(ctx, base);
        const uint32_t target = REX_LOAD_U32(uint32_t(c.r25) + 36);
        ctx.r5.u64 = ctx.r3.u64;
        ctx.fpscr.disableFlushMode();
        ctx.f1.f64 = f30;
        ctx.r4.u64 = ctx.r3.u64;
        ctx.r7.s64 = ctx.r1.s64 + 80;
        ctx.r3.u64 = r26;
        ctx.lr = 0x828E'307Cu;
        FX_CALL(target, 7);
      } else {
        ctx.r10.u64 = REX_LOAD_U16(uint32_t(r27) + 28);
        REX_STORE_U16(uint32_t(r27) + 28, uint16_t(0));
        r23 = ctx.r10.u64 + uint64_t(key);
        FX_STORE_U16_CARD(uint32_t(r27) + 24, r23);
      }
      const int64_t r24 = int64_t(r30) - 1;
      uint64_t r28 = r23;
      if (int32_t(r23) < int32_t(r24)) {
        r30 = uint64_t(int64_t(r23) + 1);
        do {
          ctx.r5.u64 = r30;
          ctx.r4.u64 = r29;
          ctx.r3.u64 = c.r31;
          ctx.lr = 0x828E'30B4u;
          KeyTime(ctx, base);
          ctx.r7.u64 = ctx.r3.u64;
          if (ctx.r3.s32 > int32_t(c.r20)) break;
          ctx.r5.s64 = int64_t(r30) - 1;
          ctx.r3.u64 = c.r31;
          ctx.lr = 0x828E'30CCu;
          KeyTime(ctx, base);
          const uint64_t span = ctx.r7.u64 - ctx.r3.u64;
          ctx.r3.u64 = c.r31;
          ctx.r10.s64 = int32_t(span);
          REX_STORE_U64(ctx.r1.u32 + 104, ctx.r10.u64);
          ctx.fpscr.disableFlushMode();
          const uint64_t f0 = REX_LOAD_U64(ctx.r1.u32 + 104);
          ctx.f13.f64 = double(int64_t(f0));
          ctx.f12.f64 = double(float(ctx.f13.f64));
          ctx.f1.f64 = double(float(ctx.f12.f64 * f31));
          ctx.lr = 0x828E'30F0u;
          KeyValue(ctx, base);
          const uint64_t previous = ctx.r3.u64;
          ctx.r5.u64 = r30;
          ctx.r4.u64 = r29;
          ctx.r3.u64 = c.r31;
          ctx.lr = 0x828E'3104u;
          KeyValue(ctx, base);
          ctx.r9.u64 = REX_LOAD_U32(uint32_t(c.r25) + 36);
          ctx.r4.u64 = ctx.r3.u64;
          ctx.r3.u64 = r26;
          ctx.r5.u64 = previous;
          ctx.r7.s64 = ctx.r1.s64 + 80;
          ctx.lr = 0x828E'3120u;
          FX_CALL(ctx.r9.u32, 8);
          r28 = uint64_t(int64_t(r28) + 1);
          r30 = uint64_t(int64_t(r30) + 1);
        } while (int32_t(r28) < int32_t(r24));
      }
      ctx.r5.u64 = r28;
      FX_STORE_U16_CARD(uint32_t(r27) + 28, r28 - r23);
      ctx.r4.u64 = r29;
      ctx.r3.u64 = c.r31;
      ctx.lr = 0x828E'3148u;
      KeyTime(ctx, base);
      ctx.r9.u64 = c.r20 - ctx.r3.u64;
      ctx.r3.u64 = c.r31;
      ctx.r8.s64 = ctx.r9.s32;
      REX_STORE_U64(ctx.r1.u32 + 96, ctx.r8.u64);
      ctx.fpscr.disableFlushMode();
      const uint64_t f0 = REX_LOAD_U64(ctx.r1.u32 + 96);
      ctx.f13.f64 = double(int64_t(f0));
      ctx.f12.f64 = double(float(ctx.f13.f64));
      ctx.f1.f64 = double(float(ctx.f12.f64 * f31));
      ctx.lr = 0x828E'316Cu;
      KeyValue(ctx, base);
      ctx.fpscr.disableFlushMode();
      FX_STORE_U32_CARD(uint32_t(r27) + 20, std::bit_cast<uint32_t>(float(ctx.f1.f64)));
      ctx.r4.u64 = ctx.r3.u64;
      ctx.r6.s64 = ctx.r1.s64 + 80;
      ctx.r7.u64 = REX_LOAD_U32(uint32_t(c.r25) + 32);
      ctx.r3.u64 = r26;
      ctx.lr = 0x828E'3188u;
      FX_CALL_PROMOTED(ctx.r7.u32, 9, 0x828E'98E0u, __imp__sub_828E98E0);
    } while (false);
    c.r17 = uint64_t(int64_t(c.r17) - 1);
    if (int32_t(c.r17) == 0) return;
    r29 = uint64_t(int64_t(r29) + 1);
    r22 = uint64_t(int64_t(r22) + 4);
  }
}

// The forms with flag bit 3 set: the functions get r1+112, five words: the byte +36, flag bit 4, and three floats
// (+120 / +124 the times this form keeps between the calls, +128 the time offset's). The two differ in the stack
// temporaries of the conversions and, like A and C, in which objects they take and what the functions get.
// The selector zero (828E2DCC..828E2FE0: B) or not (828E31BC..828E33DC: D), flag bit 3 set.
template <bool kD>
inline void FormBD(PPCContext& __restrict ctx, uint8_t* base, Call c) {
  constexpr uint32_t kFirstTmp = kD ? 104 : 96, kSpanTmp = kD ? 96 : 88, kOffsetTmp = kD ? 88 : 80,
                     kLastTmp = kD ? 80 : 104;
  constexpr uint32_t kLrFirst = kD ? 0x828E'323Cu : 0x828E'2E40u, kLrKey = kD ? 0x828E'3320u : 0x828E'2F24u,
                     kLrPassed = kD ? 0x828E'3358u : 0x828E'2F5Cu, kLrEvaluate = kD ? 0x828E'33CCu : 0x828E'2FD0u;
  constexpr unsigned kSiteFirst = kD ? 10 : 3, kSiteKey = kD ? 11 : 4, kSitePassed = kD ? 12 : 5,
                     kSiteEvaluate = kD ? 13 : 6;
  const double f30 = Zero(), f31 = TimeScale();
  uint64_t r29 = 0, r19 = 0;
  for (;;) {
    do {
      const uint64_t array = REX_LOAD_U32(uint32_t(c.r31) + 16);
      if constexpr (!kD) {
        ctx.r4.u64 = r29;
        ctx.r3.u64 = c.r31;
      }
      const uint64_t r23 = REX_LOAD_U32(uint32_t(r19) + uint32_t(array));
      if constexpr (kD) {
        ctx.r10.u64 = REX_LOAD_U32(uint32_t(r23) + 40);
        if (ctx.r10.s32 == 0) break;
        ctx.r4.u64 = r29;
        ctx.r3.u64 = c.r31;
      }
      const uint64_t r26 = uint64_t(int64_t(r23) + (kD ? 48 : 32));
      ctx.lr = (kD ? 0x828E'31E0u : 0x828E'2DE4u);
      KeyCount(ctx, base);
      int64_t key;
      if constexpr (kD) {
        key = int16_t(REX_LOAD_U16(uint32_t(r23) + 24));
      } else {
        ctx.r10.u64 = REX_LOAD_U16(uint32_t(r23) + 24);
        key = ctx.r10.s16;
      }
      uint64_t r30 = ctx.r3.u32 & 0xFFFF;
      uint64_t r22;
      if (int32_t(key) < 0) {
        if (int32_t(r30) == 0) break;
        FX_STORE_U16_CARD(uint32_t(r23) + 24, 0);
        ctx.r5.s64 = 0;
        ctx.r3.u64 = c.r31;
        r22 = 0;
        ctx.lr = (kD ? 0x828E'3210u : 0x828E'2E14u);
        KeyValue(ctx, base);
        ctx.fpscr.disableFlushMode();
        FX_STORE_F32(ctx.r1.u32 + 120, f30);
        FX_STORE_F32(ctx.r1.u32 + 124, f30);
        const uint32_t target = REX_LOAD_U32(uint32_t(c.r25) + 36);
        FX_STORE_F32(ctx.r1.u32 + 128, f30);
        ctx.r5.u64 = ctx.r3.u64;
        ctx.r4.u64 = ctx.r3.u64;
        ctx.f1.f64 = f30;
        ctx.r7.s64 = ctx.r1.s64 + 112;
        ctx.r3.u64 = r26;
        ctx.lr = kLrFirst;
        FX_CALL(target, kSiteFirst);
      } else {
        ctx.r10.u64 = REX_LOAD_U16(uint32_t(r23) + 28);
        REX_STORE_U16(uint32_t(r23) + 28, uint16_t(0));
        r22 = ctx.r10.u64 + uint64_t(key);
        FX_STORE_U16_CARD(uint32_t(r23) + 24, r22);
        ctx.fpscr.disableFlushMode();
        FX_STORE_F32(ctx.r1.u32 + 124, f30);
      }
      const int64_t r24 = int64_t(r30) - 1;
      REX_STORE_U64(ctx.r1.u32 + kFirstTmp, uint64_t(int64_t(int32_t(c.r21))));
      ctx.fpscr.disableFlushMode();
      {
        const uint64_t f0 = REX_LOAD_U64(ctx.r1.u32 + kFirstTmp);
        ctx.f13.f64 = double(int64_t(f0));
      }
      r30 = r22;
      ctx.f12.f64 = double(float(ctx.f13.f64));
      ctx.f11.f64 = double(float(ctx.f12.f64 * f31));
      FX_STORE_F32(ctx.r1.u32 + 128, ctx.f11.f64);
      if (int32_t(r22) < int32_t(r24)) {
        uint64_t r28;
        do {
          r28 = uint64_t(int64_t(r30) + 1);
          ctx.r4.u64 = r29;
          ctx.r5.u64 = r28;
          ctx.r3.u64 = c.r31;
          ctx.lr = (kD ? 0x828E'3294u : 0x828E'2E98u);
          KeyTime(ctx, base);
          const uint64_t r27 = ctx.r3.u64;
          if (ctx.r3.s32 > int32_t(c.r20)) break;
          ctx.fpscr.disableFlushMode();
          {
            const double f0 = double(REX_LOAD_F32(ctx.r1.u32 + 124));
            ctx.r5.u64 = r30;
            FX_STORE_F32(ctx.r1.u32 + 120, f0);
          }
          ctx.r3.u64 = c.r31;
          ctx.lr = (kD ? 0x828E'32B4u : 0x828E'2EB8u);
          KeyValue(ctx, base);
          const uint64_t r16 = ctx.r3.u64;
          ctx.r4.u64 = r29;
          ctx.r3.u64 = c.r31;
          ctx.lr = (kD ? 0x828E'32C4u : 0x828E'2EC8u);
          KeyTime(ctx, base);
          ctx.r10.u64 = r27 - ctx.r3.u64;
          ctx.r9.u64 = REX_LOAD_U32(uint32_t(c.r25) + 32);
          ctx.r8.u64 = (r27 - c.r20) + c.r21;
          ctx.r7.s64 = ctx.r10.s32;
          ctx.r6.s64 = ctx.r8.s32;
          REX_STORE_U64(ctx.r1.u32 + kSpanTmp, ctx.r7.u64);
          REX_STORE_U64(ctx.r1.u32 + kOffsetTmp, ctx.r6.u64);
          ctx.fpscr.disableFlushMode();
          ctx.f13.u64 = REX_LOAD_U64(ctx.r1.u32 + kSpanTmp);
          ctx.f12.u64 = REX_LOAD_U64(ctx.r1.u32 + kOffsetTmp);
          ctx.f11.f64 = double(ctx.f13.s64);
          ctx.f10.f64 = double(ctx.f12.s64);
          ctx.r4.u64 = r16;
          ctx.r6.s64 = ctx.r1.s64 + 112;
          ctx.f9.f64 = double(float(ctx.f11.f64));
          ctx.f8.f64 = double(float(ctx.f10.f64));
          ctx.r3.u64 = r26;
          const double f29 = double(float(ctx.f9.f64 * f31));
          ctx.f7.f64 = double(float(ctx.f8.f64 * f31));
          FX_STORE_F32(ctx.r1.u32 + 124, ctx.f7.f64);
          ctx.f1.f64 = f29;
          ctx.lr = kLrKey;
          FX_CALL(ctx.r9.u32, kSiteKey);
          ctx.fpscr.disableFlushMode();
          ctx.f6.f64 = double(REX_LOAD_F32(ctx.r1.u32 + 124));
          FX_STORE_F32(ctx.r1.u32 + 120, ctx.f6.f64);
          ctx.r5.u64 = r28;
          ctx.r4.u64 = r29;
          ctx.f1.f64 = f29;
          ctx.r3.u64 = c.r31;
          ctx.lr = (kD ? 0x828E'333Cu : 0x828E'2F40u);
          KeyValue(ctx, base);
          const uint32_t target = REX_LOAD_U32(uint32_t(c.r25) + 36);
          ctx.r4.u64 = ctx.r3.u64;
          ctx.r3.u64 = r26;
          ctx.r5.u64 = r16;
          ctx.r7.s64 = ctx.r1.s64 + 112;
          ctx.lr = kLrPassed;
          FX_CALL(target, kSitePassed);
          r30 = r28;
        } while (int32_t(r28) < int32_t(r24));
      }
      {
        const uint64_t passed = r30 - r22;
        ctx.fpscr.disableFlushMode();
        const double f0 = double(REX_LOAD_F32(ctx.r1.u32 + 124));
        FX_STORE_F32(ctx.r1.u32 + 120, f0);
        ctx.r5.u64 = r30;
        FX_STORE_U16_CARD(uint32_t(r23) + 28, passed);
      }
      ctx.r4.u64 = r29;
      ctx.r3.u64 = c.r31;
      ctx.lr = (kD ? 0x828E'3384u : 0x828E'2F88u);
      KeyTime(ctx, base);
      ctx.r9.u64 = c.r20 - ctx.r3.u64;
      ctx.r3.u64 = c.r31;
      ctx.r8.s64 = ctx.r9.s32;
      REX_STORE_U64(ctx.r1.u32 + kLastTmp, ctx.r8.u64);
      ctx.fpscr.disableFlushMode();
      ctx.f13.u64 = REX_LOAD_U64(ctx.r1.u32 + kLastTmp);
      ctx.f12.f64 = double(ctx.f13.s64);
      ctx.f11.f64 = double(float(ctx.f12.f64));
      ctx.f1.f64 = double(float(ctx.f11.f64 * f31));
      ctx.lr = (kD ? 0x828E'33A8u : 0x828E'2FACu);
      KeyValue(ctx, base);
      ctx.fpscr.disableFlushMode();
      FX_STORE_U32_CARD(uint32_t(r23) + 20, std::bit_cast<uint32_t>(float(ctx.f1.f64)));
      ctx.r4.u64 = ctx.r3.u64;
      ctx.f10.f64 = double(REX_LOAD_F32(ctx.r1.u32 + 128));
      ctx.r6.s64 = ctx.r1.s64 + 112;
      ctx.r3.u64 = r26;
      ctx.r7.u64 = REX_LOAD_U32(uint32_t(c.r25) + 32);
      FX_STORE_F32(ctx.r1.u32 + 124, ctx.f10.f64);
      ctx.lr = kLrEvaluate;
      if constexpr (kD)
        FX_CALL(ctx.r7.u32, kSiteEvaluate);
      else
        FX_CALL_PROMOTED(ctx.r7.u32, kSiteEvaluate, 0x828E'6620u, __imp__sub_828E6620);
    } while (false);
    c.r17 = uint64_t(int64_t(c.r17) - 1);
    if (int32_t(c.r17) == 0) return;
    r29 = uint64_t(int64_t(r29) + 1);
    r19 = uint64_t(int64_t(r19) + 4);
  }
}

// The objects of the first tracks into the cache (their pointers are the ones the loop reads first; the game reads
// every pointer up to the count, so these reads are the game's own). Their halfwords +20..+28 and, in the selector's
// form, the word +40.
[[gnu::always_inline]] inline void PrefetchObjects(uint8_t* base, uint32_t set, uint32_t count) {
  const uint32_t array = REX_LOAD_U32(set + 16);
  const uint32_t n = count < kKeysToPrefetch ? count : kKeysToPrefetch;
  for (uint32_t i = 0; i < n; ++i) {
    const uint32_t object = REX_LOAD_U32(array + 4 * i);
    __builtin_prefetch(REX_RAW_ADDR(object + 20), 1, 3);
    __builtin_prefetch(REX_RAW_ADDR(object + 44), 1, 3);
  }
}

// sub_828E2BA8.
inline void Run(PPCContext& __restrict ctx, uint8_t* base) {
  // the prologue: lr of the register save's call (the generated code keeps it; the save itself is not made), f29..f31
  // saved (the generated code stores its zeroed locals), the frame (304 bytes) and its back chain
  ctx.lr = 0x828E'2BB0u;
  ctx.fpscr.disableFlushMode();
  REX_STORE_U64(ctx.r1.u32 + -160, uint64_t(0));
  REX_STORE_U64(ctx.r1.u32 + -152, uint64_t(0));
  REX_STORE_U64(ctx.r1.u32 + -144, uint64_t(0));
  {
    const uint32_t ea = -304 + ctx.r1.u32;
    REX_STORE_U32(ea, ctx.r1.u32);
    ctx.r1.u32 = ea;
  }
  const uint32_t header = REX_LOAD_U32(ctx.r4.u32 + 0);
  Call c;
  c.r31 = ctx.r3.u64;
  c.r21 = ctx.r5.u64;
  c.r20 = ctx.r6.u64;
  c.r17 = REX_LOAD_U16(header + 8);
  if (int32_t(c.r17) > 0) {
    PrefetchObjects(base, uint32_t(c.r31), uint32_t(c.r17));
    c.r25 = REX_LOAD_U32(ctx.r4.u32 + 8);
    ctx.r10.u64 = REX_LOAD_U32(ctx.r4.u32 + 12);
    const bool on_word_40 = ctx.r10.s32 != 0;
    const uint32_t byte36 = REX_LOAD_U8(ctx.r4.u32 + 36);
    ctx.r10.u64 = REX_LOAD_U8(uint32_t(c.r25) + 1);
    ctx.r9.u64 = ctx.r10.u32 & 0x8u;
    if (ctx.r9.u32 == 0) {
      REX_STORE_U32(ctx.r1.u32 + 80, byte36);
      ctx.r10.s64 = -2112946176;  // lis r10,-32241 (for the constant above)
      if (on_word_40)
        FormC(ctx, base, c);
      else
        FormA(ctx, base, c);
    } else {
      REX_STORE_U32(ctx.r1.u32 + 112, byte36);
      REX_STORE_U32(ctx.r1.u32 + 116, (ctx.r10.u32 >> 4) & 0x1u);
      ctx.r10.s64 = -2112946176;
      if (on_word_40)
        FormBD<true>(ctx, base, c);
      else
        FormBD<false>(ctx, base, c);
    }
  }
  // the epilogue: the frame gone
  ctx.r1.s64 = ctx.r1.s64 + 304;
  ctx.fpscr.disableFlushMode();
}

#undef FX_STORE_U16_CARD
#undef FX_STORE_U32_CARD
#undef FX_STORE_F32
#undef FX_CALL
#undef FX_CALL_PROMOTED

}  // namespace fnxf_xiii_2::native_effect_tracks
