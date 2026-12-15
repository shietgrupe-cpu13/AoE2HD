"""Exercise the pinned lifter with synthetic x86 only."""
import subprocess
import sys
from types import SimpleNamespace

sys.path.insert(0, "upstream/recomp")
from recompile import Recompiler, has_fallthrough
from near_return import Decoder, MpxBranch, NearReturn
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn.x86_const import UC_X86_REG_ESP, UC_X86_REG_EIP

cpu = Recompiler(dict(functions=[], imports=[], switches=[]),
                 SimpleNamespace(OPTIONAL_HEADER=SimpleNamespace(ImageBase=0), sections=[]))
cpu.md = Decoder(cpu.md)
cpu._decoded = {}
cpu.emitted_entries = {}
cpu.dropped_entries = []
checks = []
for hexcode in ("f2c3", "f2c21000", "c3", "c21000", "f2ae"):
    data = bytes.fromhex(hexcode)
    ins = next(cpu.md.disasm(data, 0x1000))
    assert ins.size == len(data)
    if hexcode == "f2ae":
        assert not isinstance(ins, MpxBranch)
        continue
    assert ins.mnemonic == "ret" and not has_fallthrough(ins.mnemonic)
    cpu.begin_function()
    stmts = cpu.translate(ins, 0x1000)
    u = Uc(UC_ARCH_X86, UC_MODE_32)
    u.mem_map(0x1000, 0x3000)
    u.mem_write(0x1000, data)
    u.mem_write(0x2000, (0x3000).to_bytes(4, "little"))
    u.reg_write(UC_X86_REG_ESP, 0x2000)
    u.emu_start(0x1000, 0x3000, count=1)
    assert u.reg_read(UC_X86_REG_EIP) == 0x3000
    sp = u.reg_read(UC_X86_REG_ESP)
    checks.append(f"void run{hexcode}(Cpu *cpu) {{ {' '.join(stmts)} }}")
    checks.append(f"void check{hexcode}(void) {{ Cpu c={{8192}}; run{hexcode}(&c); assert(c.esp == {sp}); }}")

branches = {
    "f27500": "jne", "f20f8500000000": "jne", "f2e800000000": "call",
    "f2ff10": "call", "f2e900000000": "jmp", "f2ffe0": "jmp", "f27300": "jae",
}
for hexcode, mnemonic in branches.items():
    ins = next(cpu.md.disasm(bytes.fromhex(hexcode), 0x1000))
    assert isinstance(ins, MpxBranch) and not isinstance(ins, NearReturn)
    assert ins.mnemonic == mnemonic and ins.size == len(bytes.fromhex(hexcode))
    assert ins.bytes == bytes.fromhex(hexcode)
    cpu.begin_function()
    assert cpu.translate(ins, 0x1000), f"BND {mnemonic} did not translate"
    if mnemonic == "jmp":
        assert not has_fallthrough(ins.mnemonic)
    elif mnemonic in ("jne", "jae"):
        assert has_fallthrough(ins.mnemonic)

source = "#include <assert.h>\ntypedef struct { unsigned esp; } Cpu;\n"
source += "\n".join(checks) + "\nint main(void) {"
source += "".join(line.split()[1].split("(")[0] + "();" for line in checks[1::2]) + "}"
subprocess.run(["cc", "-x", "c", "-", "-o", "check-return"], input=source, text=True, check=True)
subprocess.run(["./check-return"], check=True)
cpu.code_at = lambda addr, size: bytes.fromhex("0f050f05f2c3")
body, good, bad = cpu.emit_function(dict(name="fixture", ea=4096, end=4102,
    size=6, chunks=[dict(start=4096, end=4102)]))
assert (good, bad) == (1, 2) and body.count("recomp_not_lifted") == 2
print("4 returns matched Unicorn stack deltas; 7 BND branches normalized; 1 non-branch prefix and 2 independent stops")
