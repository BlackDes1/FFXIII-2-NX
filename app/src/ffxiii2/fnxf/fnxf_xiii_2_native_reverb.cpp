// fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's native of 2026-12-06 for FF XIII-2. LR's sub_82D967B8 is FF XIII-2's sub_82BB4008,
// instruction for instruction (only the addresses of its constants differ, their values do not). Proven against FF XIII-2's
// generated code under qemu-aarch64: _claude/native_audio in this repo. The text below is LR's with FF XIII-2's
// addresses; its profile figures are LR's.
// fnxf_xiii_lr (2026-12-06, here fnxf_xiii_2_native_reverb): the hook of the game's reverb sub_82BB4008 (its audio engine
// thread). What the function does and the native loop: fnxf_xiii_2_native_reverb.h. The hook makes the
// game's two calls that prepare the first input (sub_82BB1160, sub_82BB0B88) as the game's code does, then runs the
// native loop instead of the game's.
//
// Proof (tools/native_audio/run_reverb.sh, 2026-12-06): the console build's machine code of the game's function (cut
// from the Switch ELF, its two calls through trampolines to stand-ins that change the input by their arguments) and the
// native path on two guest memories filled alike, under qemu-aarch64. With every operation rounded to float as the
// console does (the loop's kExact form, the proof's only): 2,000 trials, 447,695 samples, both settings of the late
// part, 0 to 1,024 samples a call: no bit differs (output, delay lines, every state word), every store card the game
// clears is cleared, the two calls' arguments the same. The form used (double, rounded to float only where a value goes
// to guest memory): 20,000 trials, 4.6 M samples: the output's difference 104.9 dB below the signal (the worst call
// 84.7 dB), the state's 157.1 dB; the ring indices and the cards the same.
#include "fnxf_xiii_2_native_reverb.h"
#include <atomic>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/xmemory.h>


REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_reverb, true, "fnxf_xiii_2",
                    "The game's reverb sub_82BB4008 as a native loop: its state held in registers for the whole call, "
                    "the arithmetic in double (not the same bits: differences far below a sample's last bit)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(fnxf_xiii_2_diag_native_reverb, false, "fnxf_xiii_2",
                    "Diagnostic: a [reverb] line every 5,000 calls: calls, samples, calls left to the game's code")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#if defined(__aarch64__)
REX_EXTERN(__imp__sub_82BB4008);
REX_EXTERN(sub_82BB1160);  // the first input from the second (r3 state, r4 second input, r5 first input, r6 samples)
REX_EXTERN(sub_82BB0B88);  // a filter over the first input (r3 state + 0x10030, r4 first input, r5 samples)

namespace {
namespace nr = fnxf_xiii_2::native_reverb;
std::atomic<uint64_t> g_calls{0}, g_samples{0}, g_left{0};
std::atomic<bool> g_said{false};
}  // namespace

extern "C" REX_FUNC(sub_82BB4008) {
  static std::atomic<int8_t> on_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool on = rex::OnceFlag(on_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_native_reverb)); });
  static std::atomic<int8_t> diag_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool diag = rex::OnceFlag(diag_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_diag_native_reverb)); });
  nr::Call c;
  if (!on || !nr::Decode(ctx, base, c)) {
    if (on && diag) g_left.fetch_add(1, std::memory_order_relaxed);
    __imp__sub_82BB4008(ctx, base);
    return;
  }
  if (!g_said.exchange(true))
    REXLOG_INFO("[reverb] native reverb (fnxf_xiii_2_native_reverb): {} samples in the first call, late part {}",
                c.count, nr::LoadU32(base + nr::PhysOffset(c.t) + c.t + 0x35AC8u) ? "off" : "on");
  ctx.r3.u64 = c.t;
  ctx.r4.u64 = c.b;
  ctx.r5.u64 = c.a;
  ctx.r6.u64 = c.count;
  sub_82BB1160(ctx, base);
  ctx.r3.u64 = c.t + 0x10030u;
  ctx.r4.u64 = c.a;
  ctx.r5.u64 = c.count;
  sub_82BB0B88(ctx, base);
  nr::Loop(base, c);
  nr::MarkWrites(c, [base](uint32_t ea, uint32_t length) { rex::memory::MarkStoreCardsAt(base, ea, length); });
  if (diag) {
    g_samples.fetch_add(c.count, std::memory_order_relaxed);
    const uint64_t calls = g_calls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (calls % 5000 == 0)
      REXLOG_INFO("[reverb] {} native calls, {} samples; {} calls left to the game's code", calls, g_samples.load(),
                  g_left.load());
  }
}
#endif  // __aarch64__
