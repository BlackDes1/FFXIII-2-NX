// fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native of 2026-12-06 for FF XIII-2. LR's sub_82D7BEB8 is FF XIII-2's sub_82B99580,
// instruction for instruction (only the addresses of its constants differ, their values do not). Proven against FF XIII-2's
// generated code under qemu-aarch64: _claude/native_audio in this repo. The text below is LR's with FF XIII-2's
// addresses; its profile figures are LR's.
// fnxf_xiii_lr (2026-12-06, here fnxf_xiii_2_native_pan): the hook of the game's sub_82B99580, a mono source mixed into six
// output channels with stepping gains (its audio engine thread). What it does and the native loop:
// fnxf_xiii_2_native_pan.h.
//
// Proof (tools/native_audio/run_pan.sh, 2026-12-06): the console build's machine code of the game's function (run in
// place in an image of the Switch ELF's segments, so its shuffle tables are where its code looks) and the native path
// on two guest memories filled alike, under qemu-aarch64: 100,000 trials, 6.36 M frames, 0 to 259 frames a call,
// stored and added, the output 16-byte aligned or 8 off, with and without deltas, ordinary values, denormals,
// infinities, NaNs, any bit pattern: the same bits everywhere (output, descriptor, gains, store cards) but for 2,994
// words where both are NaN with another payload (the operand order GCC gave the console build's multiplies).
#include "fnxf_xiii_2_native_pan.h"
#include <atomic>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/system/xmemory.h>

#include <fmt/format.h>

#include "fnxf_xiii_2_native_audio_verify.h"

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_pan, true, "fnxf_xiii_2",
                    "The game's six-channel mix sub_82B99580 as a native NEON loop (the same bits)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#if defined(__aarch64__)
REX_EXTERN(__imp__sub_82B99580);

extern "C" REX_FUNC(sub_82B99580) {
  namespace np = fnxf_xiii_2::native_pan;
  static std::atomic<int8_t> on_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool on = rex::OnceFlag(on_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_native_pan)); });
  np::Call c;
  if (!on || !np::Decode(ctx, base, c)) {
    __imp__sub_82B99580(ctx, base);
    return;
  }
  if (fnxf_xiii_2::native_audio_verify::On()) {  // the game's function runs; the native one is compared
    static fnxf_xiii_2::native_audio_verify::Stats st;
    fnxf_xiii_2::native_audio_verify::Check(
        "pan", st, ctx, base, {{c.out, c.count * 24 + 64}, {c.in, c.count * 4}},
        [](auto &x, uint8_t *b) { __imp__sub_82B99580(x, b); }, [&](auto &m) { (void)m; np::Run(base, c); return false; },
        [&] { return fmt::format("out {:08X} in {:08X} frames {} add {}", c.out, c.in, c.count, c.add); });
    return;
  }
  np::Run(base, c);
  np::MarkWrites(c, [base](uint32_t ea, uint32_t length) { rex::memory::MarkStoreCardsAt(base, ea, length); });
}
#endif  // __aarch64__
