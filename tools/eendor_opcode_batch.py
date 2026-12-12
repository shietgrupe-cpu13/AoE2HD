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
