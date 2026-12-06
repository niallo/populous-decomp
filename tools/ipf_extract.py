"""Pure-Python SPS/CAPS IPF decoder and AmigaDOS OFS/FFS extractor."""

from __future__ import annotations

import hashlib
import struct
import zipfile
from pathlib import Path
from typing import Dict, List, Tuple

PINNED_SHA256 = {
    "Populous.ipf": "82dd5dbb9e3690e14d1ac1e83831c217b37f6ba125fe67a233973d637101e1ce",
    "populous_hs.adf": "d436254f2e228eddb643a5f2d64e6d164cf8163b184d155e56850ba46d65b120",
    "populous.prg": "24aad78f9b4624c7434f1fd609910a7fff55a318a6741d823916108fa81ccb01",
    "populous": "bc75cec70c7a243353bca0ad1c0e445925575d05cab0fd6d81c96a1fb0af27eb",
}


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def _interleave_odd_even(odd_bytes: bytes, even_bytes: bytes) -> bytes:
    """Recombine AmigaDOS pre-MFM odd and even bit planes into raw bytes."""
    out = bytearray(len(odd_bytes) * 2)
    idx = 0
    for o, e in zip(odd_bytes, even_bytes):
        v = 0
        for i in range(8):
            v = (v << 2) | (((o >> (7 - i)) & 1) << 1) | ((e >> (7 - i)) & 1)
        out[idx] = (v >> 8) & 0xFF
        out[idx + 1] = v & 0xFF
        idx += 2
    return bytes(out)


def load_ipf_bytes(source: Path) -> bytes:
    """Read Populous.ipf either directly or from a zip archive."""
    if source.suffix.lower() == ".zip":
        with zipfile.ZipFile(source) as zf:
            for info in zf.infolist():
                if info.filename.lower().endswith(".ipf"):
                    return zf.read(info.filename)
        raise ValueError(f"No .ipf file found inside {source}")
    return source.read_bytes()


def decode_ipf_to_adf(ipf_bytes: bytes) -> Tuple[bytes, dict]:
    """Decode CAPS encoderType=1 AmigaDOS IPF image into a 901,120-byte ADF."""
    pos = 0
    info_meta: dict = {}
    imge: Dict[int, Tuple[int, int, int]] = {}
    data: Dict[int, bytes] = {}

    while pos < len(ipf_bytes):
        tag = ipf_bytes[pos : pos + 4].decode("ascii", errors="replace")
        length, _crc = struct.unpack(">II", ipf_bytes[pos + 4 : pos + 12])
        if length < 12:
            raise ValueError(f"Invalid IPF record length {length} for {tag} at {pos}")
        rec = ipf_bytes[pos + 12 : pos + length]
        pos += length
        if tag == "INFO":
            vals = struct.unpack(">21I", rec[:84])
            info_meta = {
                "media_type": vals[0],
                "encoder_type": vals[1],
                "encoder_rev": vals[2],
                "sps_id": vals[3],
                "file_rev": vals[4],
                "min_track": vals[6],
                "max_track": vals[7],
                "min_side": vals[8],
                "max_side": vals[9],
            }
        elif tag == "IMGE":
            vals = struct.unpack(">17I", rec[:68])
            track, side, block_count, data_key = vals[0], vals[1], vals[10], vals[13]
            imge[data_key] = (track, side, block_count)
        elif tag == "DATA":
            data_size, _bit_size, _data_crc, data_key = struct.unpack(">4I", rec[:16])
            data[data_key] = ipf_bytes[pos : pos + data_size]
            pos += data_size

    adf = bytearray(80 * 2 * 11 * 512)
    decoded_sectors = 0

    for dk, (track, side, bcount) in imge.items():
        if track >= 80 or bcount != 11:
            continue
        raw = data[dk]
        for bi in range(bcount):
            doff = struct.unpack(">8I", raw[bi * 32 : (bi + 1) * 32])[7]
            p = doff
            payload = bytearray()
            while p < len(raw):
                op = raw[p]
                p += 1
                dtype = op & 0x1F
                if dtype == 0:
                    break
                nlen = op >> 5
                clen = int.from_bytes(raw[p : p + nlen], "big")
                p += nlen
                if dtype == 2:
                    payload.extend(raw[p : p + clen])
                if dtype in (1, 2, 3, 4):
                    p += clen
            if len(payload) == 540:
                sec_info = _interleave_odd_even(payload[0:2], payload[2:4])
                if (
                    sec_info[0] == 0xFF
                    and sec_info[1] == track * 2 + side
                    and sec_info[2] < 11
                ):
                    sec = sec_info[2]
                    sec_data = _interleave_odd_even(
                        payload[28 : 28 + 256], payload[28 + 256 : 28 + 512]
                    )
                    lba = (track * 2 + side) * 11 + sec
                    adf[lba * 512 : (lba + 1) * 512] = sec_data
                    decoded_sectors += 1

    if decoded_sectors != 1760:
        raise ValueError(f"Expected 1760 AmigaDOS sectors, decoded {decoded_sectors}")

    info_meta["decoded_sectors"] = decoded_sectors
    return bytes(adf), info_meta


def _read_amiga_file(adf: bytes, hdr_blk: int, is_ffs: bool) -> bytes:
    b = adf[hdr_blk * 512 : (hdr_blk + 1) * 512]
    size = struct.unpack(">I", b[324:328])[0]
    out = bytearray()
    if not is_ffs:
        cur = struct.unpack(">I", b[16:20])[0]
        while cur and len(out) < size:
            db = adf[cur * 512 : (cur + 1) * 512]
            dsize = struct.unpack(">I", db[12:16])[0]
            out.extend(db[24 : 24 + dsize])
            cur = struct.unpack(">I", db[16:20])[0]
    else:
        cur_hdr = hdr_blk
        while cur_hdr and len(out) < size:
            hb = adf[cur_hdr * 512 : (cur_hdr + 1) * 512]
            high_seq = struct.unpack(">I", hb[8:12])[0]
            ptrs = struct.unpack(">72I", hb[24 : 24 + 72 * 4])
            for p in reversed(ptrs[72 - high_seq :]):
                if len(out) >= size:
                    break
                out.extend(adf[p * 512 : (p + 1) * 512])
            cur_hdr = struct.unpack(">I", hb[504:508])[0]
    return bytes(out[:size])


def extract_adf_tree(adf: bytes, out_dir: Path) -> List[dict]:
    """Extract all files and directories from an AmigaDOS OFS/FFS ADF."""
    if adf[:3] != b"DOS":
        raise ValueError(f"Not an AmigaDOS disk image: header={adf[:4]!r}")
    is_ffs = (adf[3] & 1) == 1
    max_blk = len(adf) // 512
    extracted: List[dict] = []

    def walk_dir(dir_blk: int, rel_prefix: Path) -> None:
        dblock = adf[dir_blk * 512 : (dir_blk + 1) * 512]
        ht = struct.unpack(">72I", dblock[24 : 24 + 72 * 4])
        for blk in ht:
            while blk != 0 and blk < max_blk:
                b = adf[blk * 512 : (blk + 1) * 512]
                sec_type = struct.unpack(">i", b[508:512])[0]
                nlen = b[432]
                name = b[433 : 433 + nlen].decode("latin1", errors="replace")
                rel_path = rel_prefix / name
                target = out_dir / rel_path
                if sec_type == 2:  # ST_USERDIR
                    target.mkdir(parents=True, exist_ok=True)
                    walk_dir(blk, rel_path)
                elif sec_type == -3:  # ST_FILE
                    content = _read_amiga_file(adf, blk, is_ffs)
                    target.parent.mkdir(parents=True, exist_ok=True)
                    target.write_bytes(content)
                    extracted.append(
                        {
                            "path": rel_path.as_posix(),
                            "size": len(content),
                            "sha256": sha256_bytes(content),
                        }
                    )
                blk = struct.unpack(">I", b[496:500])[0]

    out_dir.mkdir(parents=True, exist_ok=True)
    walk_dir(880, Path())
    extracted.sort(key=lambda item: item["path"])
    return extracted
