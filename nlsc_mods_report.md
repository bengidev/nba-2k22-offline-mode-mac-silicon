# Laporan Instalasi Mod Konten NLSC (`NBA 2K22/mods/`) — NBA 2K22

Dokumen ini mencatat hasil sinkronisasi otomatis kategori konten NLSC (`cat=251` — Shoes, Frontend Art, Game Art, Jerseys, dan Courts) menggunakan Google Chrome CDP lokal dan instalasinya ke folder terisolasi `NBA 2K22/mods/` untuk **NBA2K_Hook**.

> **Kebijakan Keamanan & Non-Bypass:** Tidak ada CAPTCHA, gate login, atau proteksi host yang dilewati. Hanya file game `.iff` yang disalin ke `NBA 2K22/mods/`; arsip non-`.iff` (resource kreator) disimpan terpisah di `nlsc_drop/content_packs/` dan seluruh ekstensi eksekusi berbahaya (`.exe`, `.dll`, `.bat`, `.cmd`, `.msi`, `.scr`, `.ps1`, `.vbs`, `.js`, `.lnk`) diblokir ketat.

## 1. Ringkasan per Kategori

| Kategori | Total di NLSC | Terpasang di `NBA 2K22/mods/` | Resource Kreator (`nlsc_drop/`) | Host Eksternal Manual | Link Mati / Kuota Habis | Timeout / Error Lain |
|---|---:|---:|---:|---:|---:|---:|
| `Shoes` | 2 | **1** | 0 | 0 | 1 | 0 |
| `FrontendArt` | 2 | **2** | 0 | 0 | 0 | 0 |
| `GameArt` | 11 | **0** | 1 | 1 | 9 | 0 |
| `Jerseys` | 28 | **11** | 1 | 8 | 7 | 1 |
| `Courts` | 30 | **17** | 0 | 6 | 0 | 7 |
| **Total (5 Kategori)** | **73** | **31** | **2** | **15** | **17** | **8** |

- **Total file `.iff` aktif terpasang:** `143` file (`1973.97 MB`) di `31` folder mod terisolasi.
- **Pack diblokir karena executable berbahaya:** `0`

## 2. Daftar Mod Pack Terpasang di `NBA 2K22/mods/`

| # | Kategori | ID (`df_id`) | Nama Mod | Folder di `NBA 2K22/mods/` | Jumlah `.iff` | Ukuran | Catatan |
|---:|---|---:|---|---|---:|---:|---|
| 1 | `Shoes` | [13045](https://forums.nba-live.com/downloads.php?view=detail&df_id=13045) | Nike SJ.1 Shuajota Fictional Community Signature Kicks (Mix 'n' Match Colorway) | `Shoes_13045_Nike_SJ_1_Shuajota_Fictional_Community_Signa/` | 1 | 3.15 MB | - |
| 2 | `FrontendArt` | [13092](https://forums.nba-live.com/downloads.php?view=detail&df_id=13092) | NBA 2K22 NBA Logo UI Part 1 | `FrontendArt_13092_NBA_2K22_NBA_Logo_UI_Part_1/` | 1 | 137.04 MB | - |
| 3 | `FrontendArt` | [13093](https://forums.nba-live.com/downloads.php?view=detail&df_id=13093) | NBA 2K22 NBA Logo UI Part 2 | `FrontendArt_13093_NBA_2K22_NBA_Logo_UI_Part_2/` | 1 | 30.77 MB | - |
| 4 | `Jerseys` | [12971](https://forums.nba-live.com/downloads.php?view=detail&df_id=12971) | Dallas Mavericks Jersey Pack | `Jerseys_12971_Dallas_Mavericks_Jersey_Pack/` | 6 | 30.60 MB | - |
| 5 | `Jerseys` | [12986](https://forums.nba-live.com/downloads.php?view=detail&df_id=12986) | Boston Celtics Jersey Pack | `Jerseys_12986_Boston_Celtics_Jersey_Pack/` | 17 | 44.47 MB | - |
| 6 | `Jerseys` | [12990](https://forums.nba-live.com/downloads.php?view=detail&df_id=12990) | New York Knicks Jersey Pack | `Jerseys_12990_New_York_Knicks_Jersey_Pack/` | 15 | 43.87 MB | - |
| 7 | `Jerseys` | [13002](https://forums.nba-live.com/downloads.php?view=detail&df_id=13002) | Philadelphia 76ers Jersey Pack | `Jerseys_13002_Philadelphia_76ers_Jersey_Pack/` | 12 | 33.62 MB | - |
| 8 | `Jerseys` | [13053](https://forums.nba-live.com/downloads.php?view=detail&df_id=13053) | Shirtless Themed Jersey | `Jerseys_13053_Shirtless_Themed_Jersey/` | 2 | 3.01 MB | - |
| 9 | `Jerseys` | [13061](https://forums.nba-live.com/downloads.php?view=detail&df_id=13061) | Washington Wizards Nike City Jerseys Pack | `Jerseys_13061_Washington_Wizards_Nike_City_Jerseys/` | 9 | 19.69 MB | Aktif: 2017-18, 2018-19 & 2021-22 City; varian 2019-20 & 2020-21 disimpan di `variants/` |
| 10 | `Jerseys` | [13067](https://forums.nba-live.com/downloads.php?view=detail&df_id=13067) | Untucked Jersey Pack | `Jerseys_13067_Untucked_Jersey_Pack/` | 11 | 52.39 MB | - |
| 11 | `Jerseys` | [13163](https://forums.nba-live.com/downloads.php?view=detail&df_id=13163) | 2021-22 Golden State Warriors "Drag & Drop" Recolored Set | `Jerseys_13163_2021_22_Golden_State_Warriors_Drag_Drop_Reco/` | 12 | 11.09 MB | - |
| 12 | `Jerseys` | [13164](https://forums.nba-live.com/downloads.php?view=detail&df_id=13164) | 2021-22 Philadelphia 76ers "Drag & Drop" Recolored Set | `Jerseys_13164_2021_22_Philadelphia_76ers_Drag_Drop_Recolor/` | 9 | 12.04 MB | - |
| 13 | `Jerseys` | [13165](https://forums.nba-live.com/downloads.php?view=detail&df_id=13165) | 2021-22 Dallas Mavericks "Drag & Drop" Recolored Set | `Jerseys_13165_2021_22_Dallas_Mavericks_Drag_Drop_Recolored/` | 9 | 11.11 MB | - |
| 14 | `Jerseys` | [13166](https://forums.nba-live.com/downloads.php?view=detail&df_id=13166) | 2021-22 Phoenix Suns "Drag & Drop" Recolored Set | `Jerseys_13166_2021_22_Phoenix_Suns_Drag_Drop_Recolored_Set/` | 12 | 14.87 MB | - |
| 15 | `Courts` | [12994](https://forums.nba-live.com/downloads.php?view=detail&df_id=12994) | Draft Combine Court by TGsoGood | `Courts_12994_Draft_Combine_Court_by_TGsoGood/` | 2 | 91.80 MB | - |
| 16 | `Courts` | [12999](https://forums.nba-live.com/downloads.php?view=detail&df_id=12999) | Sack Werns Environment (Daytime Version) For Custom Court Floors by TGsoGood | `Courts_12999_Sack_Werns_Environment_Daytime_Version_For_C/` | 1 | 99.13 MB | - |
| 17 | `Courts` | [13000](https://forums.nba-live.com/downloads.php?view=detail&df_id=13000) | Rec Center (For Offline Play) by TGsoGood & Terminator355 | `Courts_13000_Rec_Center_For_Offline_Play/` | 2 | 66.60 MB | Default `with stanchion` (`f906.iff` + `s906.iff`); 3 varian tersimpan di `variants/` |
| 18 | `Courts` | [13001](https://forums.nba-live.com/downloads.php?view=detail&df_id=13001) | Alternate Blacktop Court by TGsoGood | `Courts_13001_Alternate_Blacktop_Court_by_TGsoGood/` | 1 | 28.06 MB | - |
| 19 | `Courts` | [13007](https://forums.nba-live.com/downloads.php?view=detail&df_id=13007) | College Campus Blacktop Court by TGsoGood | `Courts_13007_College_Campus_Blacktop_Court_by_TGsoGood/` | 2 | 183.01 MB | - |
| 20 | `Courts` | [13013](https://forums.nba-live.com/downloads.php?view=detail&df_id=13013) | Court at the Lake and Mountains by TGsoGood | `Courts_13013_Court_at_the_Lake_and_Mountains_by_TGsoGood/` | 1 | 147.71 MB | - |
| 21 | `Courts` | [13014](https://forums.nba-live.com/downloads.php?view=detail&df_id=13014) | 2K Arena Creator - Full Floor Length Design Mod by TGsoGood | `Courts_13014_2K_Arena_Creator_Full_Floor_Length_Design_Mo/` | 1 | 0.48 MB | - |
| 22 | `Courts` | [13027](https://forums.nba-live.com/downloads.php?view=detail&df_id=13027) | Movie Soundstage by TGsoGood | `Courts_13027_Movie_Soundstage_by_TGsoGood/` | 3 | 130.78 MB | - |
| 23 | `Courts` | [13032](https://forums.nba-live.com/downloads.php?view=detail&df_id=13032) | Vice Blacktop Court and Arena by TGsoGood | `Courts_13032_Vice_Blacktop_Court_and_Arena_by_TGsoGood/` | 2 | 105.17 MB | - |
| 24 | `Courts` | [13056](https://forums.nba-live.com/downloads.php?view=detail&df_id=13056) | Clutch Time Arena Custom Mural by TGsoGood Remix With Floor | `Courts_13056_Clutch_Time_Arena_Custom_Mural_by_TGsoGood_R/` | 3 | 106.74 MB | - |
| 25 | `Courts` | [13063](https://forums.nba-live.com/downloads.php?view=detail&df_id=13063) | Alternate Blacktop Court (Black and Yellow) by TGsoGood | `Courts_13063_Alternate_Blacktop_Court_Black_and_Yellow_by/` | 1 | 58.39 MB | - |
| 26 | `Courts` | [13064](https://forums.nba-live.com/downloads.php?view=detail&df_id=13064) | TGsoGood's NBA 2KDNA Gatorade Facility (Fictional Arena) | `Courts_13064_TGsoGood_s_NBA_2KDNA_Gatorade_Facility_Ficti/` | 1 | 94.76 MB | - |
| 27 | `Courts` | [13171](https://forums.nba-live.com/downloads.php?view=detail&df_id=13171) | TGsoGood's Mini Park Daytime Blacktop | `Courts_13171_TGsoGood_s_Mini_Park_Daytime_Blacktop/` | 1 | 119.71 MB | - |
| 28 | `Courts` | [13181](https://forums.nba-live.com/downloads.php?view=detail&df_id=13181) | Ante-Up Stage Arena Fix V1 by TGsoGood | `Courts_13181_Ante_Up_Stage_Arena_Fix_V1_by_TGsoGood/` | 2 | 108.01 MB | - |
| 29 | `Courts` | [13183](https://forums.nba-live.com/downloads.php?view=detail&df_id=13183) | TGsoGood's Rooftop Court 0 (Fictional) | `Courts_13183_TGsoGood_s_Rooftop_Court_0_Fictional/` | 1 | 117.47 MB | - |
| 30 | `Courts` | [13184](https://forums.nba-live.com/downloads.php?view=detail&df_id=13184) | Mo-Cap (Motion Capture) Set Fix by TGsoGood | `Courts_13184_Mo_Cap_Motion_Capture_Set_Fix_by_TGsoGood/` | 1 | 48.77 MB | - |
| 31 | `Courts` | [13285](https://forums.nba-live.com/downloads.php?view=detail&df_id=13285) | Golden State Warriors Blacktop Court | `Courts_13285_Golden_State_Warriors_Blacktop_Court/` | 1 | 19.63 MB | - |

### Catatan Paket Multi-Varian (`13000` & `13061`)
- **Rec Center (`Courts_13000_Rec_Center_For_Offline_Play/`):** Terpasang default dengan `f906.iff` + varian `with stanchion` (`s906.iff`). Jika ingin mengganti model ring (`with hanging basket type 1` atau `with stanchion 2`), salin `s906.iff` dari subfolder `nlsc_drop/content_packs/Courts/13000_Rec_Center_For_Offline_Play_by_TGsoGood_/variants/` untuk menimpa `NBA 2K22/mods/Courts_13000_Rec_Center_For_Offline_Play/s906.iff`.
- **Washington Wizards Nike City (`Jerseys_13061_Washington_Wizards_Nike_City_Jerseys/`):** Terpasang set non-bentrok musim `2017-2018`, `2018-2019`, dan `2021-2022`. Varian City `2019-2020` dan `2020-2021` (yang memakai slot file sama `u002was_current_city.iff`) tersimpan di `nlsc_drop/content_packs/Jerseys/13061_Washington_Wizards_Nike_City_Jerseys_Pac/variants/`.

## 3. Tumpang-Tindih (Overlap) File Antar Mod Pack

Ditemukan **12** nama file relatif yang dimiliki oleh lebih dari satu folder mod (disimpan non-destruktif di folder masing-masing):

| File Relatif (`.iff`) | Folder Mod yang Memiliki File Ini |
|---|---|
| `clothing/clothing_resource_u000phi_current_away_font.iff` | `Jerseys_13002_Philadelphia_76ers_Jersey_Pack/`, `Jerseys_13164_2021_22_Philadelphia_76ers_Drag_Drop_Recolor/` |
| `clothing/clothing_resource_u000phi_current_away_tweak.iff` | `Jerseys_13002_Philadelphia_76ers_Jersey_Pack/`, `Jerseys_13164_2021_22_Philadelphia_76ers_Drag_Drop_Recolor/` |
| `clothing/clothing_resource_u000phi_current_home_font.iff` | `Jerseys_13002_Philadelphia_76ers_Jersey_Pack/`, `Jerseys_13164_2021_22_Philadelphia_76ers_Drag_Drop_Recolor/` |
| `clothing/clothing_resource_u000phi_current_home_tweak.iff` | `Jerseys_13002_Philadelphia_76ers_Jersey_Pack/`, `Jerseys_13164_2021_22_Philadelphia_76ers_Drag_Drop_Recolor/` |
| `clothing/clothing_resource_u000phi_current_secondary_font.iff` | `Jerseys_13002_Philadelphia_76ers_Jersey_Pack/`, `Jerseys_13164_2021_22_Philadelphia_76ers_Drag_Drop_Recolor/` |
| `clothing/clothing_resource_u000phi_current_secondary_tweak.iff` | `Jerseys_13002_Philadelphia_76ers_Jersey_Pack/`, `Jerseys_13164_2021_22_Philadelphia_76ers_Drag_Drop_Recolor/` |
| `u000phi_current_away.iff` | `Jerseys_13002_Philadelphia_76ers_Jersey_Pack/`, `Jerseys_13164_2021_22_Philadelphia_76ers_Drag_Drop_Recolor/` |
| `u000phi_current_home.iff` | `Jerseys_13002_Philadelphia_76ers_Jersey_Pack/`, `Jerseys_13164_2021_22_Philadelphia_76ers_Drag_Drop_Recolor/` |
| `u000phi_current_secondary.iff` | `Jerseys_13002_Philadelphia_76ers_Jersey_Pack/`, `Jerseys_13164_2021_22_Philadelphia_76ers_Drag_Drop_Recolor/` |
| `u017dal_current_away.iff` | `Jerseys_12971_Dallas_Mavericks_Jersey_Pack/`, `Jerseys_13165_2021_22_Dallas_Mavericks_Drag_Drop_Recolored/` |
| `u017dal_current_home.iff` | `Jerseys_12971_Dallas_Mavericks_Jersey_Pack/`, `Jerseys_13165_2021_22_Dallas_Mavericks_Drag_Drop_Recolored/` |
| `u017dal_current_secondary.iff` | `Jerseys_12971_Dallas_Mavericks_Jersey_Pack/`, `Jerseys_13165_2021_22_Dallas_Mavericks_Drag_Drop_Recolored/` |

### Cara Mengatur Prioritas / Toggle di Menu `F8` (`NBA2K_Hook`)
1. Di dalam game NBA 2K22, tekan **`F8`** untuk membuka overlay **NBA2K_Hook**.
2. Buka tab **`Resources`** (daftar subfolder di `NBA 2K22/mods/`).
3. Untuk file yang overlap (misalnya set Dallas `P21-DAL2K22` vs versi recolor `kobedurant`, atau 76ers `P21-PHI2K22v1.2` vs `kobedurant`), aktifkan atau geser urutan prioritas folder yang diinginkan, atau matikan salah satu folder dengan uncheck agar tidak saling menimpa.

## 4. Resource Kreator Tersimpan Terpisah (`nlsc_drop/content_packs/`)

File di bawah ini berhasil diunduh utuh, namun bukan berisi `.iff` siap-pakai untuk folder `mods/` melainkan paket aset modder / file Blender, sehingga sengaja **tidak** dipasang ke `NBA 2K22/mods/`:

| Kategori | ID | Nama | File | Ukuran | Lokasi Staging |
|---|---:|---|---|---:|---|
| `GameArt` | [13006](https://forums.nba-live.com/downloads.php?view=detail&df_id=13006) | Basketball Goal Resource for Arena and Stadium Mods | `Basketball Goal mod resource v1.7z` | 27.45 MB | `nlsc_drop/content_packs/GameArt/13006_Basketball_Goal_Resource_for_Arena_and_S/Basketball Goal mod resource v1.7z` |
| `Jerseys` | [13011](https://forums.nba-live.com/downloads.php?view=detail&df_id=13011) | 3D Jersey Previewer (Blender File) | `3D Jersey Previewer.7z` | 6.42 MB | `nlsc_drop/content_packs/Jerseys/13011_3D_Jersey_Previewer_Blender_File/3D Jersey Previewer.7z` |

## 5. Daftar Lengkap Item yang Dilewati / Gagal Unduh

Total **40** item dari 5 kategori tidak terunduh otomatis (host eksternal yang memerlukan klik manual/JS seperti Mega.nz, link mati 404/kuota habis, atau timeout jaringan saat sinkronisasi):

| # | Kategori | ID | Judul | Status | Alasan | Link NLSC | Link Eksternal |
|---:|---|---:|---|---|---|---|---|
| 1 | `Shoes` | 13102 | Nike PG6 | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13102](https://forums.nba-live.com/downloads.php?view=detail&df_id=13102) | [Link Eksternal](https://www.shuajota.com/2022/02/nba-2k22-pg6-paul-george-nike-shoes-mod.html) |
| 2 | `GameArt` | 13039 | Shuajota Realism Patch | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13039](https://forums.nba-live.com/downloads.php?view=detail&df_id=13039) | [Link Eksternal](https://www.shuajota.com/2021/11/nba-2k22-shuajota-realism-reshade-patch.html) |
| 3 | `GameArt` | 13041 | Dorna Pack for 30 NBA Teams | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13041](https://forums.nba-live.com/downloads.php?view=detail&df_id=13041) | [Link Eksternal](https://www.shuajota.com/2021/11/nba-2k22-regular-season-dorna-pack-30-nba-teams.html) |
| 4 | `GameArt` | 13043 | Philadelphia 76ers Realistic Dornas | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13043](https://forums.nba-live.com/downloads.php?view=detail&df_id=13043) | [Link Eksternal](https://www.shuajota.com/2021/11/nba-2k22-philadelphia-76ers-realistic-dornas.html) |
| 5 | `GameArt` | 13044 | Washington Wizards Realistic Dornas | `skipped_external_manual` | `external_host_not_direct` | [NLSC #13044](https://forums.nba-live.com/downloads.php?view=detail&df_id=13044) | chrome-error://chromewebdata/ |
| 6 | `GameArt` | 13046 | Milwaukee Bucks Realistic Dornas | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13046](https://forums.nba-live.com/downloads.php?view=detail&df_id=13046) | [Link Eksternal](https://www.shuajota.com/2021/11/nba-2k22-milwaukee-bucks-realistic.html) |
| 7 | `GameArt` | 13047 | San Antonio Spurs Realistic Dornas | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13047](https://forums.nba-live.com/downloads.php?view=detail&df_id=13047) | [Link Eksternal](https://www.shuajota.com/2021/11/nba-2k22-san-antonio-spurs-dornas.html) |
| 8 | `GameArt` | 13050 | Dallas Mavericks Realistic Dornas | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13050](https://forums.nba-live.com/downloads.php?view=detail&df_id=13050) | [Link Eksternal](https://www.shuajota.com/2021/11/nba-2k22-dallas-mavericks-realistic.html) |
| 9 | `GameArt` | 13051 | Chicago Bulls Realistic Dornas | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13051](https://forums.nba-live.com/downloads.php?view=detail&df_id=13051) | [Link Eksternal](https://www.shuajota.com/2021/11/nba-2k22-chicago-bulls-realistic-dornas.html) |
| 10 | `GameArt` | 13073 | Sacramento Kings Realistic Dornas | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13073](https://forums.nba-live.com/downloads.php?view=detail&df_id=13073) | [Link Eksternal](https://www.shuajota.com/2022/01/nba-2k22-sacramento-kings-realistic.html) |
| 11 | `GameArt` | 13104 | Charlotte Hornets Portraits | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13104](https://forums.nba-live.com/downloads.php?view=detail&df_id=13104) | [Link Eksternal](https://www.shuajota.com/2021/11/nba-2k22-charlotte-hornets-portrait.html) |
| 12 | `Jerseys` | 12995 | Los Angeles Lakers Jersey Pack | `skipped_external_manual` | `external_host_not_direct` | [NLSC #12995](https://forums.nba-live.com/downloads.php?view=detail&df_id=12995) | chrome-error://chromewebdata/ |
| 13 | `Jerseys` | 13003 | Brooklyn Nets Jersey Pack | `skipped_external_manual` | `external_host_not_direct` | [NLSC #13003](https://forums.nba-live.com/downloads.php?view=detail&df_id=13003) | chrome-error://chromewebdata/ |
| 14 | `Jerseys` | 13090 | 2021-22 "Drag & Drop" Season Set by kobedurant | `skipped_external_manual` | `external_host_not_direct` | [NLSC #13090](https://forums.nba-live.com/downloads.php?view=detail&df_id=13090) | [Link Eksternal](https://mega.nz/file/AwtgRCrK#nY3LZr3FxDHG9AxT6AunjOgrfD4TIjOEK9lpL55sDr4) |
| 15 | `Jerseys` | 13106 | 2021-22 Milwaukee Bucks "Drag & Drop" Recolored Set | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13106](https://forums.nba-live.com/downloads.php?view=detail&df_id=13106) | [Link Eksternal](https://cdn.discordapp.com/attachments/869811261033037854/947233807852011651/Mods_-_Bucks_Recolored_2021-22_Set_kobedurant.7z) |
| 16 | `Jerseys` | 13107 | 2021-22 Washington Wizards "Drag & Drop" Recolored Set | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13107](https://forums.nba-live.com/downloads.php?view=detail&df_id=13107) | [Link Eksternal](https://cdn.discordapp.com/attachments/869811261033037854/947233902550986812/Mods_-_Wizards_Recolored_2021-22_Set_kobedurant.7z) |
| 17 | `Jerseys` | 13108 | 2021-22 Cleveland Cavaliers "Drag & Drop" Recolored Set | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13108](https://forums.nba-live.com/downloads.php?view=detail&df_id=13108) | [Link Eksternal](https://cdn.discordapp.com/attachments/869811261033037854/947233808963489862/Mods_-_Cavaliers_Recolored_2021-22_Set_kobedurant.7z) |
| 18 | `Jerseys` | 13109 | 2021-22 Boston Celtics "Drag & Drop" Recolored Set | `skipped_external_manual` | `external_host_not_direct` | [NLSC #13109](https://forums.nba-live.com/downloads.php?view=detail&df_id=13109) | chrome-error://chromewebdata/ |
| 19 | `Jerseys` | 13110 | 2021-22 Los Angeles Clippers "Drag & Drop" Recolored Set | `skipped_external_manual` | `external_host_not_direct` | [NLSC #13110](https://forums.nba-live.com/downloads.php?view=detail&df_id=13110) | chrome-error://chromewebdata/ |
| 20 | `Jerseys` | 13111 | 2021-22 Utah Jazz "Drag & Drop" Recolored Set | `nlsc_error` | `net::ERR_TIMED_OUT` | [NLSC #13111](https://forums.nba-live.com/downloads.php?view=detail&df_id=13111) | - |
| 21 | `Jerseys` | 13112 | 2021-22 Orlando Magic "Drag & Drop" Recolored Set | `skipped_external_manual` | `external_host_not_direct` | [NLSC #13112](https://forums.nba-live.com/downloads.php?view=detail&df_id=13112) | chrome-error://chromewebdata/ |
| 22 | `Jerseys` | 13113 | 2021-22 Denver Nuggets "Drag & Drop" Recolored Set | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13113](https://forums.nba-live.com/downloads.php?view=detail&df_id=13113) | [Link Eksternal](https://cdn.discordapp.com/attachments/869811261033037854/947233900550295563/Mods_-_Nuggets_Recolored_2021-22_Set_kobedurant.7z) |
| 23 | `Jerseys` | 13114 | 2021-22 Indiana Pacers "Drag & Drop" Recolored Set | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13114](https://forums.nba-live.com/downloads.php?view=detail&df_id=13114) | [Link Eksternal](https://cdn.discordapp.com/attachments/869811261033037854/947233900990722068/Mods_-_Pacers_Recolored_2021-22_Set_kobedurant.7z) |
| 24 | `Jerseys` | 13115 | 2021-22 Oklahoma City Thunder "Drag & Drop" Recolored Set | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13115](https://forums.nba-live.com/downloads.php?view=detail&df_id=13115) | [Link Eksternal](https://cdn.discordapp.com/attachments/869811261033037854/947233902030901268/Mods_-_Thunder_Recolored_2021-22_Set_kobedurant.7z) |
| 25 | `Jerseys` | 13116 | 2021-22 Charlotte Hornets "Drag & Drop" Recolored Set | `skipped_external_manual` | `external_host_not_direct` | [NLSC #13116](https://forums.nba-live.com/downloads.php?view=detail&df_id=13116) | chrome-error://chromewebdata/ |
| 26 | `Jerseys` | 13167 | 2021-22 Minnesota Timberwolves "Drag & Drop" Recolored Set | `skipped_external_manual` | `external_host_not_direct` | [NLSC #13167](https://forums.nba-live.com/downloads.php?view=detail&df_id=13167) | chrome-error://chromewebdata/ |
| 27 | `Jerseys` | 13261 | 2022-23 Utah Jazz Jerseys | `skipped_dead` | `external_file_removed_or_quota` | [NLSC #13261](https://forums.nba-live.com/downloads.php?view=detail&df_id=13261) | [Link Eksternal](https://www.shuajota.com/2022/06/nba-2k22-utah-jazz-2022-2023-jerseys.html) |
| 28 | `Courts` | 12997 | Sack Werns Environment (Court floor Removed) by TGsoGood | `nlsc_error` | `net::ERR_TIMED_OUT` | [NLSC #12997](https://forums.nba-live.com/downloads.php?view=detail&df_id=12997) | - |
| 29 | `Courts` | 12998 | Sack Werns Environment (Daytime Version) by TGsoGood | `skipped_external_manual` | `external_host_not_direct` | [NLSC #12998](https://forums.nba-live.com/downloads.php?view=detail&df_id=12998) | chrome-error://chromewebdata/ |
| 30 | `Courts` | 13009 | Park After Dark Offline Mod by TGsoGood | `nlsc_error` | `net::ERR_TIMED_OUT` | [NLSC #13009](https://forums.nba-live.com/downloads.php?view=detail&df_id=13009) | - |
| 31 | `Courts` | 13015 | Court Template for In-Game Floor Creator Mod by TGsoGood | `nlsc_error` | `net::ERR_TIMED_OUT` | [NLSC #13015](https://forums.nba-live.com/downloads.php?view=detail&df_id=13015) | - |
| 32 | `Courts` | 13028 | Daily Spin Arena by TGsoGood | `nlsc_error` | `net::ERR_TIMED_OUT` | [NLSC #13028](https://forums.nba-live.com/downloads.php?view=detail&df_id=13028) | - |
| 33 | `Courts` | 13055 | Clutch Time Arena Custom Mural by TGsoGood | `download_error` | `download_stalled` | [NLSC #13055](https://forums.nba-live.com/downloads.php?view=detail&df_id=13055) | - |
| 34 | `Courts` | 13059 | Floating Court by TGsoGood | `nlsc_error` | `net::ERR_TIMED_OUT` | [NLSC #13059](https://forums.nba-live.com/downloads.php?view=detail&df_id=13059) | - |
| 35 | `Courts` | 13060 | Parking Lot Court #1 by TGsoGood | `skipped_external_manual` | `external_host_not_direct` | [NLSC #13060](https://forums.nba-live.com/downloads.php?view=detail&df_id=13060) | [Link Eksternal](https://platform.twitter.com/widgets/follow_button.1227a5674072e080ffb1ba14ac0c1079.en-gb.html) |
| 36 | `Courts` | 13099 | 2010-11 Cleveland Cavaliers Court | `skipped_external_manual` | `external_host_not_direct` | [NLSC #13099](https://forums.nba-live.com/downloads.php?view=detail&df_id=13099) | [Link Eksternal](https://www.mediafire.com/error.php?errno=320&origin=download) |
| 37 | `Courts` | 13105 | Blacktop (City at Night Background) by TGsoGood | `skipped_external_manual` | `external_host_not_direct` | [NLSC #13105](https://forums.nba-live.com/downloads.php?view=detail&df_id=13105) | chrome-error://chromewebdata/ |
| 38 | `Courts` | 13117 | Generic 1930s-40s Court | `skipped_external_manual` | `external_host_not_direct` | [NLSC #13117](https://forums.nba-live.com/downloads.php?view=detail&df_id=13117) | [Link Eksternal](https://platform.twitter.com/widgets/follow_button.1227a5674072e080ffb1ba14ac0c1079.en-gb.html) |
| 39 | `Courts` | 13156 | Blacktop (Random Unfinished Court) by TgsoGood | `download_error` | `download_canceled` | [NLSC #13156](https://forums.nba-live.com/downloads.php?view=detail&df_id=13156) | - |
| 40 | `Courts` | 13281 | Mamba Blacktop | `skipped_external_manual` | `external_host_not_direct` | [NLSC #13281](https://forums.nba-live.com/downloads.php?view=detail&df_id=13281) | [Link Eksternal](https://platform.twitter.com/widgets/follow_button.1227a5674072e080ffb1ba14ac0c1079.en-gb.html) |
