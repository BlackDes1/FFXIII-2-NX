# FFXIII-2-NX — Ultimate Base Rebase & Sync Record

## Base Commit
- **Base repository:** `ChanseyIsTheBest/renut_nx_ultimate_base`
- **Base commit (NEWEST):** `4f5258ad` (Port 2094, 2026-12-29)
- **Previous port base:** `katamari-nx` (`dcd7e290`, 2026-11-02; never previously synced with `renut_nx_ultimate_base`, so a full rebase was performed from `renut_nx_ultimate_base` at `4f5258ad`).
- **Date:** 2026-12-29

## Grafts Applied onto Ultimate Base
1. **Katamari cleanup & FFXIII-2 configuration (`482a3890`)**
   - Removed Beautiful Katamari data (`pgo/`, `pgo-inplace/`, `dist/switch/katamari-nx/`, Katamari tomls and hot/census lists).
   - Added FFXIII-2 (EU disc 0.0.0.11 + TU6 0.0.6.11, title `53510806`, XDK `2.0.20871`) `app/renut_manifest.toml`, `app/renut_config.toml` (with `vmx_exact_minmax = true`, `elide_lr_stores = false`, `setjmp_address = 0x82C15C20`, `longjmp_address = 0x82C15900`, 337 function entries), `app/overrides.toml`, `app/config/renut_funcs.toml`, `app/config/renut_hooks.toml`, `app/config/ffxiii2/z*_functions.toml`, `app/ffxiii2_switch.toml`, `app/ffxiii2_switch_defaults.toml`.
2. **Static zone modules & FFXIII-2 game layer (`6daac8a6`)**
   - `sdk/include/rex/system/static_modules.h` + `FindStaticModule` in `sdk/src/system/kernel_state.cpp` for statically linking the four zone DLLs (`z0070`, `z0130`, `z0160`, `z0161`) into the Switch NRO.
   - `app/src/ffxiii2/`: `ffxiii2_irq.cpp`, `ffxiii2_renut_glue.cpp`, `ffxiii2_spin_poll.cpp`, `ffxiii2_static_modules.cpp`, `ffxiii2_native_locks.cpp`, `ffxiii2_audio_native.cpp`.
   - `app/CMakeLists.txt`: FFXIII-2 game name, fallback NRO path (`/switch/ffxiii2-nx/ffxiii2.nro`), `RENUT_KATAMARI_SDK_NATIVES=OFF`, `REX_GM_SELF_HANDLE=1` (Port 832, for Ryujinx without a loader), static zone module linking, `ffxiii2_switch*.toml` built-in config.
   - `app/src/renut_app.h`: `ffxiii2.toml` config path and `ffxiii2::StartRenutVblank()` when Renut is active.
3. **XDK 2.0.20871 Direct3D device layout & FFXIII-2 EU TU6 hooks (`368b395a`)**
   - Updated `d3d.h`, `d3d_native.h`, `d3d_native_setters.h`, `d3d_native_state.cpp`, and `queued.cpp` to XDK 2.0.20871 (`kDeviceAllocSize = 0x6080`, `kDeviceSnapshotSize = 0x3320`, `kRenderStateTable = 0x82CBB508`, `kSamplerStateTable = 0x82CBB9C8`, `kFormatTable = 0x821469E8`, `kSkipExportNanVertex = 0x82E9447C`, `kSkipExport512Pixels = 0x82E94480`, `kVdGlobalDeviceImportSlot = 0x820009F8`).
   - Remapped 273 D3D hooks to FFXIII-2 EU TU6 addresses, unhooked all Katamari-only hooks, and added FFXIII-2 hooks: `Ffxiii2_SetRenderTargets_hook` (`sub_8284CE30`), pass-through `BeginTiling`/`EndTiling` (`sub_8285CC20`/`sub_8285CF90`), occlusion query answer hook (`sub_828546A0`), `XGRegisterPixelShader_hook` (`sub_82848E40`), `AllocateInlineData_hook` (`sub_828515A8`), `D3DDevice_BlockOnFence` (`sub_82851460`), and `Swap` vblank notification (`sub_82858630`).

## Keys Enabled in `app/ffxiii2_switch_defaults.toml`
| Key | Value | Evidence / Reason |
|---|---|---|
| `blur_small_alloc_mb` | `0` | Port 151 (`blur-nx`): 32 MB small-block C++ arena hung FFXIII-2 boot right after `OnPostSetup` in Ryujinx; setting `0` restores clean boot. |
| `banjo_xtimer_clamp_past` | `true` | Port 159 (`fnxf_xiii`): FFXIII-2's 16 ms sound timer uses absolute due time 0 (year 1601). |
| `banjo_renut_all_surface_headers` | `true` | Port 174: FFXIII-2 rewrites heap surface headers in place (shadow cascades, post chain, dual-role depth/colour; fixes D-007/D-010/Issue #6). |
| `renut_read_waits_exports` | `true` | Port 549 (`fnxf_xiii-2`): file reads wait for pending memexports over their buffer (save cards / GPU kernels). |
| `renut_edram_stencil` | `true` | Port 550 (`fnxf_xiii-2`): depth target stencil taken from colour drawn over its EDRAM. |
| `input_single_player` | `true` | Port 552: single-player game; all controllers map to player 1. |
| `gpu_registers_without_gpu` | `true` | Port 2070: display register reads answered without emulated GPU. |
| `banjo_deko3d_push_constants` | `false` | FFXIII-2 UI bisection (console rc1 / Ryujinx r11): push constants garbled dynamic text and HUD gauges. |
| `banjo_renut_smaa_after_ps` | `"A2FBF0ABD9576D65"` | FFXIII-2 composite pass right after bloom, before HUD. |
| `banjo_renut_smaa` / `_handheld` / `_docked` | `false` | Matches `BlackDes1/FFXIII-2-NX` (`c2ae8ad2`); SMAA off by default on Switch. |
| `ffxiii2_renut_compose_resolves` | `true` | Composes FFXIII-2's 1024x2048 shadow atlas from its two 1024x1024 depth cascade resolves (`textures.cpp`). |
| `banjo_system_core_xma` | `true` | Console A/B: XMA Decoder on core 3 (-3.5 ms/frame in New Bodhum). |

## `recomp-nx/fnxf_xiii-2` & `BlackDes1/FFXIII-2-NX` Issues Status
- **Issue #9 (DLC shaders missing + XenosRecomp `r32+`):**
  - `r32..r127` register declaration is fixed in the ultimate base's `shader_recompiler.cpp` (lines 4858-4872).
  - Removed the 4-byte alignment requirement in `tools/ffxiii2_scan_shaders.py` so shaders embedded in standalone DLC model/material files are found.
  - Updated `tools/deko3d_shader_package.py --only` to warn instead of abort when `BANJO_ALLOW_SHADER_FAILURES` is set.
- **Issue #8 (`names.toml` for PortZone):**
  - Built into the ultimate base (Port 553, `achievements_names_file = true`). Verified live in Ryujinx: `renut/achievements/names.toml` (624 lines, 32,392 bytes, `title_id = "53510806"`, 5 languages) generated automatically at boot.
- **Issues #6 & #4 (cutscene/victory screen face/character blinking):**
  - Covered by `vmx_exact_minmax = true` (Port 55, NaN-aware `vmaxfp`/`vminfp`), `banjo_renut_all_surface_headers = true` (Port 174), and `ffxiii2_renut_occlusion_results = true` (`sub_828546A0`).
- **`recomp-nx/fnxf_xiii-2`:**
  - Ports 158-179 (`fnxf_xiii`) and Ports 546-550 (`fnxf_xiii-2`) are already in `renut_nx_ultimate_base` at `4f5258ad`.
  - Remaining FFXIII-2-specific item from `fnxf_xiii-2` (`447c959f`, 2026-12-19): `fnxf_xiii_2_copy_kernel_cpu` + `HarvestOverride` (battle-start copy-kernel optimization) — deferred for console A/B measurement.

## Regeneration, Builds & Checks
- **Host tools rebuilt:** `rexglue.exe` (Clang 22.1.8, Release), `uam.exe` (`uam_tool`, MSYS2 clang64 Clang 22.1.8, Release), `XenosRecomp.exe` (Clang 22.1.8, `-DXENOS_RECOMP_RENUT=ON -DXENOS_RECOMP_DXIL=OFF`, with `RENUT_VERTEX_INPUTS_POSITION5_7=1`).
- **Full shader package regenerated:** Scanned `game_root` + `update` + `dlc` (`tools/ffxiii2_scan_shaders.py --jobs 8`) -> 25,762 unique shader containers (including 1,936 DLC shaders, resolving Issue #9). Translated and optimized **25,911 shaders** (`out/deko3d_shaders/deko3d_glsl_full.bin`, 156 MB; `app/out/renut_switch/shader_cache_switch.cpp`, 25,912 entries; including `VS 6549C96C96C2721F` which required `RENUT_VERTEX_INPUTS_POSITION5_7=1`). Only 1 shader (`ps_06965BC98D960B6E`) failed SPIRV-Cross.
- **Codegen:** Regenerated `default.xex` + `z0070`, `z0130`, `z0160`, `z0161` with `--ignore-stamp`, `ffxiii2_post_codegen_modules.py`, and `post_codegen.py` (including `card_reach.h`, Port 2092), then ran `python tools/dead_lr_stores.py --gen app/generated --restore` (172 files restored) to match `elide_lr_stores = false` in `app/renut_config.toml`. Note: `tools/codegen_batch9.py` / `renut_pch.h` needed `#ifndef REX_BSWAP128_TWO` fallback when `app/generated/hot` has no copies.
- **Post-sync bug fixes verified in Ryujinx (2026-12-29):**
  1. **Boot hang:** `blur_small_alloc_mb = 0` in `app/ffxiii2_switch_defaults.toml` + `ffxiii2::StartRenutVblank()` after `banjo::profiler::Start()`.
  2. **Missing UI text / blank dialog box (`Draw dropped: no render target or depth surface, VS 6549C96C96C2721F`):** Ported `ffxiii2_export_only` fallback target (`g_ffxiii2_fallback_target`, `color_mask = 0`, `reuse.seq = 0`) and `VS 6549C96C96C2721F` memexport window narrowing into `app/src/renut_engine/gpu/render/draw.cpp`, plus `ffxiii2_renut_compose_resolves` into `app/src/renut_engine/gpu/render/textures.cpp`.
  3. **Title-screen FMV teardown crash (`sub_82876300` -> `sub_82B20918` invalid `std::map::erase`):** Fixed 5 leaked Katamari XEX addresses in `app/src/renut_engine/gpu/d3d/hooks/`: `kFormatTable` (`0x820FA9D0` -> `0x821469E8`), `kGameNoLargePagesVa` (`0x8315DFE0` -> `0`), `kHiZOwnerVa` (`0x8315E830` -> `0x82E9446C`), `kFullViewport` (`0x820FAEB4` -> `0x82146974`), and `kDeviceCapsVa` (`0x820FC1F8` -> `0x82061EC0`). Because `kFormatTable` was wrong, `FormatBitsPerPixel` returned `0`, making `SetTextureHeader` return `base_size = 0` for every texture and aliasing all 6 FMV Y/U/V buffers to `0xBA10E000`.
- **Static checks:**
  - `copy_writeback_check.py`: 0 (PASS)
  - `duplicate_hooks_test.py`: 0 duplicates (PASS)
  - `windows_names_test.py`: 1,666 files OK (PASS)
  - `setting_scope_test.py`: 412 settings OK (PASS)
  - `cold_callers.py`: 0 (PASS)
  - `hook_bypass_check.py`: 332 hooked addresses, 0 bypassed (PASS)
  - `unhooked_d3d_check.py`: 49,757 functions, none needing a hook (PASS)
  - `fixed_ctx_check.py app/out/switch/renut`: 52,739 functions, 0 change `x27`, 0 host calls without `RexGuestCall` (PASS)
  - `leftover_addresses.py`: 0 base addresses bound to a function of this game (PASS)
- **Switch NRO:** Built cleanly (`app/out/switch/renut.nro`) with `devkitA64 GCC 16.1.0` and all deko3d host shaders compiled with the new `uam.exe`.
- **Ryujinx emulator verification (2026-12-29):**
  - Visual & stability passes (`renut_034.log`..`renut_040.log`): booted cleanly with built-in defaults (`REX_GM_SELF_HANDLE=1`, `renut_direct = true`, `ffns_late_flip`), passed Square Enix logo, `"Drücken Sie eine beliebige Taste, um fortzufahren."`, opening FMV teardown, Title Screen (`FINAL FANTASY XIII-2`), Main Menu (`NEUES SPIEL`, `NORMAL / EINFACH`, confirmation dialog, `Einstellungen` with Gaussian blur, Save Slot screen) with **0 crashes**, **0 `Draw dropped`**, **0 missing shaders**, and pixel-perfect UI/text/art.
  - Verify Run 1 (`renut_038.log`, `renut_direct_verify = true`, `tt_texture_page_hashes_verify = true`, `tt_fetch_words_kept_verify = true`, `tt_range_objects_verify = true`, `tt_drop_stamps_verify = true`, `tt_begin_held_verify = true`): **0 differences**, 0 crashes.
  - Verify Run 2 (`renut_039.log`, `banjo_renut_store_cards_verify = true`): **0 differences** (`0 changed under clean cards`, `0 textures changed under clean cards` across all intervals), 0 crashes.

## Hand-Written Natives Status (Rule 4e)
- `tools/natives_find.py out/renut_image.bin --xdk 20871 --csv out/natives_found.csv` executed.
- Existing FFXIII-2 hand native: `sub_82A34BB0` (XAudio per-voice biquad filter, `app/src/ffxiii2/ffxiii2_audio_native.cpp`) and native engine mutexes (`sub_824D2BB8`/`sub_824D2A58`/`sub_824D2C10`, `app/src/ffxiii2/ffxiii2_native_locks.cpp`).
- **Pending for next pass (with PC verify + Switch ELF `llvm-mca` / `tools/native_bench/cycles.py`):** cycle count audit of `sub_82A34BB0` against regenerated machine code, and screening `out/natives_found.csv` candidates (filtering out non-loop / <45-insn functions and requiring <=80% cycles).

## Pending Console / Follow-Up Steps
- Rebuild DKSH precompiled cache (`tools/deko3d_variant_cache.py` -> `deko3d_shaders.bin`) with the new `uam.exe` and new `deko3d_glsl.bin` (required to eliminate runtime `uam` stalls on hardware).
- Real Switch console A/B: `renut_direct = true` vs `false` on heaviest scene (New Bodhum / Valhalla battle), console profile for hot lists / `prefetch_ahead.txt` (`tools/runahead_rules.py`) / `stall_loads.py --write`, PGO/BOLT training, and `fnxf_xiii_2_copy_kernel_cpu` A/B.
- PC build + `tools/run_pc_verify.ps1` + CG-13 / near-exact censuses.
- See `docs/handoff-for-claude.md` for full continuation details.

## Recovery after the first console test (2026-12-29)

The console showed old render errors and low speed. Compared with `c2ae8ad2` by behaviour, not by key name.

**Ported**
- `ffxiii2_renut_tile_resolves` (`render/tile_rules.h` MoveResolveToTile, `hooks/draw.cpp`, `render/draw.cpp` ResolveStateLocked): a per-tile resolve reads its own tile. Port 546 fixes the draws, not the resolves.
- `ffns_shadow_far_every` (`hooks/draw.cpp`, `sub_82962070`). The generated direct call in `renut_recomp.152.cpp` was changed by hand from `__imp__sub_82962070` to `sub_82962070`. After a new code generation, `tools/hook_bypass_check.py` must say 0.

**Set in `app/ffxiii2_switch_defaults.toml`** (the base has the feature under another name)
- `kernel_u64_args_whole`, `banjo_xam_profile_all_types`: fixes the old SDK always had, off in the base.
- `banjo_renut_render_height_handheld = 612`: replaces `ffns_dynres_fixed_height` and `ffns_ui_native`.
- `banjo_renut_dynamic_resolution_docked = false`, `renut_direct = false`. Both to be measured on the console.

**Already in the base:** inert draws (`sasrt_gpu_skip_inert_draws`), FSR (`banjo_renut_upscale_filter`), uncompressed swapchain (`ssasr_present_uncompressed`), options menu (`game_menu.cpp`: A+B+X+Y+L+R), surface headers latched at bind (`banjo_renut_all_surface_headers`; Port 458 made chain reuse safe with it), uam pressure passes (`banjo_deko3d_uam_pressure`, off).

**Not fixes:** the right-tile framebuffer and the alternating-shots resolve items of the handoff are log lines only in `c2ae8ad2`. Most of its `sdk/` differences are diagnostics too.

**Still open:** `ffns_repeat_draw_fast`, `ffns_ui_post_ps` (Live Trigger blur at the render height), `ffns_texture_lod_bias`, `ffns_draw_distance`, the CPU / GPU clock options, the `8228EFC0` hand native, hot lists, PGO / BOLT.

`tools/ffxiii2_build_package.bat` builds the NRO and `deko3d_shaders.bin`.

## Console day (2026-12-30)

**Base:** merged up to `7605338` (ports 2095-2218) as a three-way merge of `4f5258ad..7605338`. Kept by hand: this XDK's device offsets
(`d3d_native.h`, `d3d_native_setters.h`, `kDeviceOffsetScissorTestEnable = 0x3000`, `SegmentWrite = 0`: not known), and the new hooks at
Katamari's addresses are unhooked. The game code was NOT generated again: ports 2096-2102 (code generator) wait for the next codegen.

**Picture**
- `ffxiii2_renut_msaa_depth_view` (from fnxf_xiii-2): the scene's depth is resolved through a single-sampled view of the 2x target. Without it
  the depth read "far" everywhere: too much bloom on the characters, depth of field over the whole picture.
- `banjo_deko3d_depth_handover = false` (vanishing field shadows), `renut_post_process_precision = "Game"`.

**Freeze after closing:** `switch_apm.cpp` / `switch_perf.cpp` keep one set of clkrst and ts sessions for the whole run. Opening them again and
again used up pcv's session memory: the network died after 12-18 minutes, and closing the game froze the console.

**CPU**
- `tools/args_late.py` / `.cpp`: arguments of direct calls in registers, the very last step on the generated code (`app/generated_args`),
  with the indirect promotions of `app/indirect_promotions_late.txt`. `FFNS_ARGS_POISON` is its test mode.
- `src/ffxiii2/fnxf/` (GPL-3.0, fnxf_xiii-2 1.0.3): six mixer functions checked on the console against the game's own code
  (`fnxf_xiii_2_native_audio_verify`, 4 billion words, 0 differ), the reverb (not bit-identical by design), the effect workers' track walk.
- 27 prefetch rules of fnxf_xiii-2 in `src/cpu/hot/prefetch_ahead.txt`.
- `ffns_loader_min_budget_us`: the game's loader goes on for 3 ms in a frame that is late.
- Missing constants in the generic shader variants (`plume_deko3d.cpp`, `deko3d_variant_cache.py`): no compiling during play.

**After a new code generation:** hooked functions must be called by their `sub_X` names; `tools/hook_bypass_check.py` must say 0.

**Menu:** PLUS + MINUS opens it (`input_menu_combo_also`).

**New Bodhum (S1b), 1020 MHz, before the merge:** 27.9 and 26.3 fps (two runs), GPU 27.9 ms; 20.7 before that day, 25.0 in `c2ae8ad2`.

**After the merge of `7605338`, same place, PGO + LTO:** 25.4, 26.0 and 25.8 fps (three runs with few or no shaders left to compile), GPU 26.6-27.2 ms.
Within the spread between runs (about 2 fps) of the numbers before; the GPU takes about 1 ms less. The first runs after a change of the
shader compiler are slower (20-21 fps) until the shaders are there: ship a cache made for it.

**Tried with the in-run A/B and left off:** `renut_view_cull` (A/B 1310) looks at 0 draws (this game's vertex shaders are not of the kind it
reads), `renut_pre_pass` (A/B 1311) finds 0 draws it could take.

**Old and new build in turn, same settings:** before the merge 24.4 and 23.9 fps (GPU 31-35 ms), after it 21.7 (95 shaders compiled on the
console in that run) and 27.2 fps (GPU 26.6 ms). With the cache v6 the first run after installing gives 25.3 fps (13 compiled), the beach fight 26.5 fps.

**Shader cache:** the log names only the first 64 shaders a run compiled. The console appends all of them to its own `deko3d_shaders.bin`;
`out/console/repo/tools/join_tails.py` reads those ends and joins them into a new cache for the package.

**Known limits:** the player's test route covers New Bodhum, the beach and its cutscene. New areas can still compile shaders at the first visit.

## Builders and release 1.2 (2026-12-30)

**A fresh code generation is the tested one.** The builder's steps (rexglue per module, `ffxiii2_post_codegen_modules.py`, `post_codegen.py`,
`dead_lr_stores.py --restore`, `hook_bypass_check.py`) give the code of the console-tested tree except 1,091 of 7 million lines, all from the base's
newer steps (ports 2096-2218, now in). Windows and Linux give the same bytes.

**The PGO profile fitted one folder only.** GCC looks a function up by its source file's path, so every build from GitHub lost most of the profile
without a word. `tools/relative_compile.py` (the compiler launcher of the Switch build) makes the paths relative; `tools/pgo_for_gcc.py` makes the
profile of GCC 16.1 usable for 16.2, which devkitPro installs now. A profile has to be recorded with a build made this way
(`build_switch.cmd -PgoGenerate`).

**Issues #4 and #6 (faces that vanish, a transparent Serah).** Tested in the worst case, without any shader cache: the game loads longer, then draws
every character whole; no draw without a shader in the log. A shader that is not ready is replaced by its generic variant now, not left out.

**Linux and macOS:** `build_switch.sh`, `tools/gh/build_switch.py`; their tools by `tools/gh/build_host_tools.sh`. Tested: Linux x64 from the game
files to an NRO that starts on the console; on macOS (both kinds) the tools, devkitPro and the code generator with an executable of our own
(`tools/tests/tiny_xex.py`), not a whole build with the game.

**The new profile, measured** (S1b, 1020 MHz, builds in turn): new 25.2, before 26.2, new 25.9 fps: the same within the spread between runs. The beach
fight 29.4 fps. `tools/pgo_profile_check.py`: 0 functions without a profile.
