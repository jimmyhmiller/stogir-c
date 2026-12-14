"""Read Stogir assembly and check the linked bytes in controlled code comparisons."""
import re

from hybrid import run, symbols


# stogir-cc -S prints the actual encoded bytes, with relocations and local
# labels spelled as GAS directives. Keep each definition and its labels intact.
BLOCK = re.compile(rb'^\.section \.text,"ax",@progbits\n\.balign \d+\n'
                   rb'\.type (\w+), @function\n.*?^\.size \1, [^\n]+\n', re.M | re.S)


def functions(asm):
    blocks = {m[1].decode(): m.group() for m in BLOCK.finditer(asm)}
    if not blocks or len(blocks) != asm.count(b", @function\n"):
        raise ValueError("Expected stogir-cc assembly with one .text block per function")
    return blocks


# -S encodes instructions as bytes. A jump table outside .text uses local
# labels numbered by byte offset, which can change when any function grows.
LOCAL = re.compile(rb"\.Lstogir_b[0-9]+\b")
DEFINITION = re.compile(rb"^(\.Lstogir_b[0-9]+):", re.M)
SLOT = re.compile(rb"\x00(\w+)\x00|\x01(\w+)\x01")
LITERAL = re.compile(rb'^\.section \.rodata,"a",@progbits\n(\.balign \d+)\n'
                     rb'\.type (L\.str\.\d+), @object\n\2:\n((?:\.byte [0-9,]+\n)+)'
                     rb'\.size \2, \. - \2\n', re.M)
# File-scope objects have ordinary names. Function-scope statics have
# generated names. Compare the entire definition in either case, including
# section, alignment, relocations and size. Leave jump tables in place.
STATIC = re.compile(rb'^\.section \.(?:data(?:\.rel\.ro)?|rodata),"aw?",@progbits\n'
                    rb'\.balign \d+\n\.type ((?!L__stogir_)\w+), @object\n\1:\n'
                    rb'(?:\.(?:byte|quad|long|fill) [^\n\x01]+\n)+\.size \1, \. - \1\n', re.M)
TABLE = re.compile(rb"^\.type (L__stogir_\d+), @object$", re.M)
GENERATED = re.compile(rb"(?<![\w.$])(?:L\.str\.\d+|L__stogir_\d+)(?![\w.$])")


def match_symbols(reference, candidate):
    """Undo renumbering of pooled literals and generated jump tables."""
    def literals(asm):
        rows = LITERAL.findall(asm)
        names = {(align, data): name for align, name, data in rows}
        if len(names) != len(rows):
            raise ValueError("Ambiguous pooled literal")
        return names

    old, new = literals(reference), literals(candidate)
    if old.keys() != new.keys():
        raise ValueError("Pooled literals changed")
    rename = {new[key]: old[key] for key in old}
    # Tables stay in data order. Assembly checks the targets and the
    # caller compares all data directives after renaming the symbols.
    before, after = TABLE.findall(reference), TABLE.findall(candidate)
    if len(before) != len(after):
        raise ValueError("Number of generated tables changed")
    rename.update(zip(after, before))
    return GENERATED.sub(lambda m: rename.get(m[0], m[0]), candidate)


def shared_data(template):
    """Compare complete definitions even when local statics are emitted in a new order."""
    data = SLOT.sub(lambda m: b"" if m[1] else m[0], template)
    # Every selected literal was checked by match_symbols before parsing.
    data = LITERAL.sub(b"", data)
    return STATIC.sub(b"", data), sorted(m.group() for m in STATIC.finditer(data))


class Assembly:
    def __init__(self, asm):
        if b"\x00" in asm or b"\x01" in asm:
            raise ValueError("Unexpected control character in assembly")
        self.blocks = functions(asm)
        self.targets = {name: [] for name in self.blocks}
        labels = {}
        for name, block in self.blocks.items():
            for i, label in enumerate(DEFINITION.findall(block)):
                if label in labels:
                    raise ValueError(f"Duplicate local label in {name}")
                labels[label] = (name, f".Lswap_{name}_{i}".encode())

        def replace(match):
            label = match.group()
            if label not in labels:
                raise ValueError(f"Missing jump target {label!r}")
            name, target = labels[label]
            self.targets[name].append(target)
            return b"\x01" + name.encode() + b"\x01"

        data = BLOCK.sub(lambda m: b"\x00" + m[1] + b"\x00", asm)
        self.template = LOCAL.sub(replace, data)
        for name, block in self.blocks.items():
            if any(labels.get(label, (None,))[0] != name for label in LOCAL.findall(block)):
                raise ValueError(f"Non-local branch in {name}")
            self.blocks[name] = LOCAL.sub(lambda m: labels[m[0]][1], block)


def linked_text(exe, names):
    """Capture the actual instructions including resolved call displacements."""
    header = run(["objdump", "-h", exe]).decode()
    start = int(next(line.split()[3] for line in header.splitlines()
                     if line.split()[1:2] == [".text"]), 16)
    raw = exe.with_suffix(".bin")
    run(["objcopy", "--only-section=.text", "-O", "binary", exe, raw])
    text = raw.read_bytes()
    raw.unlink()
    return start, text, symbols(exe, names=names)
