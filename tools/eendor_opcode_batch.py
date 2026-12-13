"""Add tested x86 opcode handlers to the pinned Eendor emitter at runtime.

The patch is generic and does not modify the pinned upstream checkout. The
private batch lifter installs these handlers only for the exact pinned emitter.
"""
from __future__ import annotations

from capstone import CS_OP_IMM, CS_OP_MEM, CS_OP_REG

from lift import Unsupported


def _op_pmulld(self, insn, ops):
    return self._lanewise(insn, ops, "u32", 4, lambda a, b: f"({a} * {b})")


def _op_pmaxsd(self, insn, ops):
    return self._lanewise(
        insn, ops, "i32", 4, lambda a, b: f"({a} > {b} ? {a} : {b})")


def _op_palignr(self, insn, ops):
    if len(ops) != 3 or ops[2].type != CS_OP_IMM:
        raise Unsupported("palignr operand form")
    imm = ops[2].imm & 0xFF
    dst_index, dst, src, lines = self._simd_sources(insn, ops)
    for lane in range(16):
        index = imm + lane
        if index < 16:
            value = f"{src}.u8[{index}]"
        elif index < 32:
            value = f"{dst}.u8[{index - 16}]"
        else:
            value = "0u"
        lines.append(f"cpu->xmm[{dst_index}].u8[{lane}] = {value};")
    return lines


def _op_pmovzxbd(self, insn, ops):
    if len(ops) != 2:
        raise Unsupported("pmovzxbd operand form")
    dst = self._xmm_index(insn, ops[0])
    src = ops[1]
    temp = self.tmp()
    if src.type == CS_OP_REG and self._is_xmm(insn, src):
        lines = [f"Xmm {temp} = cpu->xmm[{self._xmm_index(insn, src)}];"]
        for lane in range(4):
            lines.append(f"cpu->xmm[{dst}].u32[{lane}] = {temp}.u8[{lane}];")
        return lines
    if src.type == CS_OP_MEM and src.size == 4:
        address = self.mem_address(insn, src)
        lines = [f"uint32_t {temp}_address = {address};"]
        for lane in range(4):
            lines.append(
                f"cpu->xmm[{dst}].u32[{lane}] = recomp_read8({temp}_address + {lane}u);")
        return lines
    raise Unsupported("pmovzxbd source form")


def _op_pinsrb(self, insn, ops):
    if len(ops) != 3 or ops[2].type != CS_OP_IMM:
        raise Unsupported("pinsrb operand form")
    dst = self._xmm_index(insn, ops[0])
    src = self.operand(insn, ops[1])
    if src.size not in (1, 4):
        raise Unsupported("pinsrb source width")
    value = self.tmp()
    lane = ops[2].imm & 0x0F
    return [f"uint32_t {value} = {src.read};",
            f"cpu->xmm[{dst}].u8[{lane}] = (uint8_t){value};"]


def _x87_integer_arithmetic(self, insn, ops, operator: str):
    if len(ops) != 1 or ops[0].type != CS_OP_MEM or ops[0].size not in (2, 4):
        raise Unsupported(f"{insn.mnemonic} operand form")
    op = ops[0]
    bits = op.size * 8
    address = self.mem_address(insn, op)
    value = self.tmp()
    return [f"int{bits}_t {value} = (int{bits}_t)recomp_read{bits}({address});",
            f"{self._st(0)} = {self._st(0)} {operator} (double){value};"]


def _op_fidiv(self, insn, ops):
    return _x87_integer_arithmetic(self, insn, ops, "/")


def _op_fisub(self, insn, ops):
    return _x87_integer_arithmetic(self, insn, ops, "-")


def _op_pcmpistri(self, insn, ops):
    if len(ops) != 3 or ops[2].type != CS_OP_IMM:
        raise Unsupported("pcmpistri operand form")
    control = ops[2].imm & 0xFF
    if control not in (0x0C, 0x40, 0x41, 0x15):
        raise Unsupported(f"pcmpistri control 0x{control:02x}")
    count, field = (8, "u16") if control & 1 else (16, "u8")
    dst = self._xmm_index(insn, ops[0])
    a, b = self.tmp(), self.tmp()
    len_a, len_b, mask = self.tmp(), self.tmp(), self.tmp()
    i, j = self.tmp(), self.tmp()
    lines = [f"Xmm {a} = cpu->xmm[{dst}];"]
    if ops[1].type == CS_OP_REG and self._is_xmm(insn, ops[1]):
        lines.append(f"Xmm {b} = cpu->xmm[{self._xmm_index(insn, ops[1])}];")
    elif ops[1].type == CS_OP_MEM and ops[1].size == 16:
        address = self.mem_address(insn, ops[1])
        lines.extend([f"Xmm {b};", f"__builtin_memcpy(&{b}, recomp_ptr({address}), sizeof({b}));"])
    else:
        raise Unsupported("pcmpistri source form")

    lines.extend([
        f"uint32_t {len_a} = 0u, {len_b} = 0u;",
        f"while ({len_a} < {count}u && {a}.{field}[{len_a}] != 0u) ++{len_a};",
        f"while ({len_b} < {count}u && {b}.{field}[{len_b}] != 0u) ++{len_b};",
        f"uint32_t {mask} = 0u;",
    ])
    if control == 0x15:
        # Unsigned word ranges, negative polarity includes invalid B lanes.
        lines.extend([
            f"for (uint32_t {i} = 0; {i} < {len_b}; ++{i}) {{",
            f"  for (uint32_t {j} = 0; {j} + 1 < {len_a}; {j} += 2) {{",
            f"    if ({a}.u16[{j}] <= {b}.u16[{i}] && {b}.u16[{i}] <= {a}.u16[{j}+1]) {{",
            f"      {mask} |= 1u << {i}; break;",
            "    }",
            "  }",
            "}",
            f"{mask} ^= 0xffu;",
        ])
    elif control in (0x40, 0x41):
        lines.extend([
            f"for (uint32_t {i} = 0u; {i} < {len_b}; ++{i}) {{",
            f"  for (uint32_t {j} = 0u; {j} < {len_a}; ++{j}) {{",
            f"    if ({b}.{field}[{i}] == {a}.{field}[{j}]) {{ {mask} |= (1u << {i}); break; }}",
            "  }",
            "}",
        ])
    else:
        equal, k = self.tmp(), self.tmp()
        lines.extend([
            f"for (uint32_t {i} = 0u; {i} < 16u; ++{i}) {{",
            f"  if ({i} + {len_a} > {len_b}) break;",
            f"  uint32_t {equal} = 1u;",
            f"  for (uint32_t {k} = 0u; {k} < {len_a}; ++{k}) {{",
            f"    if ({a}.u8[{k}] != {b}.u8[{i} + {k}]) {equal} = 0u;",
            "  }",
            f"  if ({equal}) {mask} |= (1u << {i});",
            "}",
        ])

    index, bit = self.tmp(), self.tmp()
    lines.extend([f"uint32_t {index} = {count}u;", f"uint32_t {bit} = {mask};"])
    if control & 0x40:
        lines.extend([
            f"if ({bit}) {{ {index} = 31u - (uint32_t)__builtin_clz({bit}); }}",
        ])
    else:
        lines.extend([
            f"if ({bit}) {{ {index} = (uint32_t)__builtin_ctz({bit}); }}",
        ])
    lines.extend([
        f"cpu->ecx = {index};",
        "cpu->flags_op = FLAGS_NONE;",
        "cpu->flags_eager &= ~(FLAG_CF | FLAG_PF | FLAG_AF | FLAG_ZF | FLAG_SF | FLAG_OF);",
        f"cpu->flags_eager |= ({mask} != 0u ? FLAG_CF : 0u) |",
        f"  ({len_b} < {count}u ? FLAG_ZF : 0u) | ({len_a} < {count}u ? FLAG_SF : 0u) |",
        f"  (({mask} & 1u) ? FLAG_OF : 0u);",
    ])
    return lines


def _ymm_index(self, insn, op):
    name = insn.reg_name(op.reg).lower() if op.type == CS_OP_REG else ""
    if not name.startswith("ymm") or not name[3:].isdigit():
        raise Unsupported("expected a YMM register operand")
    index = int(name[3:])
    if not 0 <= index < 8:
        raise Unsupported("YMM register outside 32-bit guest state")
    return index


def _ymm_source(self, insn, op):
    """Return low/high Xmm temporaries and their aligned-safe load statements."""
    low, high = self.tmp(), self.tmp()
    if op.type == CS_OP_REG:
        index = _ymm_index(self, insn, op)
        lines = [f"Xmm {low} = cpu->xmm[{index}];",
                 f"Xmm {high} = cpu->ymm_hi[{index}];"]
    elif op.type == CS_OP_MEM and op.size == 32:
        address = self.mem_address(insn, op)
        base = self.tmp()
        lines = [f"uint32_t {base} = {address};", f"Xmm {low}, {high};",
                 f"__builtin_memcpy(&{low}, recomp_ptr({base}), sizeof({low}));",
                 f"__builtin_memcpy(&{high}, recomp_ptr({base} + 16u), sizeof({high}));"]
    else:
        raise Unsupported("256-bit YMM source form")
    return low, high, lines


def _op_vpxor(self, insn, ops):
    if len(ops) != 3:
        raise Unsupported("vpxor operand form")
    if ops[0].size == 32:
        return _op_vxorps(self, insn, ops)
    if not all(op.size == 16 and op.type == CS_OP_REG and self._is_xmm(insn, op)
               for op in ops):
        raise Unsupported("vpxor operand form")
    dst, a, b = (self._xmm_index(insn, op) for op in ops)
    lines = [f"cpu->xmm[{dst}].u32[{i}] = cpu->xmm[{a}].u32[{i}] ^ cpu->xmm[{b}].u32[{i}];"
             for i in range(4)]
    return lines + [f"cpu->ymm_hi[{dst}] = (Xmm){{0}};"]


def _op_vxorps(self, insn, ops):
    if len(ops) != 3:
        raise Unsupported("vxorps operand form")
    dst = _ymm_index(self, insn, ops[0])
    a_low, a_high, a_lines = _ymm_source(self, insn, ops[1])
    b_low, b_high, b_lines = _ymm_source(self, insn, ops[2])
    lines = a_lines + b_lines
    for lane in range(4):
        lines.append(f"cpu->xmm[{dst}].u32[{lane}] = {a_low}.u32[{lane}] ^ {b_low}.u32[{lane}];")
        lines.append(f"cpu->ymm_hi[{dst}].u32[{lane}] = {a_high}.u32[{lane}] ^ {b_high}.u32[{lane}];")
    return lines


def _ymm_equal(self, insn, ops, field, lanes, ones):
    if len(ops) != 3:
        raise Unsupported(f"{insn.mnemonic} operand form")
    dst = _ymm_index(self, insn, ops[0])
    a_low, a_high, a_lines = _ymm_source(self, insn, ops[1])
    b_low, b_high, b_lines = _ymm_source(self, insn, ops[2])
    lines = a_lines + b_lines
    for lane in range(lanes):
        lines.append(f"cpu->xmm[{dst}].{field}[{lane}] = ({a_low}.{field}[{lane}] == {b_low}.{field}[{lane}] ? {ones} : 0u);")
        lines.append(f"cpu->ymm_hi[{dst}].{field}[{lane}] = ({a_high}.{field}[{lane}] == {b_high}.{field}[{lane}] ? {ones} : 0u);")
    return lines


def _op_vpcmpeqb(self, insn, ops):
    return _ymm_equal(self, insn, ops, "u8", 16, "0xffu")


def _op_vpcmpeqw(self, insn, ops):
    return _ymm_equal(self, insn, ops, "u16", 8, "0xffffu")


def _op_vpmovmskb(self, insn, ops):
    if len(ops) != 2:
        raise Unsupported("vpmovmskb operand form")
    dst = self.operand(insn, ops[0])
    if dst.kind != "reg" or dst.size != 4:
        raise Unsupported("vpmovmskb destination form")
    src = _ymm_index(self, insn, ops[1])
    mask = self.tmp()
    lines = [f"uint32_t {mask} = 0u;"]
    for lane in range(16):
        lines.append(f"if (cpu->xmm[{src}].u8[{lane}] & 0x80u) {mask} |= (1u << {lane});")
        lines.append(f"if (cpu->ymm_hi[{src}].u8[{lane}] & 0x80u) {mask} |= (1u << {lane + 16});")
    lines.extend(self.assign(dst, mask))
    return lines


def _loop(self, insn, ops, condition: str):
    if len(ops) != 1 or ops[0].type != CS_OP_IMM:
        raise Unsupported(f"{insn.mnemonic} target form")
    target = ops[0].imm
    if not self._target_in_function(target) and target not in self.functions:
        raise Unsupported(f"{insn.mnemonic} unresolved branch target")
    count = self.tmp()
    uses_cx = 0x67 in insn.prefix
    if uses_cx:
        prelude = [f"uint16_t {count} = (uint16_t)cpu->ecx - 1u;",
                   f"cpu->ecx = (cpu->ecx & 0xFFFF0000u) | {count};"]
    else:
        prelude = ["cpu->ecx -= 1u;", f"uint32_t {count} = cpu->ecx;"]
    body = self._branch_to(target, "  ")
    return prelude + [f"if (({count} != 0u) && ({condition})) {{"] + body + ["}"]


def _op_loop(self, insn, ops):
    return _loop(self, insn, ops, "1")


def _op_loope(self, insn, ops):
    return _loop(self, insn, ops, "recomp_flag_zf(cpu)")


def _op_loopne(self, insn, ops):
    return _loop(self, insn, ops, "!recomp_flag_zf(cpu)")


def _op_pushal(self, insn, ops):
    if 0x66 in insn.prefix:
        raise Unsupported("16-bit pusha form")
    old_esp = self.tmp()
    lines = [f"uint32_t {old_esp} = cpu->esp;"]
    lines += self.push32("cpu->eax")
    lines += self.push32("cpu->ecx")
    lines += self.push32("cpu->edx")
    lines += self.push32("cpu->ebx")
    lines += self.push32(old_esp)
    lines += self.push32("cpu->ebp")
    lines += self.push32("cpu->esi")
    lines += self.push32("cpu->edi")
    return lines


def _op_popal(self, insn, ops):
    if 0x66 in insn.prefix:
        raise Unsupported("16-bit popa form")
    lines = []
    for register in ("edi", "esi", "ebp"):
        value = self.tmp()
        lines += self.pop32(value)
        lines.append(f"cpu->{register} = {value};")
    lines.append("cpu->esp += 4u;")
    for register in ("ebx", "edx", "ecx", "eax"):
        value = self.tmp()
        lines += self.pop32(value)
        lines.append(f"cpu->{register} = {value};")
    return lines


def install(emitter_class) -> None:
    """Install the generic semantic batch on the pinned Eendor Emitter class."""
    handlers = {
        "_op_pmulld": _op_pmulld,
        "_op_palignr": _op_palignr,
        "_op_pmaxsd": _op_pmaxsd,
        "_op_pmovzxbd": _op_pmovzxbd,
        "_op_pinsrb": _op_pinsrb,
        "_op_fidiv": _op_fidiv,
        "_op_fisub": _op_fisub,
        "_op_pcmpistri": _op_pcmpistri,
        "_op_vxorps": _op_vxorps,
        "_op_vpxor": _op_vpxor,
        "_op_vpcmpeqb": _op_vpcmpeqb,
        "_op_vpcmpeqw": _op_vpcmpeqw,
        "_op_vpmovmskb": _op_vpmovmskb,
        "_op_loop": _op_loop,
        "_op_loope": _op_loope,
        "_op_loopne": _op_loopne,
        "_op_pushal": _op_pushal,
        "_op_popal": _op_popal,
    }
    for name, handler in handlers.items():
        if hasattr(emitter_class, name):
            raise RuntimeError(f"pinned Eendor already defines {name}; review the patch")
        setattr(emitter_class, name, handler)
