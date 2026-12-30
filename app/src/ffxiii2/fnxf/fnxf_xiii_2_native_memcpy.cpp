// fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native of 2026-12-06 for FF XIII-2. LR's sub_82D3DE70 is FF XIII-2's sub_82B62AC0,
// instruction for instruction (only the addresses of its constants differ, their values do not). Proven against FF XIII-2's
// generated code under qemu-aarch64: _claude/native_audio in this repo. The text below is LR's with FF XIII-2's
// addresses; its profile figures are LR's.
// fnxf_xiii_lr (2026-12-06, here fnxf_xiii_2_native_memcpy): the hook of the game's sub_82B62AC0, its XMemCpy-style forward copy.
// What it does: fnxf_xiii_2_native_memcpy.h.
//
// Proof (tools/native_audio/run_memcpy.sh, 2026-12-06): the console build's machine code of the game's function (run in
// place in an image of the Switch ELF's segments, its two helpers too) and the native path on two guest memories filled
// alike, under qemu-aarch64: 20,000 trials, 100.8 MB, 0 to 19,999 bytes a call, source and destination at every byte
// offset of 256: the same memory (the 1 KB after the destination included), r3 and store cards.
#include "fnxf_xiii_2_native_memcpy.h"
#include <atomic>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/system/xmemory.h>

#include <fmt/format.h>

#include "fnxf_xiii_2_native_audio_verify.h"

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_memcpy, true, "fnxf_xiii_2",
                    "The game's XMemCpy-style copy sub_82B62AC0 as memcpy (the same bytes; overlapping ranges are left "
                    "to the game's code)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_audio_verify, false, "fnxf_xiii_2",
                    "Diagnostic: the native audio functions (pan, resample, gain, upmix, filter, memcpy) checked against "
                    "the game's own with its data: the game's runs, the native one on the same input is compared word "
                    "for word, [naverify] lines (fnxf_xiii_2_native_audio_verify.h)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#if defined(__aarch64__)
REX_EXTERN(__imp__sub_82B62AC0);

extern "C" REX_FUNC(sub_82B62AC0) {
  namespace nm = fnxf_xiii_2::native_memcpy;
  static std::atomic<int8_t> on_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool on = rex::OnceFlag(on_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_native_memcpy)); });
  nm::Call c;
  if (!on || !nm::Decode(ctx, base, c)) {
    __imp__sub_82B62AC0(ctx, base);
    return;
  }
  if (fnxf_xiii_2::native_audio_verify::On()) {  // the game's function runs; the native one is compared
    static fnxf_xiii_2::native_audio_verify::Stats st;
    fnxf_xiii_2::native_audio_verify::Check(
        "memcpy", st, ctx, base, {{c.dst, c.n}, {c.src, c.n}},
        [](auto &x, uint8_t *b) { __imp__sub_82B62AC0(x, b); }, [&](auto &m) { (void)m; nm::Run(base, c); return true; },
        [&] { return fmt::format("dst {:08X} src {:08X} n {}", c.dst, c.src, c.n); });
    return;
  }
  nm::Run(base, c);
  nm::MarkWrites(c, [base](uint32_t ea, uint32_t length) { rex::memory::MarkStoreCardsAt(base, ea, length); });
}
#endif  // __aarch64__
