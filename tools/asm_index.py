"""IRA disassembly indexer for populous_prg.asm and populous_main.asm."""

from __future__ import annotations

import re
from dataclasses import dataclass, field
from pathlib import Path
from typing import Dict, List, Optional, Tuple

LABEL_RE = re.compile(r"^([A-Za-z_.$][A-Za-z0-9_.$]*):\s*$")
ADDR_RE = re.compile(r";([0-9a-fA-F]{4,6})(?::\s*([0-9a-fA-F]+))?(?:\s|$)")
SECTION_RE = re.compile(r"^\s*SECTION\s+[^\s,]+,(\w+)")

# Rebased origin used in src/populous_prg.asm vs Hunk 0 offset 0
TARGET_META = {
    "populous.prg": {
        "asm": "src/populous_prg.asm",
        "retail": "build/retail/files/populous.prg",
        "rebase": 0x3E1E8,
        "crt_start_sym": "_strcpy",
    },
    "populous": {
        "asm": "src/populous_main.asm",
        "retail": "build/retail/files/populous",
        "rebase": 0x0,
        "crt_start_sym": None,
    },
}


def normalize_target(name: str) -> str:
    n = name.lower()
    if n in ("prg", "populous.prg", "game"):
        return "populous.prg"
    if n in ("main", "populous", "launcher", "populous_main"):
        return "populous"
    raise ValueError(f"Unknown target {name!r}; expected 'populous.prg' (prg) or 'populous' (main)")


@dataclass
class AsmLine:
    lineno: int
    section: str
    addr: Optional[int]  # Hunk-0 relative offset when in CODE
    raw_addr: Optional[int]
    hex_bytes: str
    text: str
    label: Optional[str] = None


@dataclass
class FuncInfo:
    name: str
    offset: int  # Hunk 0 byte offset
    size: int
    kind: str  # "c", "asm", "crt", "data"
    frame_size: Optional[int] = None
    callees: List[str] = field(default_factory=list)
    callers: List[str] = field(default_factory=list)


def load_asm_lines(repo_root: Path, target: str) -> List[AsmLine]:
    meta = TARGET_META[target]
    rebase = meta["rebase"]
    asm_path = repo_root / meta["asm"]
    section = "HEADER"
    lines: List[AsmLine] = []
    for idx, raw in enumerate(asm_path.read_text(encoding="latin1").splitlines(), start=1):
        sm = SECTION_RE.match(raw)
        if sm:
            section = sm.group(1).upper()
        lm = LABEL_RE.match(raw)
        label = lm.group(1) if lm else None
        am = ADDR_RE.search(raw)
        raw_addr: Optional[int] = None
        addr: Optional[int] = None
        hex_bytes = ""
        if am:
            raw_addr = int(am.group(1), 16)
            addr = raw_addr - rebase if section == "CODE" else raw_addr
            hex_bytes = am.group(2) or ""
        lines.append(
            AsmLine(
                lineno=idx,
                section=section,
                addr=addr,
                raw_addr=raw_addr,
                hex_bytes=hex_bytes,
                text=raw,
                label=label,
            )
        )
    return lines


def discover_functions(
    repo_root: Path,
    target: str,
    code_size: int,
    hunk_symbols: Optional[List[Tuple[str, int]]] = None,
) -> List[FuncInfo]:
    """Identify functions, their byte spans, kind (c/asm/crt/data), and call graph."""
    lines = load_asm_lines(repo_root, target)
    code_lines = [ln for ln in lines if ln.section == "CODE"]

    # Build ordered entry points:
    # For populous.prg, prefer HUNK_SYMBOL entries (original Bullfrog symbols);
    # for stripped populous, use SUB_* labels from populous_main.asm.
    entries: List[Tuple[int, str]] = []
    if hunk_symbols:
        seen = set()
        for name, off in sorted(hunk_symbols, key=lambda x: x[1]):
            if off < code_size and off not in seen:
                # Normalize leading dot (.begin -> _begin) to match asm
                entries.append((off, name))
                seen.add(off)
    else:
        # Collect SUB_* labels and their next instruction offset
        pending_label: Optional[str] = None
        for ln in code_lines:
            if ln.label:
                if ln.label.startswith("SUB_") or ln.label.startswith("_"):
                    pending_label = ln.label
            elif pending_label and ln.addr is not None:
                entries.append((ln.addr, pending_label))
                pending_label = None

    entries.sort(key=lambda x: x[0])

    # Index code lines by offset for quick span slicing
    crt_start_sym = TARGET_META[target]["crt_start_sym"]
    crt_start_off: Optional[int] = None
    if crt_start_sym:
        for off, name in entries:
            if name == crt_start_sym:
                crt_start_off = off
                break

    funcs: List[FuncInfo] = []
    by_name: Dict[str, FuncInfo] = {}

    for i, (off, name) in enumerate(entries):
        next_off = entries[i + 1][0] if i + 1 < len(entries) else code_size
        size = max(0, next_off - off)
        span_lines = [
            ln for ln in code_lines if ln.addr is not None and off <= ln.addr < next_off
        ]
        kind = "asm"
        frame_size: Optional[int] = None
        if crt_start_off is not None and off >= crt_start_off:
            kind = "crt"
        else:
            # Check if first few instructions contain LINK.W A5,#...
            for idx, ln in enumerate(span_lines[:3]):
                m = re.search(r"LINK\.W\s+A5,#(-?\$?[0-9a-fA-F]+)", ln.text)
                if m:
                    raw_f = m.group(1)
                    if raw_f.startswith("-$"):
                        frame_size = int(raw_f[2:], 16)
                    elif raw_f.startswith("$"):
                        frame_size = int(raw_f[1:], 16)
                    else:
                        frame_size = abs(int(raw_f))
                    # Hand-written 68k asm routines often use LINK.W A5,#0 + MOVEM.L saving
                    # caller-saved scratch regs (D0-D3/A0-A1), which Aztec C68k never saves.
                    is_hand_asm = False
                    if frame_size == 0 and idx + 1 < len(span_lines):
                        nxt = span_lines[idx + 1].text
                        if re.search(r"\bMOVEM\.L\s+[^,]*\b(?:D[0-3]|A[01])\b", nxt):
                            is_hand_asm = True
                    kind = "asm" if is_hand_asm else "c"
                    break
            # Pure data tables embedded in CODE (e.g. _icon_data, _font_data)
            if kind == "asm" and span_lines and all(
                re.match(r"^\s*DC\.[BWL]\b", ln.text) for ln in span_lines[:5]
            ):
                kind = "data"

        callees: List[str] = []
        for ln in span_lines:
            cm = re.search(r"\b(?:JSR|BSR(?:\.[SW])?)\s+\(?([A-Za-z_.$][A-Za-z0-9_.$]*)", ln.text)
            if cm:
                callee = cm.group(1)
                if callee not in callees:
                    callees.append(callee)

        fi = FuncInfo(
            name=name,
            offset=off,
            size=size,
            kind=kind,
            frame_size=frame_size,
            callees=callees,
        )
        funcs.append(fi)
        by_name[name] = fi

    # Populate reverse callers
    for fi in funcs:
        for callee in fi.callees:
            target_fi = by_name.get(callee)
            if target_fi and fi.name not in target_fi.callers:
                target_fi.callers.append(fi.name)

    return funcs


def extract_strings(repo_root: Path, target: str) -> List[Tuple[str, int, str]]:
    """Return (section, addr, literal) for DC.B quoted strings in the asm listing."""
    lines = load_asm_lines(repo_root, target)
    results: List[Tuple[str, int, str]] = []
    last_addr = 0
    for ln in lines:
        if ln.addr is not None:
            last_addr = ln.addr
        m = re.search(r'DC\.B\s+"([^"]+)"', ln.text)
        if m:
            results.append((ln.section, last_addr, m.group(1)))
    return results
