#!/usr/bin/env python3
"""Bit-exact NBA 2K22 MyPLAYER Build & Profile / MyCAREER save renamer.

Reads Blowfish tables, EBNH key, and BNDL CRC32 salt dynamically from
`NBA 2K22/NBA2K22.exe`, performs full in-memory round-trip verification
before touching disk, and refuses live writes while `NBA2K22.exe` is running.
"""

from __future__ import annotations

import argparse
import os
import pathlib
import re
import struct
import subprocess
import sys
import zlib

WORKSPACE = pathlib.Path(__file__).resolve().parent.parent
GAME_DIR = WORKSPACE / "NBA 2K22"
EXE_PATH = GAME_DIR / "NBA2K22.exe"
REMOTE_DIR = GAME_DIR / "data/steam/steam_settings/1644960/remote"
INI_PATH = GAME_DIR / "NBA2K22.ini"
ACCOUNT_NAME_PATH = GAME_DIR / "data/steam/steam_settings/settings/account_name.txt"
BACKUP_SCRIPT = WORKSPACE / "scripts/backup_saves.sh"

VA_BLOWFISH_P = 0x142E56EC0
VA_BLOWFISH_S = 0x142E56F10
VA_EBNH_KEY = 0x142AA6970
VA_BNDL_SALT = 0x142A8ABB0


def load_crypto_constants(exe_path: pathlib.Path) -> tuple[list[int], list[list[int]], bytes, bytes]:
    exe = exe_path.read_bytes()
    pe_off = struct.unpack_from("<I", exe, 0x3C)[0]
    if exe[pe_off : pe_off + 4] != b"PE\x00\x00":
        raise RuntimeError(f"Invalid PE header in {exe_path}")
    num_sec = struct.unpack_from("<H", exe, pe_off + 6)[0]
    opt_sz = struct.unpack_from("<H", exe, pe_off + 20)[0]
    image_base = struct.unpack_from("<Q", exe, pe_off + 24 + 24)[0]
    sec_off = pe_off + 24 + opt_sz
    secs = [struct.unpack_from("<IIII", exe, sec_off + i * 40 + 8) for i in range(num_sec)]

    def read_va(va: int, n: int) -> bytes:
        rva = va - image_base
        for _vsize, vaddr, rsize, rptr in secs:
            if vaddr <= rva < vaddr + rsize:
                off = rptr + (rva - vaddr)
                return exe[off : off + n]
        raise RuntimeError(f"Virtual address out of range: {hex(va)}")

    p_init = list(struct.unpack("<18I", read_va(VA_BLOWFISH_P, 72)))
    s_raw = struct.unpack("<1024I", read_va(VA_BLOWFISH_S, 4096))
    s_init = [list(s_raw[i * 256 : (i + 1) * 256]) for i in range(4)]
    key = read_va(VA_EBNH_KEY, 0x4A)
    crc_salt = read_va(VA_BNDL_SALT, 0x16)
    return p_init, s_init, key, crc_salt


class Blowfish2K:
    def __init__(self, p_init: list[int], s_init: list[list[int]], key_bytes: bytes) -> None:
        self.P = list(p_init)
        self.S = [list(s) for s in s_init]
        j = 0
        klen = len(key_bytes)
        for i in range(18):
            val = 0
            for _ in range(4):
                val = ((val << 8) | key_bytes[j]) & 0xFFFFFFFF
                j = (j + 1) % klen
            self.P[i] ^= val
        L, R = 0, 0
        for i in range(0, 18, 2):
            L, R = self.enc_block(L, R)
            self.P[i], self.P[i + 1] = L, R
        for s in range(4):
            for i in range(0, 256, 2):
                L, R = self.enc_block(L, R)
                self.S[s][i], self.S[s][i + 1] = L, R

    def F(self, x: int) -> int:
        return (
            (((self.S[0][(x >> 24) & 0xFF] + self.S[1][(x >> 16) & 0xFF]) & 0xFFFFFFFF)
             ^ self.S[2][(x >> 8) & 0xFF])
            + self.S[3][x & 0xFF]
        ) & 0xFFFFFFFF

    def enc_block(self, L: int, R: int) -> tuple[int, int]:
        P = self.P
        for i in range(16):
            L ^= P[i]
            R ^= self.F(L)
            L, R = R, L
        L, R = R, L
        R ^= P[16]
        L ^= P[17]
        return L, R

    def dec_block(self, L: int, R: int) -> tuple[int, int]:
        P = self.P
        for i in range(17, 1, -1):
            L ^= P[i]
            R ^= self.F(L)
            L, R = R, L
        L, R = R, L
        R ^= P[1]
        L ^= P[0]
        return L, R

    def decrypt_ebnh(self, raw: bytes) -> tuple[bytes, bytes]:
        if len(raw) < 16 or raw[:4] != b"EBNH" or (len(raw) - 8) % 8 != 0:
            raise ValueError(f"Invalid EBNH container (len={len(raw)}, head={raw[:8]!r})")
        header8 = raw[:8]
        out = bytearray(raw[8:])
        for off in range(0, len(out), 8):
            L, R = struct.unpack_from(">II", out, off)
            L, R = self.dec_block(L, R)
            struct.pack_into(">II", out, off, L, R)
        return header8, bytes(out)

    def encrypt_ebnh(self, header8: bytes, dec: bytes) -> bytes:
        if len(header8) != 8 or len(dec) % 8 != 0:
            raise ValueError(f"Invalid plaintext size for EBNH encryption: {len(dec)}")
        out = bytearray(dec)
        for off in range(0, len(out), 8):
            L, R = struct.unpack_from(">II", out, off)
            L, R = self.enc_block(L, R)
            struct.pack_into(">II", out, off, L, R)
        return header8 + bytes(out)


def parse_bnh_blocks(dec: bytes, crc_salt: bytes) -> tuple[list[dict], bytes]:
    blocks: list[dict] = []
    pos = 0
    while pos + 0x18 <= len(dec) and dec[pos : pos + 4] == b'BNH"':
        bnh_sz = struct.unpack_from("<I", dec, pos + 4)[0]
        end = pos + 8 + bnh_sz
        if end > len(dec):
            raise ValueError(f"Truncated BNH\" block at {pos}: end={end} > {len(dec)}")
        bnh_hdr = dec[pos : pos + 0x18]
        bndls: list[dict] = []
        bpos = pos + 0x18
        while bpos + 0x3C <= end and dec[bpos : bpos + 4] == b"BNDL":
            bndl_sz, bndl_id, off1, sz1, bits1, crc1, off2, sz2, crc2 = struct.unpack_from(
                "<IIIIIIIII", dec, bpos + 4
            )
            hdr_tail = dec[bpos + 40 : bpos + 0x3C]
            pay_base = bpos + 0x3C
            if pay_base + bndl_sz > end:
                raise ValueError(f"Truncated BNDL chunk at {bpos}")
            d1 = dec[pay_base + off1 : pay_base + off1 + sz1]
            d2 = dec[pay_base + off2 : pay_base + off2 + sz2]

            calc_crc2 = zlib.crc32(d2 + crc_salt) & 0xFFFFFFFF
            if calc_crc2 != crc2:
                raise ValueError(
                    f"BNDL {hex(bndl_id)} d2 CRC32 mismatch: got {hex(calc_crc2)}, expected {hex(crc2)}"
                )
            if sz1 > 0:
                calc_crc1 = zlib.crc32(d1 + crc_salt) & 0xFFFFFFFF
                if calc_crc1 != crc1:
                    raise ValueError(
                        f"BNDL {hex(bndl_id)} d1 CRC32 mismatch: got {hex(calc_crc1)}, expected {hex(crc1)}"
                    )
                zlib.decompress(d1)
            u2 = zlib.decompress(d2)
            bndls.append(
                {
                    "bndl_id": bndl_id,
                    "bits1": bits1,
                    "crc1": crc1,
                    "hdr_tail": hdr_tail,
                    "d1": d1,
                    "u2": u2,
                    "bndl_sz": bndl_sz,
                }
            )
            bpos = pay_base + bndl_sz
        if bpos != end:
            raise ValueError(f"BNH\" tail mismatch: parsed up to {bpos}, expected {end}")
        blocks.append({"bnh_hdr": bnh_hdr, "bndls": bndls})
        pos = end
    return blocks, dec[pos:]


def serialize_bnh_blocks(blocks: list[dict], trailing: bytes, crc_salt: bytes) -> bytes:
    out = bytearray()
    for blk in blocks:
        blk_body = bytearray()
        for ch in blk["bndls"]:
            new_d2 = zlib.compress(ch["u2"], 6)
            new_crc2 = zlib.crc32(new_d2 + crc_salt) & 0xFFFFFFFF
            d1 = ch["d1"]
            new_off2 = 0
            new_sz2 = len(new_d2)
            new_off1 = len(new_d2)
            new_sz1 = len(d1)

            payload = bytearray(new_d2 + d1)
            pad_len = (8 - ((0x3C + len(payload)) % 8)) % 8
            if pad_len:
                payload.extend(b"\x00" * pad_len)
            new_bndl_sz = len(payload)

            bndl_hdr = struct.pack(
                "<4sIIIIIIIII",
                b"BNDL",
                new_bndl_sz,
                ch["bndl_id"],
                new_off1,
                new_sz1,
                ch["bits1"],
                ch["crc1"],
                new_off2,
                new_sz2,
                new_crc2,
            ) + ch["hdr_tail"]
            assert len(bndl_hdr) == 0x3C
            blk_body.extend(bndl_hdr)
            blk_body.extend(payload)

        new_bnh_sz = (0x18 - 8) + len(blk_body)
        bnh_hdr = bytearray(blk["bnh_hdr"])
        struct.pack_into("<I", bnh_hdr, 4, new_bnh_sz)
        out.extend(bnh_hdr)
        out.extend(blk_body)
    out.extend(trailing)
    return bytes(out)


def _get_bit(buf: bytes | bytearray, bit_idx: int) -> int:
    return (buf[bit_idx // 8] >> (7 - (bit_idx % 8))) & 1


def _set_bit(buf: bytearray, bit_idx: int, val: int) -> None:
    byte_i = bit_idx // 8
    mask = 1 << (7 - (bit_idx % 8))
    if val:
        buf[byte_i] |= mask
    else:
        buf[byte_i] &= ~mask


def read_bits_bytes(buf: bytes | bytearray, bit_off: int, n_bytes: int) -> bytes:
    out = bytearray(n_bytes)
    for bi in range(n_bytes):
        v = 0
        for k in range(8):
            v = (v << 1) | _get_bit(buf, bit_off + bi * 8 + k)
        out[bi] = v
    return bytes(out)


def write_bits_bytes(buf: bytearray, bit_off: int, data: bytes) -> None:
    for bi, b in enumerate(data):
        for k in range(8):
            _set_bit(buf, bit_off + bi * 8 + k, (b >> (7 - k)) & 1)


def read_bits_u16be(buf: bytes | bytearray, bit_off: int, n_chars: int) -> str:
    raw = read_bits_bytes(buf, bit_off, n_chars * 2)
    text = raw.decode("utf-16be", errors="strict")
    return text.split("\x00", 1)[0]


def write_bits_u16be(buf: bytearray, bit_off: int, text: str, n_chars: int) -> None:
    if len(text) >= n_chars:
        raise ValueError(f"String {text!r} too long for {n_chars}-char slot (needs NUL terminator)")
    encoded = text.encode("utf-16be")
    padded = encoded + b"\x00" * (n_chars * 2 - len(encoded))
    write_bits_bytes(buf, bit_off, padded)


def rshift_bits(buf: bytes, shift: int) -> bytes:
    if shift == 0:
        return buf
    out = bytearray(len(buf))
    for i in range(len(buf) - 1):
        out[i] = ((buf[i] << shift) | (buf[i + 1] >> (8 - shift))) & 0xFF
    out[-1] = (buf[-1] << shift) & 0xFF
    return bytes(out)


def count_u16be_hits(buf: bytes, needle_text: str) -> list[tuple[int, str]]:
    if not needle_text:
        return []
    pat = re.escape(needle_text.encode("utf-16be"))
    hits: list[tuple[int, str]] = []
    for sh in range(8):
        shifted = rshift_bits(buf, sh)
        for m in re.finditer(pat, shifted):
            hits.append((m.start() * 8 + sh, needle_text))
    return hits


def patch_career_mode_builds(
    buf: bytearray, old_first: str, old_last: str, first: str, last: str
) -> list[tuple[int, int, str]]:
    checks: list[tuple[int, int, str]] = []
    cur_last = read_bits_u16be(buf, 0, 20)
    cur_first = read_bits_u16be(buf, 320, 20)
    if cur_last == old_last:
        # Bytes 16..21 may hold template suffix ("ke\0"); verify bytes 22..40 are zero.
        tail_zeros = read_bits_bytes(buf, 176, 18)
        if any(tail_zeros):
            raise ValueError(f"Unexpected non-zero bytes in CareerModeBuilds surname tail: {tail_zeros.hex()}")
        write_bits_u16be(buf, 0, last, 20)
    elif cur_last != last:
        raise ValueError(f"CareerModeBuilds bit 0 expected {old_last!r} or {last!r}, got {cur_last!r}")
    checks.append((0, 20, last))

    if cur_first == old_first:
        tail_zeros = read_bits_bytes(buf, 320 + (len(old_first) + 1) * 16, 40 - (len(old_first) + 1) * 2)
        if any(tail_zeros):
            raise ValueError(f"Unexpected non-zero bytes in CareerModeBuilds first-name tail: {tail_zeros.hex()}")
        write_bits_u16be(buf, 320, first, 20)
    elif cur_first != first:
        raise ValueError(f"CareerModeBuilds bit 320 expected {old_first!r} or {first!r}, got {cur_first!r}")
    checks.append((320, 20, first))
    return checks


def patch_user_data(
    buf: bytearray, old_first: str, old_last: str, first: str, last: str
) -> list[tuple[int, int, str]]:
    full_name = f"{first} {last}"
    specs = [
        (96, 20, (old_last, full_name), full_name, True),
        (2191, 20, (old_last, last), last, False),
        (2511, 20, (old_first, first), first, False),
        (628688, 32, (old_first, first), first, False),
        (629200, 32, (old_last, last), last, False),
    ]
    checks: list[tuple[int, int, str]] = []
    for bit_off, n_chars, allowed_old, new_val, is_combined_hdr in specs:
        cur = read_bits_u16be(buf, bit_off, n_chars)
        if cur == new_val:
            checks.append((bit_off, n_chars, new_val))
            continue
        if cur not in allowed_old:
            raise ValueError(f"UserData bit {bit_off} expected {allowed_old!r}, got {cur!r}")
        if is_combined_hdr:
            # Original slot at byte 12 holds "Player\0" + "ile\0" tail at bytes 26..33; verify bytes 34..52 are zero.
            tail = read_bits_bytes(buf, bit_off + 22 * 8, 18)
            if any(tail):
                raise ValueError(f"UserData bytes 34..52 unexpectedly non-zero: {tail.hex()}")
        write_bits_u16be(buf, bit_off, new_val, n_chars)
        checks.append((bit_off, n_chars, new_val))
    return checks


def patch_generic_u2(
    buf: bytearray, old_first: str, old_last: str, first: str, last: str
) -> list[tuple[int, int, str]]:
    checks: list[tuple[int, int, str]] = []
    full_old = f"{old_first} {old_last}"
    full_new = f"{first} {last}"

    def try_replace_pairs(target_old: str, target_new: str, paired_with: str | None = None) -> None:
        pat = target_old.encode("utf-16be") + b"\x00\x00"
        new_b = target_new.encode("utf-16be") + b"\x00\x00"
        for sh in range(8):
            shifted = rshift_bits(bytes(buf), sh)
            for m in re.finditer(re.escape(pat), shifted):
                bit_pos = m.start() * 8 + sh
                if paired_with is not None:
                    win_start = max(0, m.start() - 64)
                    win_end = min(len(shifted), m.end() + 64)
                    if paired_with.encode("utf-16be") + b"\x00\x00" not in shifted[win_start:win_end]:
                        continue
                # Check how many trailing zero bytes follow the match to guarantee safe fit
                old_bytes_len = len(pat)
                extra_zero_bytes = 0
                cur_b = read_bits_bytes(buf, bit_pos + old_bytes_len * 8, max(0, len(new_b) - old_bytes_len))
                if len(new_b) > old_bytes_len and any(cur_b):
                    raise ValueError(
                        f"Generic patch at bit {bit_pos} cannot fit {target_new!r} without overwriting non-zero data"
                    )
                total_chars = max(len(target_old), len(target_new)) + 1
                if cur_b and not any(cur_b):
                    extra_zero_bytes = len(cur_b)
                _ = extra_zero_bytes
                write_bits_u16be(buf, bit_pos, target_new, total_chars)
                checks.append((bit_pos, total_chars, target_new))

    try_replace_pairs(full_old, full_new, paired_with=None)
    try_replace_pairs(old_first, first, paired_with=None)
    try_replace_pairs(old_last, last, paired_with=first)
    return checks


def atomic_write(path: pathlib.Path, content: bytes) -> None:
    tmp = path.with_name(f".{path.name}.tmp")
    tmp.write_bytes(content)
    os.replace(tmp, path)


def update_ini_and_account(first: str, last: str, dry_run: bool, verify_only: bool) -> list[str]:
    notes: list[str] = []
    if INI_PATH.exists():
        ini_text = INI_PATH.read_text(encoding="utf-8", errors="ignore")
        new_text = re.sub(r"(?m)^Name\s*=.*$", f"Name = {first}", ini_text)
        new_text = re.sub(r"(?m)^Surname\s*=.*$", f"Surname = {last}", new_text)
        if verify_only:
            ok = (f"Name = {first}" in ini_text and f"Surname = {last}" in ini_text)
            notes.append(f"NBA2K22.ini: {'VERIFIED' if ok else 'PENDING_RENAME'}")
        elif dry_run:
            ok = (f"Name = {first}" in new_text and f"Surname = {last}" in new_text)
            notes.append(f"NBA2K22.ini: [DRY-RUN] would set Name={first}, Surname={last} (ok={ok})")
        else:
            atomic_write(INI_PATH, new_text.encode("utf-8"))
            notes.append(f"NBA2K22.ini: UPDATED -> Name={first}, Surname={last}")
    else:
        notes.append("NBA2K22.ini: missing (skipped)")

    if ACCOUNT_NAME_PATH.exists():
        cur_acct = ACCOUNT_NAME_PATH.read_text(encoding="utf-8", errors="ignore").strip()
        target_acct = f"{first} {last}"
        if verify_only:
            ok = cur_acct == target_acct
            notes.append(f"account_name.txt: {'VERIFIED' if ok else f'CURRENT={cur_acct!r}'}")
        elif dry_run:
            notes.append(f"account_name.txt: [DRY-RUN] {cur_acct!r} -> {target_acct!r}")
        else:
            atomic_write(ACCOUNT_NAME_PATH, (target_acct + "\n").encode("utf-8"))
            notes.append(f"account_name.txt: UPDATED -> {target_acct!r}")
    else:
        notes.append("account_name.txt: missing (skipped)")
    return notes


def is_game_running() -> bool:
    res = subprocess.run(["pgrep", "-fi", r"NBA2K22\.exe"], capture_output=True, text=True)
    return res.returncode == 0 and bool(res.stdout.strip())


def main() -> int:
    parser = argparse.ArgumentParser(description="Bit-exact NBA 2K22 save/build renamer")
    parser.add_argument("--first", required=True, help="New first name (max 19 chars)")
    parser.add_argument("--last", required=True, help="New last name (max 19 chars)")
    parser.add_argument("--old-first", required=True, help="Current first name in save files")
    parser.add_argument("--old-last", required=True, help="Current last name in save files")
    parser.add_argument("--dry-run", action="store_true", help="Verify & simulate without writing disk")
    parser.add_argument("--verify-only", action="store_true", help="Verify existing files on disk only")
    args = parser.parse_args()

    if len(args.first) > 19 or len(args.last) > 19 or len(f"{args.first} {args.last}") > 19:
        print(
            f"ERROR: Name exceeds 19-char fixed UTF-16BE slot limit: first={len(args.first)}, "
            f"last={len(args.last)}, full={len(args.first) + 1 + len(args.last)}"
        )
        return 1

    if not args.dry_run and not args.verify_only and is_game_running():
        print(
            "ERROR: NBA2K22.exe is currently running. Exit NBA 2K22 completely before renaming save files "
            "so the game does not overwrite the changes on exit (use --dry-run to test safely)."
        )
        return 2

    if not EXE_PATH.exists():
        print(f"ERROR: Executable not found at {EXE_PATH}")
        return 1
    if not REMOTE_DIR.is_dir():
        print(f"ERROR: Steam remote save folder not found at {REMOTE_DIR}")
        return 1

    p_init, s_init, key, crc_salt = load_crypto_constants(EXE_PATH)
    bf = Blowfish2K(p_init, s_init, key)

    target_files = ["CareerModeBuilds", "UserData", "SaveDescriptions"]
    for p in sorted(REMOTE_DIR.iterdir()):
        if p.is_file() and re.match(r"^(MyCareer|mycareer)", p.name) and p.name not in target_files:
            target_files.append(p.name)

    pending_writes: list[tuple[pathlib.Path, bytes]] = []
    report_lines: list[str] = []

    for fname in target_files:
        fpath = REMOTE_DIR / fname
        if not fpath.exists():
            report_lines.append(f"{fname}: not present (skipped)")
            continue

        raw = fpath.read_bytes()
        header8, dec = bf.decrypt_ebnh(raw)
        blocks, trailing = parse_bnh_blocks(dec, crc_salt)

        if args.verify_only:
            u2_0 = blocks[0]["bndls"][0]["u2"]
            hits_old = count_u16be_hits(u2_0, args.old_first)
            if fname == "CareerModeBuilds":
                cur_l = read_bits_u16be(u2_0, 0, 20)
                cur_f = read_bits_u16be(u2_0, 320, 20)
                ok = (cur_f == args.first and cur_l == args.last and not hits_old)
                report_lines.append(
                    f"{fname}: {'VERIFIED' if ok else 'MISMATCH'} (first={cur_f!r}, last={cur_l!r}, "
                    f"crc_ok=True, remaining_old={len(hits_old)})"
                )
                if not ok:
                    return 1
            elif fname == "UserData":
                f_hdr = read_bits_u16be(u2_0, 96, 20)
                l_2191 = read_bits_u16be(u2_0, 2191, 20)
                f_2511 = read_bits_u16be(u2_0, 2511, 20)
                f_628k = read_bits_u16be(u2_0, 628688, 32)
                l_629k = read_bits_u16be(u2_0, 629200, 32)
                ok = (
                    f_hdr == f"{args.first} {args.last}"
                    and l_2191 == args.last
                    and f_2511 == args.first
                    and f_628k == args.first
                    and l_629k == args.last
                    and not hits_old
                )
                report_lines.append(
                    f"{fname}: {'VERIFIED' if ok else 'MISMATCH'} (hdr={f_hdr!r}, 2511/2191={f_2511!r}/{l_2191!r}, "
                    f"78586={f_628k!r}/{l_629k!r}, crc_ok=True, remaining_old={len(hits_old)})"
                )
                if not ok:
                    return 1
            else:
                hits_new = count_u16be_hits(u2_0, args.first)
                report_lines.append(
                    f"{fname}: VERIFIED (crc_ok=True, blocks={len(blocks)}, new_hits={len(hits_new)}, old_hits={len(hits_old)})"
                )
            continue

        expected_checks: dict[int, list[tuple[int, int, str]]] = {}
        u2_mut = bytearray(blocks[0]["bndls"][0]["u2"])
        if fname == "CareerModeBuilds":
            expected_checks[0] = patch_career_mode_builds(
                u2_mut, args.old_first, args.old_last, args.first, args.last
            )
            blocks[0]["bndls"][0]["u2"] = bytes(u2_mut)
        elif fname == "UserData":
            expected_checks[0] = patch_user_data(
                u2_mut, args.old_first, args.old_last, args.first, args.last
            )
            blocks[0]["bndls"][0]["u2"] = bytes(u2_mut)
        else:
            all_checks = []
            for bi, blk in enumerate(blocks):
                for ci, ch in enumerate(blk["bndls"]):
                    sub = bytearray(ch["u2"])
                    chks = patch_generic_u2(sub, args.old_first, args.old_last, args.first, args.last)
                    if chks:
                        ch["u2"] = bytes(sub)
                        all_checks.extend((bi, ci, *c) for c in chks)
            if not all_checks:
                hits_old = count_u16be_hits(bytes(u2_mut), args.old_first)
                report_lines.append(
                    f"{fname}: OK (no {args.old_first!r} occurrences across {len(blocks)} BNH block(s); CRC32 valid)"
                )
                continue

        new_dec = serialize_bnh_blocks(blocks, trailing, crc_salt)
        new_raw = bf.encrypt_ebnh(header8, new_dec)

        # Mandatory in-memory round-trip verification before touching disk
        rt_hdr8, rt_dec = bf.decrypt_ebnh(new_raw)
        if rt_hdr8 != header8:
            raise AssertionError(f"{fname} round-trip header8 mismatch")
        rt_blocks, rt_trailing = parse_bnh_blocks(rt_dec, crc_salt)
        if rt_trailing != trailing:
            raise AssertionError(f"{fname} round-trip trailing bytes mismatch")

        if fname in ("CareerModeBuilds", "UserData"):
            rt_u2 = rt_blocks[0]["bndls"][0]["u2"]
            for bit_off, n_chars, expected_val in expected_checks[0]:
                got = read_bits_u16be(rt_u2, bit_off, n_chars)
                if got != expected_val:
                    raise AssertionError(
                        f"{fname} round-trip mismatch at bit {bit_off}: got {got!r}, expected {expected_val!r}"
                    )
            rem_old = count_u16be_hits(rt_u2, args.old_first)
            if rem_old:
                raise AssertionError(f"{fname} still contains {args.old_first!r} at {rem_old}")
            pending_writes.append((fpath, new_raw))
            tag = "[DRY-RUN PASS]" if args.dry_run else "READY"
            report_lines.append(
                f"{fname}: {tag} round-trip CRC32=OK, fields={len(expected_checks[0])} verified, "
                f"old_hits=0, len={len(raw)}->{len(new_raw)}"
            )
        else:
            for bi, blk in enumerate(rt_blocks):
                for ci, ch in enumerate(blk["bndls"]):
                    rem_old = count_u16be_hits(ch["u2"], args.old_first)
                    if rem_old:
                        raise AssertionError(f"{fname} BNDL[{bi}][{ci}] still has {rem_old}")
            pending_writes.append((fpath, new_raw))
            tag = "[DRY-RUN PASS]" if args.dry_run else "READY"
            report_lines.append(
                f"{fname}: {tag} round-trip CRC32=OK, len={len(raw)}->{len(new_raw)}"
            )

    ini_notes = update_ini_and_account(args.first, args.last, args.dry_run, args.verify_only)

    if not args.dry_run and not args.verify_only and pending_writes:
        if not BACKUP_SCRIPT.exists():
            raise FileNotFoundError(f"Backup script missing: {BACKUP_SCRIPT}")
        subprocess.run(["/bin/bash", str(BACKUP_SCRIPT)], cwd=str(WORKSPACE), check=True)
        for fpath, new_raw in pending_writes:
            atomic_write(fpath, new_raw)
        report_lines = [ln.replace("READY", "UPDATED") for ln in report_lines]

    print("=== NBA 2K22 Save Renamer ===")
    for ln in report_lines + ini_notes:
        print(" ", ln)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
