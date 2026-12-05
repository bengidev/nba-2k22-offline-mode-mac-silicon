#!/usr/bin/env python3
"""
Install downloaded NLSC content mod archives into isolated per-pack folders under
`NBA 2K22/mods/` for NBA2K_Hook, detect file overlaps, and generate `nlsc_mods_report.md`.
"""

from __future__ import annotations

import json
import os
import re
import shutil
import subprocess
import tempfile
from collections import defaultdict
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parent.parent
MANIFEST_PATH = ROOT / "nlsc_drop" / "content_packs" / "manifest.json"
MODS_DIR = ROOT / "NBA 2K22" / "mods"
REPORT_PATH = ROOT / "nlsc_mods_report.md"

UNZIP_BIN = shutil.which("unzip") or "/usr/bin/unzip"
SEVENZ_BIN = "/opt/homebrew/bin/7zz" if Path("/opt/homebrew/bin/7zz").exists() else (shutil.which("7zz") or shutil.which("7z") or "")
UNRAR_BIN = (
    "/Applications/CrossOver Preview.app/Contents/SharedSupport/CrossOver/bin/unrar"
    if Path("/Applications/CrossOver Preview.app/Contents/SharedSupport/CrossOver/bin/unrar").exists()
    else (shutil.which("unrar") or "")
)

CATEGORY_ORDER = ["Shoes", "FrontendArt", "GameArt", "Jerseys", "Courts"]
MANAGED_DIR_RE = re.compile(r"^(Shoes|FrontendArt|GameArt|Jerseys|Courts)_(\d+)_")

VFS_SUBDIRS = {
    "clothing",
    "screate",
    "shoe",
    "shoes",
    "portraits",
    "shared",
    "ui",
    "stadium",
    "face",
    "newassets",
    "audio",
    "textures",
    "models",
    "fe",
    "story",
    "levels",
}

ARCHIVE_EXTS = {".zip", ".7z", ".rar"}
HARD_BLOCK_EXTS = {".exe", ".dll", ".bat", ".cmd", ".msi", ".scr", ".ps1", ".vbs", ".js", ".lnk"}
JUNK_NAMES = {"__macos", "__macosx", ".ds_store", "thumbs.db"}

SPECIAL_PACK_NAMES = {
    "13000": "Courts_13000_Rec_Center_For_Offline_Play",
    "13061": "Jerseys_13061_Washington_Wizards_Nike_City_Jerseys",
}


def safe_title_slug(title: str, max_len: int = 44) -> str:
    cleaned = re.sub(r"[^A-Za-z0-9]+", "_", title).strip("_")
    if len(cleaned) > max_len:
        cleaned = cleaned[:max_len].rstrip("_")
    return cleaned or "ModPack"


def is_junk(name: str) -> bool:
    low = name.lower()
    return low in JUNK_NAMES or name.startswith("._") or name.startswith(".")


def run_extract(archive_path: Path, dest_dir: Path) -> None:
    ext = archive_path.suffix.lower()
    dest_dir.mkdir(parents=True, exist_ok=True)
    if ext == ".zip":
        cmd = [UNZIP_BIN, "-qq", "-o", str(archive_path), "-d", str(dest_dir)]
    elif ext == ".7z":
        if not SEVENZ_BIN:
            raise RuntimeError("7zz binary not found for .7z extraction")
        cmd = [SEVENZ_BIN, "x", "-y", f"-o{dest_dir}", str(archive_path)]
    elif ext == ".rar":
        if not UNRAR_BIN:
            raise RuntimeError("unrar binary not found for .rar extraction")
        cmd = [UNRAR_BIN, "x", "-o+", "-y", str(archive_path), str(dest_dir) + os.sep]
    else:
        raise RuntimeError(f"Unsupported archive format: {archive_path.name}")

    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        raise RuntimeError(
            f"Extraction failed ({res.returncode}) for {archive_path.name}: {(res.stderr or res.stdout).strip()[:400]}"
        )


def stage_source(src_path: Path, stage_dir: Path) -> None:
    if src_path.suffix.lower() in ARCHIVE_EXTS:
        run_extract(src_path, stage_dir)
        # 1-level nested archive extraction
        for child in list(stage_dir.rglob("*")):
            if child.is_symlink() or is_junk(child.name):
                continue
            if any(is_junk(part) for part in child.relative_to(stage_dir).parts):
                continue
            if child.is_file() and child.suffix.lower() in ARCHIVE_EXTS:
                sub_stage = child.parent / f"_nested_{child.stem}"
                run_extract(child, sub_stage)
                child.unlink()
    elif src_path.suffix.lower() == ".iff":
        shutil.copy2(src_path, stage_dir / src_path.name)
    else:
        raise RuntimeError(f"Unsupported downloaded file type: {src_path.name}")


def unwrap_root(stage_dir: Path) -> Path:
    cur = stage_dir
    while True:
        children = [c for c in cur.iterdir() if not is_junk(c.name)]
        has_iff_here = any(c.is_file() and c.suffix.lower() == ".iff" for c in children)
        subdirs = [c for c in children if c.is_dir()]
        if not has_iff_here and len(subdirs) == 1 and subdirs[0].name.lower() not in VFS_SUBDIRS:
            cur = subdirs[0]
            continue
        return cur


def copy_iff_tree(src_root: Path, dst_root: Path) -> list[str]:
    copied: list[str] = []
    for f in sorted(src_root.rglob("*")):
        if f.is_symlink() or not f.is_file():
            continue
        rel = f.relative_to(src_root)
        if any(is_junk(part) for part in rel.parts):
            continue
        if f.suffix.lower() != ".iff":
            continue
        target = dst_root / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(f, target)
        copied.append(rel.as_posix())
    return copied


def install_all() -> dict[str, Any]:
    if not MANIFEST_PATH.exists():
        raise FileNotFoundError(f"Missing manifest: {MANIFEST_PATH}")
    manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
    items: dict[str, dict[str, Any]] = manifest.get("items", {})

    MODS_DIR.mkdir(parents=True, exist_ok=True)
    # Idempotently clean only managed NLSC category folders
    for existing in list(MODS_DIR.iterdir()):
        if existing.is_dir() and MANAGED_DIR_RE.match(existing.name):
            shutil.rmtree(existing)

    installed_packs: list[dict[str, Any]] = []
    creator_resources: list[dict[str, Any]] = []
    blocked_packs: list[dict[str, Any]] = []
    skipped_items: list[dict[str, Any]] = []
    rel_index: dict[str, list[tuple[str, str]]] = defaultdict(list)

    sorted_items = sorted(
        items.items(),
        key=lambda kv: (
            CATEGORY_ORDER.index(kv[1].get("category", "")) if kv[1].get("category", "") in CATEGORY_ORDER else 99,
            int(kv[0]),
        ),
    )

    for df_id, entry in sorted_items:
        cat = entry.get("category", "Misc")
        title = entry.get("title", f"df_{df_id}")
        status = entry.get("status", "unknown")

        if status != "downloaded":
            skipped_items.append({"df_id": df_id, **entry})
            continue

        src_path = Path(entry.get("path", ""))
        if not src_path.exists():
            raise FileNotFoundError(f"Downloaded file missing for df_id={df_id}: {src_path}")

        with tempfile.TemporaryDirectory(prefix=f"nlsc_{df_id}_") as tmp:
            stage_dir = Path(tmp)
            stage_source(src_path, stage_dir)

            # Security audit across entire staged tree
            blocked_hits: list[str] = []
            iff_hits: list[Path] = []
            for p in stage_dir.rglob("*"):
                if p.is_symlink() or not p.is_file():
                    continue
                rel = p.relative_to(stage_dir)
                if any(is_junk(part) for part in rel.parts):
                    continue
                ext = p.suffix.lower()
                if ext in HARD_BLOCK_EXTS:
                    blocked_hits.append(rel.as_posix())
                elif ext == ".iff":
                    iff_hits.append(p)

            if blocked_hits:
                blocked_packs.append(
                    {
                        "df_id": df_id,
                        "category": cat,
                        "title": title,
                        "filename": entry.get("filename"),
                        "nlsc_url": entry.get("nlsc_url"),
                        "blocked_files": blocked_hits,
                    }
                )
                continue

            if not iff_hits:
                creator_resources.append(
                    {
                        "df_id": df_id,
                        "category": cat,
                        "title": title,
                        "filename": entry.get("filename"),
                        "bytes": entry.get("bytes", src_path.stat().st_size),
                        "nlsc_url": entry.get("nlsc_url"),
                        "staged_path": src_path.relative_to(ROOT).as_posix(),
                    }
                )
                continue

            pack_folder_name = SPECIAL_PACK_NAMES.get(
                df_id, f"{cat}_{df_id}_{safe_title_slug(title)}"
            )
            dest_pack_dir = MODS_DIR / pack_folder_name
            dest_pack_dir.mkdir(parents=True, exist_ok=True)

            root_dir = unwrap_root(stage_dir)
            variant_note = ""

            if df_id == "13000":
                # Rec Center Offline: install floor + default stanchion s906.iff, preserve all 3 variants in nlsc_drop
                f_src = root_dir / "f906.iff"
                s_default = root_dir / "with stanchion" / "s906.iff"
                if not f_src.exists() or not s_default.exists():
                    raise RuntimeError(f"Expected Rec Center files missing in {list(root_dir.rglob('*'))}")
                shutil.copy2(f_src, dest_pack_dir / "f906.iff")
                shutil.copy2(s_default, dest_pack_dir / "s906.iff")
                copied_rels = ["f906.iff", "s906.iff"]

                variants_dir = src_path.parent / "variants"
                if variants_dir.exists():
                    shutil.rmtree(variants_dir)
                variants_dir.mkdir(parents=True, exist_ok=True)
                for keep_item in ["with hanging basket type 1", "with stanchion", "with stanchion 2", "instructions.txt"]:
                    src_item = root_dir / keep_item
                    if src_item.is_dir():
                        shutil.copytree(src_item, variants_dir / keep_item)
                    elif src_item.is_file():
                        shutil.copy2(src_item, variants_dir / keep_item)
                variant_note = "Default `with stanchion` (`f906.iff` + `s906.iff`); 3 varian tersimpan di `variants/`"

            elif df_id == "13061":
                # Washington Wizards City: install non-overlapping 2017-2018, 2018-2019, 2021-2022; keep 2019-2020 & 2020-2021 in variants/
                copied_rels = []
                for season in ["2017-2018", "2018-2019", "2021-2022"]:
                    s_dir = root_dir / season
                    if not s_dir.is_dir():
                        raise RuntimeError(f"Missing expected Wizards season folder: {season}")
                    copied_rels.extend(copy_iff_tree(s_dir, dest_pack_dir))

                variants_dir = src_path.parent / "variants"
                if variants_dir.exists():
                    shutil.rmtree(variants_dir)
                variants_dir.mkdir(parents=True, exist_ok=True)
                for alt_season in ["2019-2020", "2020-2021"]:
                    a_dir = root_dir / alt_season
                    if a_dir.is_dir():
                        copy_iff_tree(a_dir, variants_dir / alt_season)
                variant_note = "Aktif: 2017-18, 2018-19 & 2021-22 City; varian 2019-20 & 2020-21 disimpan di `variants/`"
            else:
                copied_rels = copy_iff_tree(root_dir, dest_pack_dir)

            if not copied_rels:
                raise RuntimeError(f"Pack {df_id} produced zero copied .iff files unexpectedly.")

            total_bytes = sum((dest_pack_dir / r).stat().st_size for r in copied_rels)
            for rel in copied_rels:
                rel_index[rel.lower()].append((pack_folder_name, rel))

            installed_packs.append(
                {
                    "df_id": df_id,
                    "category": cat,
                    "title": title,
                    "folder": pack_folder_name,
                    "iff_count": len(copied_rels),
                    "total_bytes": total_bytes,
                    "nlsc_url": entry.get("nlsc_url"),
                    "variant_note": variant_note,
                }
            )

    overlaps = []
    for low_rel, owners in sorted(rel_index.items()):
        if len(owners) > 1:
            overlaps.append(
                {
                    "rel_path": owners[0][1],
                    "packs": [o[0] for o in owners],
                }
            )

    return {
        "manifest": manifest,
        "installed_packs": installed_packs,
        "creator_resources": creator_resources,
        "blocked_packs": blocked_packs,
        "skipped_items": skipped_items,
        "overlaps": overlaps,
    }


def fmt_mb(n_bytes: int | float | None) -> str:
    if not n_bytes:
        return "-"
    return f"{n_bytes / (1024 * 1024):.2f} MB"


def md_escape(text: str) -> str:
    return (text or "").replace("|", "\\|").replace("\n", " ").strip()


def write_report(data: dict[str, Any]) -> None:
    manifest = data["manifest"]
    cats_meta = manifest.get("categories", {})
    installed = data["installed_packs"]
    creators = data["creator_resources"]
    blocked = data["blocked_packs"]
    skipped = data["skipped_items"]
    overlaps = data["overlaps"]

    # Build per-category summary
    cat_stats: dict[str, dict[str, int]] = {}
    for c in CATEGORY_ORDER:
        cat_stats[c] = {
            "total": 0,
            "installed": 0,
            "creator": 0,
            "external_manual": 0,
            "dead": 0,
            "error_or_other": 0,
        }
    for cat_id, meta in cats_meta.items():
        name = meta.get("name")
        if name in cat_stats:
            cat_stats[name]["total"] = int(meta.get("count", len(meta.get("df_ids", []))))
    for p in installed:
        cat_stats[p["category"]]["installed"] += 1
    for c_res in creators:
        cat_stats[c_res["category"]]["creator"] += 1
    for s in skipped:
        c = s.get("category")
        if c not in cat_stats:
            continue
        st = s.get("status", "")
        if st == "skipped_external_manual":
            cat_stats[c]["external_manual"] += 1
        elif st == "skipped_dead":
            cat_stats[c]["dead"] += 1
        else:
            cat_stats[c]["error_or_other"] += 1

    total_bytes = sum(p["total_bytes"] for p in installed)
    total_iffs = sum(p["iff_count"] for p in installed)

    lines: list[str] = [
        "# Laporan Instalasi Mod Konten NLSC (`NBA 2K22/mods/`) — NBA 2K22",
        "",
        "Dokumen ini mencatat hasil sinkronisasi otomatis kategori konten NLSC (`cat=251` — Shoes, Frontend Art, Game Art, Jerseys, dan Courts) menggunakan Google Chrome CDP lokal dan instalasinya ke folder terisolasi `NBA 2K22/mods/` untuk **NBA2K_Hook**.",
        "",
        "> **Kebijakan Keamanan & Non-Bypass:** Tidak ada CAPTCHA, gate login, atau proteksi host yang dilewati. Hanya file game `.iff` yang disalin ke `NBA 2K22/mods/`; arsip non-`.iff` (resource kreator) disimpan terpisah di `nlsc_drop/content_packs/` dan seluruh ekstensi eksekusi berbahaya (`.exe`, `.dll`, `.bat`, `.cmd`, `.msi`, `.scr`, `.ps1`, `.vbs`, `.js`, `.lnk`) diblokir ketat.",
        "",
        "## 1. Ringkasan per Kategori",
        "",
        "| Kategori | Total di NLSC | Terpasang di `NBA 2K22/mods/` | Resource Kreator (`nlsc_drop/`) | Host Eksternal Manual | Link Mati / Kuota Habis | Timeout / Error Lain |",
        "|---|---:|---:|---:|---:|---:|---:|",
    ]

    for c in CATEGORY_ORDER:
        st = cat_stats[c]
        lines.append(
            f"| `{c}` | {st['total']} | **{st['installed']}** | {st['creator']} | {st['external_manual']} | {st['dead']} | {st['error_or_other']} |"
        )
    lines.append(
        f"| **Total (5 Kategori)** | **{sum(x['total'] for x in cat_stats.values())}** | **{len(installed)}** | **{len(creators)}** | "
        f"**{sum(x['external_manual'] for x in cat_stats.values())}** | **{sum(x['dead'] for x in cat_stats.values())}** | "
        f"**{sum(x['error_or_other'] for x in cat_stats.values())}** |"
    )
    lines.extend(
        [
            "",
            f"- **Total file `.iff` aktif terpasang:** `{total_iffs}` file (`{fmt_mb(total_bytes)}`) di `{len(installed)}` folder mod terisolasi.",
            f"- **Pack diblokir karena executable berbahaya:** `{len(blocked)}`",
            "",
            "## 2. Daftar Mod Pack Terpasang di `NBA 2K22/mods/`",
            "",
            "| # | Kategori | ID (`df_id`) | Nama Mod | Folder di `NBA 2K22/mods/` | Jumlah `.iff` | Ukuran | Catatan |",
            "|---:|---|---:|---|---|---:|---:|---|",
        ]
    )

    for idx, p in enumerate(installed, 1):
        lines.append(
            f"| {idx} | `{p['category']}` | [{p['df_id']}]({p['nlsc_url']}) | {md_escape(p['title'])} | `{p['folder']}/` | {p['iff_count']} | {fmt_mb(p['total_bytes'])} | {md_escape(p['variant_note']) or '-'} |"
        )

    lines.extend(
        [
            "",
            "### Catatan Paket Multi-Varian (`13000` & `13061`)",
            "- **Rec Center (`Courts_13000_Rec_Center_For_Offline_Play/`):** Terpasang default dengan `f906.iff` + varian `with stanchion` (`s906.iff`). Jika ingin mengganti model ring (`with hanging basket type 1` atau `with stanchion 2`), salin `s906.iff` dari subfolder `nlsc_drop/content_packs/Courts/13000_Rec_Center_For_Offline_Play_by_TGsoGood_/variants/` untuk menimpa `NBA 2K22/mods/Courts_13000_Rec_Center_For_Offline_Play/s906.iff`.",
            "- **Washington Wizards Nike City (`Jerseys_13061_Washington_Wizards_Nike_City_Jerseys/`):** Terpasang set non-bentrok musim `2017-2018`, `2018-2019`, dan `2021-2022`. Varian City `2019-2020` dan `2020-2021` (yang memakai slot file sama `u002was_current_city.iff`) tersimpan di `nlsc_drop/content_packs/Jerseys/13061_Washington_Wizards_Nike_City_Jerseys_Pac/variants/`.",
            "",
            "## 3. Tumpang-Tindih (Overlap) File Antar Mod Pack",
            "",
            f"Ditemukan **{len(overlaps)}** nama file relatif yang dimiliki oleh lebih dari satu folder mod (disimpan non-destruktif di folder masing-masing):",
            "",
            "| File Relatif (`.iff`) | Folder Mod yang Memiliki File Ini |",
            "|---|---|",
        ]
    )

    if overlaps:
        for ov in overlaps:
            packs_fmt = ", ".join(f"`{p}/`" for p in ov["packs"])
            lines.append(f"| `{ov['rel_path']}` | {packs_fmt} |")
    else:
        lines.append("| *(Tidak ada overlap)* | - |")

    lines.extend(
        [
            "",
            "### Cara Mengatur Prioritas / Toggle di Menu `F8` (`NBA2K_Hook`)",
            "1. Di dalam game NBA 2K22, tekan **`F8`** untuk membuka overlay **NBA2K_Hook**.",
            "2. Buka tab **`Resources`** (daftar subfolder di `NBA 2K22/mods/`).",
            "3. Untuk file yang overlap (misalnya set Dallas `P21-DAL2K22` vs versi recolor `kobedurant`, atau 76ers `P21-PHI2K22v1.2` vs `kobedurant`), aktifkan atau geser urutan prioritas folder yang diinginkan, atau matikan salah satu folder dengan uncheck agar tidak saling menimpa.",
            "",
            "## 4. Resource Kreator Tersimpan Terpisah (`nlsc_drop/content_packs/`)",
            "",
            "File di bawah ini berhasil diunduh utuh, namun bukan berisi `.iff` siap-pakai untuk folder `mods/` melainkan paket aset modder / file Blender, sehingga sengaja **tidak** dipasang ke `NBA 2K22/mods/`:",
            "",
            "| Kategori | ID | Nama | File | Ukuran | Lokasi Staging |",
            "|---|---:|---|---|---:|---|",
        ]
    )

    for cr in creators:
        lines.append(
            f"| `{cr['category']}` | [{cr['df_id']}]({cr['nlsc_url']}) | {md_escape(cr['title'])} | `{cr['filename']}` | {fmt_mb(cr['bytes'])} | `{cr['staged_path']}` |"
        )

    lines.extend(
        [
            "",
            "## 5. Daftar Lengkap Item yang Dilewati / Gagal Unduh",
            "",
            f"Total **{len(skipped)}** item dari 5 kategori tidak terunduh otomatis (host eksternal yang memerlukan klik manual/JS seperti Mega.nz, link mati 404/kuota habis, atau timeout jaringan saat sinkronisasi):",
            "",
            "| # | Kategori | ID | Judul | Status | Alasan | Link NLSC | Link Eksternal |",
            "|---:|---|---:|---|---|---|---|---|",
        ]
    )

    for idx, s in enumerate(skipped, 1):
        ext_url = s.get("external_url") or ""
        ext_col = f"[Link Eksternal]({ext_url})" if ext_url and not str(ext_url).startswith("chrome-error") else (md_escape(str(ext_url)) or "-")
        lines.append(
            f"| {idx} | `{s.get('category', '-')}` | {s['df_id']} | {md_escape(s.get('title', ''))} | `{s.get('status')}` | `{md_escape(s.get('reason', '-'))}` | [NLSC #{s['df_id']}]({s.get('nlsc_url', '')}) | {ext_col} |"
        )

    if blocked:
        lines.extend(["", "## 6. Pack Diblokir Karena Ekstensi Berbahaya", ""])
        for b in blocked:
            lines.append(f"- `{b['df_id']}` ({b['title']}): {', '.join(b['blocked_files'])}")

    lines.append("")
    REPORT_PATH.write_text("\n".join(lines), encoding="utf-8")


def audit_mods_dir() -> dict[str, Any]:
    bad_files = []
    iff_count = 0
    pack_dirs = sorted(p for p in MODS_DIR.iterdir() if p.is_dir() and not p.name.startswith("."))
    for p in pack_dirs:
        for f in p.rglob("*"):
            if f.is_file():
                if f.suffix.lower() != ".iff":
                    bad_files.append(str(f.relative_to(MODS_DIR)))
                else:
                    iff_count += 1
    return {"pack_count": len(pack_dirs), "iff_count": iff_count, "non_iff_files": bad_files}


def main() -> None:
    data = install_all()
    write_report(data)
    audit = audit_mods_dir()
    print(json.dumps({
        "installed_packs": len(data["installed_packs"]),
        "creator_resources": len(data["creator_resources"]),
        "blocked_packs": len(data["blocked_packs"]),
        "overlaps": len(data["overlaps"]),
        "skipped_items": len(data["skipped_items"]),
        "mods_dir_audit": audit,
        "report_path": str(REPORT_PATH),
    }, indent=2))
    if audit["non_iff_files"]:
        raise RuntimeError(f"Non-.iff files detected in mods dir: {audit['non_iff_files']}")


if __name__ == "__main__":
    main()
