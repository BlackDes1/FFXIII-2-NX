// fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native of 2026-12-06 for FF XIII-2. LR's sub_82D7C6C0 is FF XIII-2's sub_82B99D88,
// instruction for instruction (only the addresses of its constants differ, their values do not). Proven against FF XIII-2's
// generated code under qemu-aarch64: _claude/native_audio in this repo. The text below is LR's with FF XIII-2's
// addresses; its profile figures are LR's.
// fnxf_xiii_lr (2026-12-06, here fnxf_xiii_2_native_gain): the hook of the game's sub_82B99D88 (its audio engine thread).
// What it does and the native loop: fnxf_xiii_2_native_gain.h.
//
// Proof (tools/native_audio/run_gain.sh, 2026-12-06): the console build's machine code of the game's function (run in
// place in an image of the Switch ELF's segments) and the native path on two guest memories filled alike, under
// qemu-aarch64: 50,000 trials, 3.19 M samples, 1, 2 and 4 channels, stored and added, with and without deltas, the
// output at every 4-byte offset of 64, ordinary values, denormals, infinities, NaNs, any bit pattern: the same bits
// (output, descriptor, gains, store cards) but for 190 words where both are NaN with another payload (the operand
// order GCC gave the console build's multiplies).
#include "fnxf_xiii_2_native_gain.h"
#include <atomic>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/system/xmemory.h>

#include <fmt/format.h>

#include "fnxf_xiii_2_native_audio_verify.h"

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_gain, true, "fnxf_xiii_2",
                    "The game's per-channel gain sub_82B99D88 as a native NEON loop (the same bits)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#if defined(__aarch64__)
REX_EXTERN(__imp__sub_82B99D88);

extern "C" REX_FUNC(sub_82B99D88) {
  namespace nn = fnxf_xiii_2::native_gain;
  static std::atomic<int8_t> on_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool on = rex::OnceFlag(on_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_native_gain)); });
  nn::Call c;
  if (!on || !nn::Decode(ctx, base, c)) {
    __imp__sub_82B99D88(ctx, base);
    return;
  }
  if (fnxf_xiii_2::native_audio_verify::On()) {  // the game's function runs; the native one is compared
    static fnxf_xiii_2::native_audio_verify::Stats st;
    fnxf_xiii_2::native_audio_verify::Check(
        "gain", st, ctx, base, {{c.out, c.count * 4 + 64}, {c.in, c.count * 4}},
        [](auto &x, uint8_t *b) { __imp__sub_82B99D88(x, b); }, [&](auto &m) { (void)m; nn::Run(base, c); return false; },
        [&] { return fmt::format("in {:08X} out {:08X} count {} add {}", c.in, c.out, c.count, c.add); });
    return;
  }
  nn::Run(base, c);
  nn::MarkWrites(c, [base](uint32_t ea, uint32_t length) { rex::memory::MarkStoreCardsAt(base, ea, length); });
}
#endif  // __aarch64__
