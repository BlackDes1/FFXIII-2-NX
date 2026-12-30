// fnxf_xiii_2 (2026-12-20): the effect workers' key-track walk (sub_828E2BA8, with its helpers) as native code:
// fnxf_xiii_2_native_effect_tracks.h, which says what it does and how it was checked. In FF XIII-2's memtrace
// census it was the effect workers' hottest function (27 % of their model time, 79 % of it waiting for memory).
//
// fnxf_xiii_2_native_effect_tracks off: the generated function, as before. AArch64 (the Switch) only.
// ffxiii2-nx: this file calls game code directly, so it is game code itself: the guest registers' address stays in x27
// (rex/ppc/fixed_ctx.h, which also says why __restrict has to go).
#define REX_GUEST_TU 1
#include "renut_pch.h"

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include <atomic>


#include <rex/ppc/fixed_ctx.h>
#undef __restrict
#define __restrict

REXCVAR_DEFINE_BOOL(fnxf_xiii_2_native_effect_tracks, true, "fnxf_xiii_2",
                    "The effect workers' key-track walk (their hottest function) as native code instead of the "
                    "recompiled one")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

#if defined(__aarch64__)

REX_EXTERN(__imp__sub_828E2BA8);

#include "fnxf_xiii_2_native_effect_tracks.h"

namespace {
std::atomic<bool> g_logged{false};
}  // namespace

extern "C" REX_FUNC(sub_828E2BA8) {
  if (!REXCVAR_GET(fnxf_xiii_2_native_effect_tracks)) {
    __imp__sub_828E2BA8(ctx, base);
    return;
  }
  if (!g_logged.load(std::memory_order_relaxed) && !g_logged.exchange(true))

      REXLOG_INFO("[effects] native: the effect workers' key-track walk (fnxf_xiii_2_native_effect_tracks)");
  fnxf_xiii_2::native_effect_tracks::Run(ctx, base);
}

#endif  // __aarch64__
