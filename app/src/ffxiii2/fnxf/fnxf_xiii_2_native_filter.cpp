// fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native of 2026-12-06 for FF XIII-2. LR's sub_82D918E8 is FF XIII-2's sub_82BAF138,
// instruction for instruction (only the addresses of its constants differ, their values do not). Proven against FF XIII-2's
// generated code under qemu-aarch64: _claude/native_audio in this repo. The text below is LR's with FF XIII-2's
// addresses; its profile figures are LR's.
// fnxf_xiii_lr (2026-12-06, here fnxf_xiii_2_native_filter): the hook of the game's sub_82BAF138 (its audio engine thread).
// What it does and the native loop: fnxf_xiii_2_native_filter.h.
//
// Proof (tools/native_audio/run_filter.sh, 2026-12-06): the console build's machine code of the game's function (run in
// place in an image of the Switch ELF's segments) and the native path on two guest memories filled alike, under
// qemu-aarch64, 20,000 trials, 10.5 M samples, the six modes and two that do nothing, 1 to 8 channels, the output the
// input or apart. With every operation rounded to float as the console does (kExact, the proof's only): the same bits
// (output, states, store cards; NaN inputs aside, which payload comes through). The form used (double, the states held
// in registers): the output's difference 130.0 dB below the signal (the worst call 112.8 dB), the states' 157.3 dB.
#include "fnxf_xiii_2_native_filter.h"
#include <atomic>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/system/xmemory.h>

#include <fmt/format.h>

#include "fnxf_xiii_2_native_audio_verify.h"

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_filter, true, "fnxf_xiii_2",
                    "The game's channel filter sub_82BAF138 (state-variable / one-pole) as a native loop: the states "
                    "held in double for the whole call (not the same bits: differences far below a sample's last bit)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#if defined(__aarch64__)
REX_EXTERN(__imp__sub_82BAF138);

extern "C" REX_FUNC(sub_82BAF138) {
  namespace nn = fnxf_xiii_2::native_filter;
  static std::atomic<int8_t> on_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool on = rex::OnceFlag(on_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_native_filter)); });
  nn::Call c;
  if (!on || !nn::Decode(ctx, base, c)) {
    __imp__sub_82BAF138(ctx, base);
    return;
  }
  if (fnxf_xiii_2::native_audio_verify::On()) {  // the game's function runs; the native one is compared
    static fnxf_xiii_2::native_audio_verify::Stats st;
    fnxf_xiii_2::native_audio_verify::Check(
        "filter", st, ctx, base, {{c.out, c.frames * c.channels * 4}, {c.in, c.frames * c.channels * 4}, {c.low, c.channels * 4}, {c.band, c.channels * 4}},
        [](auto &x, uint8_t *b) { __imp__sub_82BAF138(x, b); }, [&](auto &m) { (void)m; nn::Run<true>(base, c); return false; },
        [&] { return fmt::format("in {:08X} out {:08X} channels {} frames {} mode {}", c.in, c.out, c.channels, c.frames, c.mode); });
    return;
  }
  nn::Run(base, c);
  nn::MarkWrites(c, [base](uint32_t ea, uint32_t length) { rex::memory::MarkStoreCardsAt(base, ea, length); });
}
#endif  // __aarch64__
