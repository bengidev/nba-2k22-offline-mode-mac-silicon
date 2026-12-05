# NBA 2K22 Offline Mode & Cutscene Bridge — macOS Apple Silicon (CrossOver Preview)

Toolchain lengkap untuk menjalankan **NBA 2K22** secara offline di **macOS Apple Silicon** (**CrossOver Preview 27.0+ / DXMT**) dengan dukungan penuh MyCAREER Offline Cutscene, kontrol SP/VC/Badge, bypass kosmetik, Web Studio macOS (Zero-WPF), serta sinkronisasi mod komunitas NLSC secara terisolasi.

> **Catatan Konten & Lisensi:** Repositori ini hanya memuat *source code* proxy DLL, skrip otomasi, Web Studio, katalog scene, dan dokumentasi. Seluruh aset game berhak cipta (`NBA 2K22/`), binary/arsip pihak ketiga dari NLSC (`NBA2K_Hook`, `NBA2K22 Tools`, pack `.iff` di `nlsc_drop/` / `tools/`), serta backup registry/save pribadi (`backups/`) dikecualikan secara ketat melalui [`.gitignore`](./.gitignore).

---

## Fitur Utama

1. **Companion Proxy DLL ([`bridge_src/`](./bridge_src) → `NBA 2K22/dinput8.dll`)**
   - **MyCAREER Offline Cutscene Bridge:** Hook berbasis *return-address* pada `GameMode_GetMode()` (`0x140ede630`) sehingga hanya subsistem cutscene (`dir_story.vcc`, `StorySceneEnvironment`, `Director2`, `CareerTimeline`) yang melihat mode `3` (*MyCAREER*), sementara penyimpanan save & logika lain tetap aman di mode `4` (*CAREEROFFLINE*).
   - **Currency, Atribut & Badge Upgrade Points:** Kontrol langsung Offline SP, VC/MT/Tokens global (`0x14648db08`), serta Badge Points aman terhadap invarian `extra_pool`.
   - **Kosmetik, Sepatu & Aksesoris:** Bypass runtime `ValidateClothes` (`0x140be4750`) dan dukungan injeksi CRC item (`CAREERMODE_PURCHASED_DATA`).
   - **Looyh Hook Chaining:** Otomatis memuat `looyh_dinput8.dll` + memverifikasi `NBA2K_Hook.dll` tanpa bentrok.

2. **Zero-WPF macOS Web Studio ([`studio/nba2k22_studio.py`](./studio/nba2k22_studio.py))**
   - Panel kontrol web lokal di `http://127.0.0.1:22022` tanpa perlu memasang `.NET Framework 4.8` / WPF ke bottle bersama.
   - Memuat katalog **3.707 StoryScene** ([`studio/scenes_catalog.json`](./studio/scenes_catalog.json) & [`studio/extract_scenes.py`](./studio/extract_scenes.py)) beserta inspektor status mod/environment live.

3. **Isolasi Bottle & Launcher CrossOver ([`scripts/`](./scripts))**
   - [`scripts/configure_crossover.py`](./scripts/configure_crossover.py): Memasang `DllOverrides` hanya pada `[Software\Wine\AppDefaults\NBA2K22.exe\DllOverrides]` dan `WINDOWMODE=1` (Borderless Windowed) tanpa menyentuh game lain di bottle yang sama.
   - [`scripts/launch_nba2k22.sh`](./scripts/launch_nba2k22.sh): Auto-backup save ([`scripts/backup_saves.sh`](./scripts/backup_saves.sh)), menyalakan Web Studio, dan menjalankan game dengan backend per-sesi (`dxmt` / `dxvk` / `d3dmetal`).
   - [`scripts/launch_tools.sh`](./scripts/launch_tools.sh): Menjalankan `NBA 2K22 Tools` pada bottle & wineserver yang sama.

4. **Sinkronisasi & Instalasi Mod NLSC Aman ([`scripts/`](./scripts))**
   - [`scripts/fetch_nlsc_chrome.mjs`](./scripts/fetch_nlsc_chrome.mjs) & [`scripts/install_nlsc_mods.sh`](./scripts/install_nlsc_mods.sh): Unduh & pasang `NBA2K22_Hook`, `Scripts.zip`, dan `NBA2K22 Tools` via Google Chrome CDP lokal (tanpa bypass CAPTCHA/login).
   - [`scripts/sync_nlsc_content_mods.mjs`](./scripts/sync_nlsc_content_mods.mjs) & [`scripts/install_content_mods.py`](./scripts/install_content_mods.py): Unduh 5 kategori konten aman (`Shoes`, `FrontendArt`, `GameArt`, `Jerseys`, `Courts`), ekstrak terisolasi ke `NBA 2K22/mods/<Pack>/`, filter ketat hanya `.iff`, deteksi overlap antar-pack, dan hasilkan [`nlsc_mods_report.md`](./nlsc_mods_report.md).

---

## Prasyarat & Quickstart

### Prasyarat di macOS
- **CrossOver Preview** (`27.0+`, dengan bottle Windows 10 64-bit)
- **mingw-w64** (`x86_64-w64-mingw32-gcc`, misalnya via Homebrew: `brew install mingw-w64`)
- **Python 3.10+** & **Node.js 20+**
- **Extractor arsip** (untuk mod NLSC): `/usr/bin/unzip`, `7zz` (`brew install sevenzip`), dan `unrar` bawaan CrossOver
- **Google Chrome** (opsional, untuk sinkronisasi Chrome CDP ke NLSC)

### Langkah Pemasangan
1. Letakkan isi repositori ini di folder induk `NBA 2K22/` (sehingga sejajar dengan folder game `NBA 2K22/`).
2. Compile Companion Proxy DLL `NBA 2K22/dinput8.dll`:
   ```bash
   cd bridge_src && make
   ```
3. *(Opsional)* Unduh & pasang ekosistem Looyh Hook / Tools / Scripts atau paket konten NLSC:
   ```bash
   node scripts/fetch_nlsc_chrome.mjs
   bash scripts/install_nlsc_mods.sh

   # Sinkronisasi konten mod (Shoes, Frontend Art, Game Art, Jerseys, Courts):
   node scripts/sync_nlsc_content_mods.mjs --cats 257,259,258,255,256
   python3 scripts/install_content_mods.py
   ```
4. Jalankan game + Web Control Panel:
   ```bash
   ./scripts/launch_nba2k22.sh
   ```
   Buka browser macOS ke **http://127.0.0.1:22022**, dan tekan **`F8`** di dalam game untuk overlay **NBA2K_Hook**.

### Environment Overrides
Skrip secara default menargetkan bottle `Windows 10 Bottle` di `~/Library/Application Support/CrossOver/Bottles/`. Gunakan variabel environment atau argumen berikut bila bottle Anda berbeda:
```bash
export CROSSOVER_BOTTLE="Nama Bottle Anda"
# atau path lengkap bottle:
export CROSSOVER_BOTTLE_DIR="/path/ke/bottle"

# Pilih backend grafis per-sesi:
./scripts/launch_nba2k22.sh --backend dxmt      # default
./scripts/launch_nba2k22.sh --backend dxvk
./scripts/launch_nba2k22.sh --backend d3dmetal
```

---

## Dokumentasi Lanjutan
- Panduan operasional & troubleshooting: [`README_MOD_SETUP.md`](./README_MOD_SETUP.md)
- Desain teknis & alamat memori offline bridge: [`docs/superpowers/specs/2026-12-05-nba2k22-opsi2-crossover-cutscenes-design.md`](./docs/superpowers/specs/2026-12-05-nba2k22-opsi2-crossover-cutscenes-design.md)
- Laporan instalasi 31 paket mod konten NLSC & daftar overlap: [`nlsc_mods_report.md`](./nlsc_mods_report.md)
