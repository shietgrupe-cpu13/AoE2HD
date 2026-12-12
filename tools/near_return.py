"""Normalize BND-prefixed control flow when guest MPX is disabled."""

JCC = frozenset((
    "ja", "jae", "jb", "jbe", "jc", "je", "jg", "jge", "jl", "jle",
    "jna", "jnae", "jnb", "jnbe", "jnc", "jne", "jng", "jnge", "jnl",
    "jnle", "jno", "jnp", "jns", "jnz", "jo", "jp", "jpe", "jpo",
    "js", "jz",
))


class MpxBranch:
    def __init__(self, original, mnemonic):
        self.original = original
        self.mnemonic = mnemonic

    def __getattr__(self, name):
        return getattr(self.original, name)


class NearReturn(MpxBranch):
    def __init__(self, original):
        super().__init__(original, "ret")


class Decoder:
    def __init__(self, decoder):
        self.decoder = decoder

    def disasm(self, data, start):
        for insn in self.decoder.disasm(data, start):
            # Preserve the full prefixed length and operands. The BND prefix
            # only affects MPX bounds-register preservation; this guest has no
            # MPX state. Never strip F2 from non-branch instructions.
            raw = insn.bytes
            if not insn.mnemonic.startswith("bnd ") or not raw.startswith(b"\xf2"):
                yield insn
                continue
            mnemonic = insn.mnemonic[4:]
            if mnemonic == "ret" and (
                raw == b"\xf2\xc3" or (len(raw) == 4 and raw[:2] == b"\xf2\xc2")
            ):
                yield NearReturn(insn)
            elif mnemonic in JCC or mnemonic in ("call", "jmp"):
                yield MpxBranch(insn, mnemonic)
            else:
                yield insn
