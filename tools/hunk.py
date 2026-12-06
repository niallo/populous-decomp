"""AmigaDOS Hunk executable parser (HUNK_CODE/DATA/BSS/RELOC32/SYMBOL)."""

from __future__ import annotations

import struct
from dataclasses import dataclass, field
from pathlib import Path
from typing import Dict, List, Optional, Tuple

HUNK_CODE = 0x3E9
HUNK_DATA = 0x3EA
HUNK_BSS = 0x3EB
HUNK_RELOC32 = 0x3EC
HUNK_SYMBOL = 0x3F0
HUNK_DEBUG = 0x3F1
HUNK_END = 0x3F2
HUNK_HEADER = 0x3F3

MEMF_CHIP = 1 << 30
MEMF_FAST = 1 << 31

AZTEC_A4_BIAS = 0x7FFE  # +32766 bytes into Hunk 1 (standard Manx Aztec C68k)


@dataclass
class HunkSegment:
    index: int
    kind: str  # "CODE", "DATA", "BSS"
    alloc_size: int
    mem_type: str  # "ANY", "CHIP", "FAST"
    data: bytes = b""
    reloc32: List[Tuple[int, int]] = field(default_factory=list)  # (offset, target_hunk)
    symbols: List[Tuple[str, int]] = field(default_factory=list)  # (name, offset)


@dataclass
class HunkExecutable:
    path: str
    hunks: List[HunkSegment]

    def segment(self, index: int) -> HunkSegment:
        return self.hunks[index]

    def symbol_map(self, hunk_index: int) -> Dict[str, int]:
        return {name: off for name, off in self.hunks[hunk_index].symbols}

    def all_symbols(self) -> Dict[str, Tuple[int, int]]:
        out: Dict[str, Tuple[int, int]] = {}
        for h in self.hunks:
            for name, off in h.symbols:
                out[name] = (h.index, off)
        return out

    def detect_a4_offset(self) -> Optional[int]:
        """Return Hunk 1 byte offset of Aztec C _A4 base if _geta4 is present."""
        if len(self.hunks) < 2:
            return None
        code = self.hunks[0]
        sym_map = self.symbol_map(0)
        if "_geta4" in sym_map:
            off = sym_map["_geta4"]
            # LEA _A4,A4 => 49f9 <u32 offset into Hunk 1>
            if off + 6 <= len(code.data) and code.data[off : off + 2] == b"\x49\xf9":
                return struct.unpack(">I", code.data[off + 2 : off + 6])[0]
        # Fallback for stripped Aztec C binaries: scan for 49f9 <00007ffe> 4e75
        idx = code.data.find(b"\x49\xf9\x00\x00\x7f\xfe\x4e\x75")
        if idx >= 0:
            return AZTEC_A4_BIAS
        return None


def _mem_type(size_word: int) -> str:
    if size_word & MEMF_CHIP:
        return "CHIP"
    if size_word & MEMF_FAST:
        return "FAST"
    return "ANY"


def parse_hunk_executable(path: Path) -> HunkExecutable:
    buf = path.read_bytes()
    p = 0
    end = len(buf)

    if end < 4:
        raise ValueError(f"File too small to be an Amiga Hunk executable: {path}")

    htype = struct.unpack(">I", buf[p : p + 4])[0]
    p += 4
    if (htype & 0x3FFFFFFF) != HUNK_HEADER:
        raise ValueError(f"Expected HUNK_HEADER (0x3f3), got {hex(htype)} in {path}")

    # Skip resident library names
    while True:
        nlongs = struct.unpack(">I", buf[p : p + 4])[0]
        p += 4
        if nlongs == 0:
            break
        p += nlongs * 4

    num_hunks, first_hunk, last_hunk = struct.unpack(">3I", buf[p : p + 12])
    p += 12
    count = last_hunk - first_hunk + 1
    size_words = struct.unpack(f">{count}I", buf[p : p + count * 4])
    p += count * 4

    hunks: List[HunkSegment] = []
    cur_idx = 0
    cur_seg: Optional[HunkSegment] = None

    while p < end and cur_idx < num_hunks:
        raw_type = struct.unpack(">I", buf[p : p + 4])[0]
        p += 4
        htype = raw_type & 0x3FFFFFFF

        if htype in (HUNK_CODE, HUNK_DATA):
            nlongs = struct.unpack(">I", buf[p : p + 4])[0]
            p += 4
            seg_bytes = buf[p : p + nlongs * 4]
            p += nlongs * 4
            sw = size_words[cur_idx]
            cur_seg = HunkSegment(
                index=cur_idx,
                kind="CODE" if htype == HUNK_CODE else "DATA",
                alloc_size=(sw & 0x3FFFFFFF) * 4,
                mem_type=_mem_type(sw),
                data=seg_bytes,
            )
            hunks.append(cur_seg)
        elif htype == HUNK_BSS:
            _nlongs = struct.unpack(">I", buf[p : p + 4])[0]
            p += 4
            sw = size_words[cur_idx]
            cur_seg = HunkSegment(
                index=cur_idx,
                kind="BSS",
                alloc_size=(sw & 0x3FFFFFFF) * 4,
                mem_type=_mem_type(sw),
                data=b"",
            )
            hunks.append(cur_seg)
        elif htype == HUNK_RELOC32:
            assert cur_seg is not None
            while True:
                rcount = struct.unpack(">I", buf[p : p + 4])[0]
                p += 4
                if rcount == 0:
                    break
                target = struct.unpack(">I", buf[p : p + 4])[0]
                p += 4
                offs = struct.unpack(f">{rcount}I", buf[p : p + rcount * 4])
                p += rcount * 4
                for off in offs:
                    cur_seg.reloc32.append((off, target))
        elif htype == HUNK_SYMBOL:
            assert cur_seg is not None
            while True:
                nlongs = struct.unpack(">I", buf[p : p + 4])[0]
                p += 4
                if nlongs == 0:
                    break
                raw_name = buf[p : p + nlongs * 4]
                p += nlongs * 4
                sym_off = struct.unpack(">I", buf[p : p + 4])[0]
                p += 4
                name = raw_name.split(b"\x00", 1)[0].decode("latin1", errors="replace")
                cur_seg.symbols.append((name, sym_off))
        elif htype == HUNK_DEBUG:
            nlongs = struct.unpack(">I", buf[p : p + 4])[0]
            p += 4 + nlongs * 4
        elif htype == HUNK_END:
            cur_idx += 1
            cur_seg = None
        else:
            raise ValueError(f"Unsupported hunk type {hex(htype)} at offset {hex(p - 4)}")

    return HunkExecutable(path=str(path), hunks=hunks)


def to_signed16(val: int) -> int:
    val &= 0xFFFF
    return val - 0x10000 if val >= 0x8000 else val
