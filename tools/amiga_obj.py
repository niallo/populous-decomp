"""Manx Aztec C68k v3.6a object (.o) parser and retail byte/relocation comparator."""

from __future__ import annotations

import struct
from dataclasses import dataclass, field
from pathlib import Path
from typing import Dict, List, Optional, Tuple

M_MAGIC_36 = 0x414A  # Manx 680x0 v3.6 object magic ('AJ')

S_ABS = 1
S_CODE = 2
S_DATA = 3
S_UND = 7
S_BSS = 9

SF_HAVTYPE = 0x01
SF_DATAREF = 0x02
SF_HAVCLAS = 0x04
SF_GLOBL = 0x08
SF_HAVSEG = 0x10


@dataclass
class ObjSymbol:
    index: int
    name: str
    stype: int
    flags: int
    value: int


@dataclass
class ObjReloc:
    offset: int  # Byte offset within CODE segment
    kind: str  # "A4_16", "PC_16", "ABS_32", "ABS_16"
    symbol: str  # Resolved symbol name (or "<DATA+off>" / "<CODE+off>")
    addend: int = 0
    size: int = 2


@dataclass
class ParsedObject:
    path: str
    code: bytes
    data: bytes
    bss_size: int
    symbols: List[ObjSymbol]
    locals: List[ObjSymbol] = field(default_factory=list)
    relocs: List[ObjReloc] = field(default_factory=list)

    def code_symbols(self) -> List[ObjSymbol]:
        return sorted(
            [s for s in self.symbols if (s.stype & 0x0F) == S_CODE],
            key=lambda s: s.value,
        )

    def function_span(self, name: str) -> Tuple[int, int]:
        """Return (start, end) byte offsets in CODE for symbol `name`."""
        csyms = self.code_symbols()
        for i, sym in enumerate(csyms):
            if sym.name == name:
                end = csyms[i + 1].value if i + 1 < len(csyms) else len(self.code)
                return sym.value, end
        raise KeyError(f"Code symbol {name!r} not found in {self.path}")


def _read_item_expr(
    buf: bytes, p: int, globals_list: List[ObjSymbol]
) -> Tuple[str, int, int]:
    """Parse a single Manx relocation target item; returns (sym_name, addend, new_p)."""
    b = buf[p]
    p += 1
    hi = b & 0xF0
    lo = b & 0x0F

    if hi == 0x70:  # GBLSYM
        idx = (buf[p] << 4) | lo
        p += 1
        sym_name = globals_list[idx].name if idx < len(globals_list) else f"<gbl#{idx}>"
        return sym_name, 0, p
    if hi == 0x60:  # LCLSYM
        idx = (buf[p] << 4) | lo
        p += 1
        return f"<lcl#{idx}>", 0, p
    if hi == 0xA0:  # CODEREF (12-bit code offset)
        off = (buf[p] << 4) | lo
        p += 1
        return "<CODE>", off, p
    if hi == 0xB0:  # DATAREF (12-bit data offset)
        off = (buf[p] << 4) | lo
        p += 1
        return "<DATA>", off, p
    if hi == 0xC0:  # BSSREF (12-bit bss offset)
        off = (buf[p] << 4) | lo
        p += 1
        return "<BSS>", off, p
    if hi == 0x30:  # SMLINT (0..15)
        return "<ABS>", lo, p
    if hi == 0x40:  # SMLNEG (-16..-1)
        return "<ABS>", lo - 16, p
    if hi == 0x50:  # MEDINT (12-bit signed, excess-2048)
        val = ((buf[p] << 4) | lo) - 0x800
        p += 1
        return "<ABS>", val, p
    if hi == 0x20:  # EXPR (binary op: ADD=1, SUB=2, ...)
        op = lo
        lhs_sym, lhs_add, p = _read_item_expr(buf, p, globals_list)
        rhs_sym, rhs_add, p = _read_item_expr(buf, p, globals_list)
        if op == 1:  # ADD
            if rhs_sym == "<ABS>":
                return lhs_sym, lhs_add + rhs_add, p
            if lhs_sym == "<ABS>":
                return rhs_sym, lhs_add + rhs_add, p
        elif op == 2 and rhs_sym == "<ABS>":  # SUB
            return lhs_sym, lhs_add - rhs_add, p
        return f"({lhs_sym} op{op} {rhs_sym})", lhs_add, p
    if b == 0xF3:  # LRGINT (16-bit signed, little-endian in Manx .o stream)
        val = struct.unpack("<h", buf[p : p + 2])[0]
        return "<ABS>", val, p + 2
    if b == 0xFC:  # HUGINT (32-bit signed)
        val = struct.unpack(">i", buf[p : p + 4])[0]
        return "<ABS>", val, p + 4
    if b == 0xF7:  # LRGCODE
        off = struct.unpack(">I", buf[p : p + 4])[0]
        return "<CODE>", off, p + 4
    if b == 0xF8:  # LRGDATA
        off = struct.unpack(">I", buf[p : p + 4])[0]
        return "<DATA>", off, p + 4
    if b == 0xFB:  # LRGBSS
        off = struct.unpack(">I", buf[p : p + 4])[0]
        return "<BSS>", off, p + 4

    raise ValueError(f"Unsupported Manx expr item 0x{b:02x} at offset 0x{p - 1:x}")


def parse_aztec36_object(path: Path) -> ParsedObject:
    """Parse a Manx Aztec C68k v3.6a .o file."""
    buf = path.read_bytes()
    if len(buf) < 36:
        raise ValueError(f"Object file too small: {path}")

    (
        magic,
        _name,
        m_code,
        m_data,
        m_static,
        m_nglobal,
        m_nlocal,
        m_recs,
        m_global,
        m_local,
        _m_next,
        _m_nfix,
    ) = struct.unpack(">H8sIIIHHHHHHH", buf[:36])

    if magic != M_MAGIC_36:
        raise ValueError(
            f"Unsupported object magic 0x{magic:04x} in {path} (expected 0x414a Aztec 3.6)"
        )

    # Parse global symbol table
    globals_list: List[ObjSymbol] = []
    gp = m_global * 4
    for i in range(m_nglobal):
        s_type = buf[gp]
        s_flags = buf[gp + 1]
        s_value = struct.unpack(">H", buf[gp + 2 : gp + 4])[0]
        gp += 4
        if s_flags & SF_HAVSEG:
            gp += 2
        if s_flags & SF_HAVCLAS:
            gp += 2
        if s_flags & SF_HAVTYPE:
            gp += 2
        nul = buf.index(0, gp)
        sym_name = buf[gp:nul].decode("latin1", errors="replace")
        gp = nul + 1
        globals_list.append(ObjSymbol(i, sym_name, s_type, s_flags, s_value))

    # Parse local symbol table (used for string literals & static labels in CODE/DATA)
    locals_list: List[ObjSymbol] = []
    lp = m_local * 4
    for i in range(m_nlocal):
        if lp + 4 > len(buf):
            break
        s_type = buf[lp]
        s_flags = buf[lp + 1]
        s_value = struct.unpack(">H", buf[lp + 2 : lp + 4])[0]
        lp += 4
        if s_flags & SF_HAVSEG:
            lp += 2
        if s_flags & SF_HAVCLAS:
            lp += 2
        if s_flags & SF_HAVTYPE:
            lp += 2
        locals_list.append(ObjSymbol(i, f"<lcl#{i}>", s_type, s_flags, s_value))

    # Parse CODE (and DATA) record streams
    code = bytearray()
    data = bytearray()
    relocs: List[ObjReloc] = []
    cur = code
    in_code = True
    p = m_recs * 4
    end = m_global * 4

    while p < end:
        b = buf[p]
        p += 1
        if b == 0x00:  # THEEND
            break
        hi = b & 0xF0
        lo = b & 0x0F

        if hi == 0x10:  # ABSDATA: (lo + 1) raw bytes
            n = lo + 1
            cur.extend(buf[p : p + n])
            p += n
        elif hi == 0x80:  # SPACE: zero-fill
            n = (lo << 8) | buf[p]
            p += 1
            cur.extend(b"\x00" * n)
        elif hi == 0xD0:  # SEGREL: A4-relative small-data reference
            sub = buf[p]
            p += 1
            is_dst = (sub & 0x80) != 0
            back = sub & 0x7F
            # Patch the preceding 68k opcode word from A5 (reg 5) to A4 (reg 4)
            if in_code and len(cur) >= back:
                op_pos = len(cur) - back
                op_word = struct.unpack(">H", cur[op_pos : op_pos + 2])[0]
                if is_dst:
                    # Destination register in MOVE is bits 11..9 (5 -> 4)
                    if ((op_word >> 9) & 7) == 5:
                        op_word = (op_word & ~(7 << 9)) | (4 << 9)
                else:
                    # Source EA register is bits 2..0 (5 -> 4)
                    if (op_word & 7) == 5:
                        op_word = (op_word & ~7) | 4
                struct.pack_into(">H", cur, op_pos, op_word)
            sym_name, addend, p = _read_item_expr(buf, p, globals_list)
            if in_code:
                relocs.append(ObjReloc(len(cur), "A4_16", sym_name, addend, size=2))
            cur.extend(b"\x00\x00")
        elif b == 0xFA:  # WREL: 16-bit PC-relative relocation
            sym_name, addend, p = _read_item_expr(buf, p, globals_list)
            if in_code:
                relocs.append(ObjReloc(len(cur), "PC_16", sym_name, addend, size=2))
            cur.extend(b"\x00\x00")
        elif b == 0xFD:  # LEXPR: 32-bit absolute relocation
            sym_name, addend, p = _read_item_expr(buf, p, globals_list)
            if in_code:
                relocs.append(ObjReloc(len(cur), "ABS_32", sym_name, addend, size=4))
            cur.extend(b"\x00\x00\x00\x00")
        elif b == 0xF4:  # USECODE
            cur = code
            in_code = True
        elif b == 0xF5:  # USEDATA
            cur = data
            in_code = False
        elif hi in (0x20, 0x60, 0x70, 0xA0, 0xB0, 0xC0):  # 16-bit expr/ref
            p -= 1
            sym_name, addend, p = _read_item_expr(buf, p, globals_list)
            if in_code:
                relocs.append(ObjReloc(len(cur), "ABS_16", sym_name, addend, size=2))
            cur.extend(b"\x00\x00")
        elif b == 0xF1:  # BEXPR (1-byte)
            _sym, _add, p = _read_item_expr(buf, p, globals_list)
            cur.append(0)
        elif b == 0xF2:  # BREL (1-byte PC-rel)
            _sym, _add, p = _read_item_expr(buf, p, globals_list)
            cur.append(0)
        elif b == 0xFE:  # LREL (32-bit PC-rel)
            sym_name, addend, p = _read_item_expr(buf, p, globals_list)
            if in_code:
                relocs.append(ObjReloc(len(cur), "PC_32", sym_name, addend, size=4))
            cur.extend(b"\x00\x00\x00\x00")
        elif b == 0xFF:  # NLINE (debug line marker)
            continue
        else:
            raise ValueError(f"Unsupported Manx record 0x{b:02x} at offset 0x{p - 1:x} in {path}")

    return ParsedObject(
        path=str(path),
        code=bytes(code[:m_code]),
        data=bytes(data[:m_data]),
        bss_size=m_static,
        symbols=globals_list,
        locals=locals_list,
        relocs=relocs,
    )


@dataclass
class CompareResult:
    exact: bool
    retail_size: int
    cand_size: int
    matching_bytes: int
    first_diff_offset: Optional[int]
    resolved_cand: bytes
    retail_bytes: bytes
    reloc_errors: List[str]
    reloc_count: int


def compare_function(
    retail_code: bytes,
    retail_offset: int,
    retail_size: int,
    obj: ParsedObject,
    symbol: str,
    code_symbols: Dict[str, int],
    data_bindings: Dict[str, dict],
) -> CompareResult:
    """Resolve candidate relocations against retail symbols/bindings and compare bytes."""
    fn_start, fn_end = obj.function_span(symbol)
    cand = bytearray(obj.code[fn_start:fn_end])
    retail = retail_code[retail_offset : retail_offset + retail_size]

    reloc_errors: List[str] = []
    fn_relocs = [r for r in obj.relocs if fn_start <= r.offset < fn_end]
    reloc_offs = {r.offset - fn_start for r in fn_relocs}

    # Resolve intra-object JSR (sym,PC) (0x4eba disp16) baked directly by Aztec as
    obj_sym_by_off = {s.value: s.name for s in obj.code_symbols()}
    for pos in range(0, len(cand) - 3, 2):
        if cand[pos] == 0x4E and cand[pos + 1] == 0xBA and (pos + 2) not in reloc_offs:
            raw_disp = struct.unpack(">h", cand[pos + 2 : pos + 4])[0]
            obj_target = fn_start + pos + 2 + raw_disp
            target_sym = obj_sym_by_off.get(obj_target)
            if target_sym and target_sym in code_symbols:
                thunk_sym = "__" + target_sym
                if (
                    thunk_sym in data_bindings
                    and pos + 4 <= len(retail)
                    and struct.unpack(">H", retail[pos : pos + 2])[0] == 0x4EAC
                ):
                    struct.pack_into(">H", cand, pos, 0x4EAC)
                    struct.pack_into(">H", cand, pos + 2, data_bindings[thunk_sym]["a4_disp"] & 0xFFFF)
                else:
                    pc_at_disp = retail_offset + pos + 2
                    new_disp = (code_symbols[target_sym] - pc_at_disp) & 0xFFFF
                    struct.pack_into(">H", cand, pos + 2, new_disp)

    for r in fn_relocs:
        rel_off = r.offset - fn_start
        if r.kind == "A4_16":
            b = data_bindings.get(r.symbol) or data_bindings.get("__" + r.symbol)
            if b is not None:
                disp = (b["a4_disp"] + r.addend) & 0xFFFF
                struct.pack_into(">H", cand, rel_off, disp)
            elif r.symbol in code_symbols:
                # Aztec ln converts (sym,A4) [EA 0x2c] to (sym,PC) [EA 0x3a] when sym is in CODE
                if rel_off >= 2:
                    op_word = struct.unpack(">H", cand[rel_off - 2 : rel_off])[0]
                    if (op_word & 0x3F) == 0x2C:
                        op_word = (op_word & ~0x3F) | 0x3A
                        struct.pack_into(">H", cand, rel_off - 2, op_word)
                pc_at_disp = retail_offset + rel_off
                disp = (code_symbols[r.symbol] + r.addend - pc_at_disp) & 0xFFFF
                struct.pack_into(">H", cand, rel_off, disp)
            else:
                reloc_errors.append(
                    f"+0x{rel_off:x}: unbound A4 symbol {r.symbol!r} (addend {r.addend})"
                )
                continue
        elif r.kind == "PC_16":
            if r.symbol == "<CODE>":
                # Intra-object PC-relative reference (e.g. string literal in CODE)
                disp = (r.addend - r.offset) & 0xFFFF
                struct.pack_into(">H", cand, rel_off, disp)
                continue
            if r.symbol.startswith("<lcl#"):
                lidx = int(r.symbol[5:-1])
                if lidx < len(obj.locals):
                    lsym = obj.locals[lidx]
                    if (lsym.stype & 0x0F) == S_CODE:
                        disp = (lsym.value + r.addend - r.offset) & 0xFFFF
                        struct.pack_into(">H", cand, rel_off, disp)
                        continue
            target_off = code_symbols.get(r.symbol)
            thunk_sym = "__" + r.symbol
            # Check if Aztec ln converted JSR (sym,PC) / LEA (sym,PC) into an A4 thunk
            use_thunk = False
            if thunk_sym in data_bindings and rel_off >= 2 and rel_off <= len(retail):
                rop = struct.unpack(">H", retail[rel_off - 2 : rel_off])[0]
                cop = struct.unpack(">H", cand[rel_off - 2 : rel_off])[0]
                if (cop == 0x4EBA and rop == 0x4EAC) or (
                    (cop & 0xF1FF) == 0x41FA and (rop & 0xF1FF) == 0x41EC
                ):
                    use_thunk = True
            if use_thunk:
                cop = struct.unpack(">H", cand[rel_off - 2 : rel_off])[0]
                if cop == 0x4EBA:
                    struct.pack_into(">H", cand, rel_off - 2, 0x4EAC)
                else:
                    struct.pack_into(">H", cand, rel_off - 2, (cop & ~0x3F) | 0x2C)
                disp = (data_bindings[thunk_sym]["a4_disp"] + r.addend) & 0xFFFF
                struct.pack_into(">H", cand, rel_off, disp)
            elif target_off is not None:
                # 68k PC-relative displacement is relative to the address of the displacement word
                pc_at_disp = retail_offset + rel_off
                disp = (target_off + r.addend - pc_at_disp) & 0xFFFF
                struct.pack_into(">H", cand, rel_off, disp)
            elif r.symbol in data_bindings:
                # Aztec ln converts LEA (sym,PC),An (0x41fa/0x43fa/...) to LEA (sym,A4),An (0x41ec/...)
                if rel_off >= 2:
                    op_word = struct.unpack(">H", cand[rel_off - 2 : rel_off])[0]
                    if (op_word & 0x3F) == 0x3A:
                        op_word = (op_word & ~0x3F) | 0x2C
                        struct.pack_into(">H", cand, rel_off - 2, op_word)
                disp = (data_bindings[r.symbol]["a4_disp"] + r.addend) & 0xFFFF
                struct.pack_into(">H", cand, rel_off, disp)
            else:
                reloc_errors.append(
                    f"+0x{rel_off:x}: unknown PC_16 target {r.symbol!r} (addend {r.addend})"
                )
                continue
        elif r.kind == "ABS_32":
            if r.symbol in code_symbols:
                val = code_symbols[r.symbol] + r.addend
                struct.pack_into(">I", cand, rel_off, val & 0xFFFFFFFF)
            elif r.symbol in data_bindings:
                val = int(data_bindings[r.symbol]["offset"], 0) + r.addend
                struct.pack_into(">I", cand, rel_off, val & 0xFFFFFFFF)
            else:
                reloc_errors.append(
                    f"+0x{rel_off:x}: unbound ABS_32 symbol {r.symbol!r} (addend {r.addend})"
                )
        else:
            reloc_errors.append(f"+0x{rel_off:x}: unsupported reloc kind {r.kind} -> {r.symbol}")

    cand_bytes = bytes(cand)
    min_len = min(len(retail), len(cand_bytes))
    matching = sum(1 for i in range(min_len) if retail[i] == cand_bytes[i])
    first_diff: Optional[int] = None
    for i in range(min_len):
        if retail[i] != cand_bytes[i]:
            first_diff = i
            break
    if first_diff is None and len(retail) != len(cand_bytes):
        first_diff = min_len

    exact = (len(retail) == len(cand_bytes)) and (first_diff is None) and (not reloc_errors)
    return CompareResult(
        exact=exact,
        retail_size=len(retail),
        cand_size=len(cand_bytes),
        matching_bytes=matching,
        first_diff_offset=first_diff,
        resolved_cand=cand_bytes,
        retail_bytes=retail,
        reloc_errors=reloc_errors,
        reloc_count=len(fn_relocs),
    )
