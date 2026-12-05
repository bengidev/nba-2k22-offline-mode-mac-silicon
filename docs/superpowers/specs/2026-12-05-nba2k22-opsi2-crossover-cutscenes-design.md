# NBA 2K22 Implementation Design — Option 2 (CrossOver Preview 27.0) + Offline Cutscene Bridge + Currency/Attribute/Badge/Cosmetic Studio

**Date:** 2026-12-05  
**Workspace / Game:** `~/Library/Application Support/CrossOver/Bottles/<BottleName>/drive_c/Games/<NBA2K22Dir>/NBA 2K22`  
**Environment:** macOS Apple Silicon, CrossOver Preview `27.0.0.41303`, `Windows 10 Bottle` (`win64`, shared bottle with other games).

---

## 1. Design Goals & Approvals

1. **Adapt Option 2 (Looyh Ecosystem)** to run cleanly on macOS + CrossOver Preview 27.0 without disrupting other games inside the shared bottle (`Windows 10 Bottle`):
   - `NBA 2K22 Hook` (`v0.0.16`) + `mods/` folder + `F8` overlay.
   - `Plugin Script Pack` (`v1.0`: `Player Editor+`, etc.).
   - `NBA 2K22 Tools` (`v1.0.1`) launched under the same wineserver, paired with a **local macOS Web Control Panel** (Zero-WPF, avoiding `.NET 4.8` installation in the shared bottle).
   - Ready-to-use `nlsc_drop/` workflow + automated installer `scripts/install_nlsc_mods.sh` with `dinput8.dll` vs `d3d11.dll` collision protection.
2. **Bridge MyCAREER Offline to Cutscenes (`CAREEROFFLINE` mode `4` -> Cutscene Engine):**
   - All 19,903 story/cutscene assets (`0C`, `2S` voiceover `.wav`, `2Q` 3D levels) already ship on disk and `CAREERMODE_STORYDATA` is still allocated in mode `4`.
   - Cutscenes fail to fire in offline mode because >50 `GameMode_GetMode() == 3` checks inside `dir_story.vcc`, `StorySceneEnvironment`, `Director2`, and `CareerTimeline` reject mode `4`.
   - Solution: a **return-address-scoped** hook on `GameMode_GetMode()` (`0x140ede630`) so ONLY those 4 cutscene subsystems observe mode `3`, while local save/load and all other engine code continue operating in mode `4`. Paired with `IsPreludeOver` flag control and manual StoryScene triggering (`1..3707`).
   - **Honest scope:** Local cutscenes (`dir_story` / `StorySceneEnvironment` / `Director2` / `CareerTimeline`: pre-game entry, tunnel, on-court, press conference, endorsement/milestone, local prelude/draft) run offline; online NPC questlines in the *Cancha Del Mar* area that call `CAREERMODE_QUEST_MANAGER::DATA::SendQuestServerRequest` (`0x1403f6290`) do not fire organically without 2K servers, though their 3D scenes can still be played manually via the StoryScene Trigger.
3. **Maximize Currency, Attribute Upgrades, Badge Upgrade Points & Cosmetics/Tattoos:**
   - **Offline MyCAREER SP** (for upgrading attributes in MyCAREER Offline): `*(uint64_t*)0x14632b478 + 0x469b58` (from `CareerMode_GetCurrency()` `0x1411c4730`).
   - **Online VC / MT / Tokens:** `int64_t[3]` at `0x14648db08`.
   - **Badge Upgrade Points:** `CAREERMODE_DATA + 0x17958` (`earned_badge_pts[9]` at `+0x17a64`, `extra_badge_pts[9]` at `+0x17a9c`) along with the pool bitfield at `USERDATA_MYPLAYER + 0x2822c` (bits `1..8`, preserving the invariants `earned >= extra` and `sum(extra) <= pool` so checks at `0x1411c4624` and `0x1411da33d` do not assert).
   - **Cosmetics, Shoes, Accessories & Tattoos:** Bypass `USERDATA_MYPLAYER::ValidateClothes` (`0x140be4750`), append purchased item CRCs to `CAREERMODE_DATA + 0x924`, and complement `Player Editor+` (`F8`) & `NBA 2K22 Tools`.

---

## 2. Architecture & Safety

- **`NBA2K22.exe` is never modified on disk** (baseline SHA-256 stored for integrity verification).
- **Proxy DLL `NBA 2K22/dinput8.dll`** (cross-compiled locally with `x86_64-w64-mingw32-gcc`):
  - Verifies original instruction byte signatures before applying any runtime patch.
  - Communicates with the Web Studio via atomic JSON files in `NBA 2K22/nba2k22_bridge/{cmd.json,state.json,bridge_config.json,bridge.log}`.
  - Supports DLL chaining to `looyh_dinput8.dll` when Looyh Hook uses `dinput8.dll`, or coexists side-by-side when it uses `d3d11.dll`.
- **Shared Bottle Isolation (`Windows 10 Bottle`):**
  - `user.reg` is modified exclusively inside `[Software\Wine\AppDefaults\NBA2K22.exe\DllOverrides]`.
  - Per-session backend switching (`--backend dxmt|dxvk|d3dmetal`) passes `CX_GRAPHICS_BACKEND=...` via `bin/wine --env` without altering `cxbottle.conf`.
  - Automatic backups of Steam settings/saves, `VideoSettings.cfg`, and `NBA2K22.ini` before every game launch.
