"""Normalize x86-32 near returns when guest MPX is disabled."""

class NearReturn:
    mnemonic = "ret"

    def __init__(self, original):
        self.original = original

    def __getattr__(self, name):
        return getattr(self.original, name)


class Decoder:
    def __init__(self, decoder):
        self.decoder = decoder

    def disasm(self, data, start):
        for insn in self.decoder.disasm(data, start):
            # Preserve the full prefixed length and immediate. Never strip F2
            # from string, floating point, far or operand-size-prefixed ops.
            raw = insn.bytes
            if insn.mnemonic == "bnd ret" and (
                raw == b"\xf2\xc3" or (len(raw) == 4 and raw[:2] == b"\xf2\xc2")
            ):
                yield NearReturn(insn)
            else:
                yield insn
