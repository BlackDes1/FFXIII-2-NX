// fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native of 2026-12-06 for FF XIII-2. LR's sub_82D8F278 is FF XIII-2's sub_82BACAC0,
// instruction for instruction (only the addresses of its constants differ, their values do not). Proven against FF XIII-2's
// generated code under qemu-aarch64: _claude/native_audio in this repo. The text below is LR's with FF XIII-2's
// addresses; its profile figures are LR's.
// fnxf_xiii_lr (2026-12-06, here fnxf_xiii_2_native_resample): the hook of the game's sub_82BACAC0 (its audio engine
// thread). What it does and the native loop: fnxf_xiii_2_native_resample.h.
//
// Proof (tools/native_audio/run_resample.sh, 2026-12-06): the console build's machine code of the game's function (run
// in place in an image of the Switch ELF's segments) and the native path on two guest memories filled alike, under
// qemu-aarch64: 20,000 trials (9,954 of them in place: the output over the 16-bit source), 3.1 M outputs, steps 0 to 4
// (1, 22050 / 48000 and 44100 / 48000 among them), fractions in [0, 1) and past a whole sample, 0 to 299 outputs a
// call: the same bits (output and the memory around it, the fraction written back, r3), every store card the game
// clears cleared. (The first version read and wrote four outputs at a time: in place it overwrote source samples the
// game's sixteen-output groups read first, and the game's audio glitched; 1,802 of 3,000 in-place trials differed.)
#include "fnxf_xiii_2_native_resample.h"
#include <atomic>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/system/xmemory.h>

#include <fmt/format.h>

#include "fnxf_xiii_2_native_audio_verify.h"

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_resample, true, "fnxf_xiii_2",
                    "The game's resampler sub_82BACAC0 (16-bit PCM to float, linear) as a native loop (the same bits)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#if defined(__aarch64__)
REX_EXTERN(__imp__sub_82BACAC0);

extern "C" REX_FUNC(sub_82BACAC0) {
  namespace nn = fnxf_xiii_2::native_resample;
  static std::atomic<int8_t> on_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool on = rex::OnceFlag(on_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_native_resample)); });
  nn::Call c;
  if (!on || !nn::Decode(ctx, base, c)) {
    __imp__sub_82BACAC0(ctx, base);
    return;
  }
  if (fnxf_xiii_2::native_audio_verify::On()) {  // the game's function runs; the native one is compared
    static fnxf_xiii_2::native_audio_verify::Stats st;
    fnxf_xiii_2::native_audio_verify::Check(
        "resample", st, ctx, base, {{c.out, c.count * 4 + 64}, {c.src, uint32_t((((c.frac + uint64_t(c.count) * c.step) >> 32) + 2) * 2)}, {c.frac_ea, 4}},
        [](auto &x, uint8_t *b) { __imp__sub_82BACAC0(x, b); }, [&](auto &m) { (void)m; m.r3.u64 = nn::Run(base, c); return true; },
        [&] { return fmt::format("src {:08X} out {:08X} count {} step {:016X} frac {:016X}", c.src, c.out, c.count, c.step, c.frac); });
    return;
  }
  ctx.r3.u64 = nn::Run(base, c);
  nn::MarkWrites(c, [base](uint32_t ea, uint32_t length) { rex::memory::MarkStoreCardsAt(base, ea, length); });
}
#endif  // __aarch64__
