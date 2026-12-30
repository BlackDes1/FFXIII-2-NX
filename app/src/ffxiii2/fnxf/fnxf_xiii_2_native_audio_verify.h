// fnxf_xiii_2 (2026-12-21): fnxf_xiii_lr's of 2026-12-06 for FF XIII-2 (the text below is LR's, with FF XIII-2's names).
// fnxf_xiii_lr (2026-12-06, here for FF XIII-2): fnxf_xiii_2_native_audio_verify, a diagnostic for the native audio functions (pan, resample,
// gain, upmix, filter, memcpy) with the game's own data. A call: the memory it may change snapshotted, the GAME's
// function run for real (its result is what stays), that result kept, the snapshot put back and the native path run
// (the filter in its exact form, the one the proofs show to give the game's bits), the two compared word for word,
// the game's result put back. A "[naverify]" line every 2,000 calls of a function, and the first mismatches in detail.
// Words where both are NaN with another payload are counted apart. Run where the audio thread owns these buffers (no
// other thread writes them during the call).
#pragma once
#include <rex/cvar.h>
#include <rex/once.h>  // fnxf_xiii_2 (2026-12-28, from mf2_nx)
#include <rex/logging.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>

REXCVAR_DECLARE(bool, fnxf_xiii_2_native_audio_verify);  // cpu/fnxf_xiii_2_native_memcpy.cpp

namespace fnxf_xiii_2::native_audio_verify {

struct Region {
  uint32_t ea, size;
};

inline bool On() {
  static std::atomic<int8_t> on_once_{-1};  // fnxf_xiii_2 (2026-12-28, from mf2_nx): rex/once.h, no guard
  const bool on = rex::OnceFlag(on_once_, [&] { return bool(REXCVAR_GET(fnxf_xiii_2_native_audio_verify)); });
  return on;
}
inline uint8_t *Host(uint8_t *base, uint32_t ea) {  // as REX_PHYS_HOST_OFFSET: 0 on the Switch
#if defined(_WIN32) || (defined(__APPLE__) && defined(__aarch64__))
  return base + ea + (ea >= 0xE0000000u ? 0x1000u : 0u);
#else
  return base + ea;
#endif
}

struct Stats {
  std::atomic<uint64_t> calls{0}, words{0}, differ{0}, nan{0}, calls_differ{0}, r3_differ{0};
  std::atomic<int> told{0};
};

// game(ctx, base) runs the game's function on ctx; native(ctx_copy) runs the native path, returns false when it did not
// write r3 (the caller's r3 comparison is then skipped). what(): the call's parameters for the log.
template <typename Ctx, typename Game, typename Native, typename What>
inline void Check(const char *name, Stats &st, Ctx &ctx, uint8_t *base, std::initializer_list<Region> regions_in,
                  Game game, Native native, What what) {
  thread_local std::vector<uint8_t> before, after;
  std::vector<Region> regions(regions_in);
  size_t total = 0;
  for (const Region &r : regions) total += r.size;
  before.resize(total);
  after.resize(total);
  size_t at = 0;
  for (const Region &r : regions) { std::memcpy(before.data() + at, Host(base, r.ea), r.size); at += r.size; }
  Ctx mine = ctx;
  game(ctx, base);
  at = 0;
  for (const Region &r : regions) { std::memcpy(after.data() + at, Host(base, r.ea), r.size); at += r.size; }
  at = 0;
  for (const Region &r : regions) { std::memcpy(Host(base, r.ea), before.data() + at, r.size); at += r.size; }
  const bool wrote_r3 = native(mine);
  uint64_t differ = 0, nan = 0, words = 0;
  int first_region = -1;
  uint32_t first_off = 0, first_game = 0, first_native = 0;
  at = 0;
  for (size_t i = 0; i < regions.size(); ++i) {
    const Region &r = regions[i];
    const uint8_t *g = after.data() + at, *n = Host(base, r.ea);
    for (uint32_t o = 0; o + 4 <= r.size; o += 4) {
      uint32_t a, b;
      std::memcpy(&a, g + o, 4);
      std::memcpy(&b, n + o, 4);
      ++words;
      if (a == b) continue;
      a = __builtin_bswap32(a);
      b = __builtin_bswap32(b);
      const bool na = (a & 0x7F800000u) == 0x7F800000u && (a & 0x7FFFFFu);
      const bool nb = (b & 0x7F800000u) == 0x7F800000u && (b & 0x7FFFFFu);
      if (na && nb) { ++nan; continue; }
      if (!differ++) { first_region = int(i); first_off = o; first_game = a; first_native = b; }
    }
    at += r.size;
  }
  const bool r3_bad = wrote_r3 && mine.r3.u64 != ctx.r3.u64;
  // the game's result stays
  at = 0;
  for (const Region &r : regions) { std::memcpy(Host(base, r.ea), after.data() + at, r.size); at += r.size; }
  st.words.fetch_add(words, std::memory_order_relaxed);
  st.differ.fetch_add(differ, std::memory_order_relaxed);
  st.nan.fetch_add(nan, std::memory_order_relaxed);
  if (differ) st.calls_differ.fetch_add(1, std::memory_order_relaxed);
  if (r3_bad) st.r3_differ.fetch_add(1, std::memory_order_relaxed);
  if ((differ || r3_bad) && st.told.fetch_add(1) < 8)
    REXLOG_INFO("[naverify] {}: {} words differ of {}{}; first in region {} (at {:08X}) +{}: game {:08X} native {:08X}; "
                "r3 game {:08X} native {:08X}; {}",
                name, differ, words, r3_bad ? ", r3 differs" : "", first_region,
                first_region >= 0 ? regions[size_t(first_region)].ea : 0u, first_off, first_game, first_native,
                uint32_t(ctx.r3.u64), uint32_t(mine.r3.u64), what());
  const uint64_t calls = st.calls.fetch_add(1, std::memory_order_relaxed) + 1;
  if (calls % 2000 == 0)
    REXLOG_INFO("[naverify] {}: {} calls, {} words, {} differ in {} calls, {} r3 differ, {} NaN payloads", name, calls,
                st.words.load(), st.differ.load(), st.calls_differ.load(), st.r3_differ.load(), st.nan.load());
}

}  // namespace fnxf_xiii_2::native_audio_verify
