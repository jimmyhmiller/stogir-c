"""Build interchangeable out-of-line functions from one C translation unit.

This is a diagnostic for x86-64 Linux. Both compilers see the entire program,
including all bodies they might inline. GNU as and objcopy give the linker a
choice of two definitions for each symbol. Both copies remain in the binary
so changing that choice does not move other functions.
"""
from dataclasses import dataclass
import hashlib
import json
import mmap
from pathlib import Path
import re
import shlex
import subprocess
import tempfile


def run(cmd, *, stdin=None, stdout=subprocess.PIPE, env=None):
    p = subprocess.run(cmd, input=stdin, stdout=stdout, stderr=subprocess.PIPE, env=env)
    if p.returncode:
        message = p.stderr.decode(errors="replace")
        raise ValueError(f"{shlex.join(map(str, cmd))} exited {p.returncode}\n{message[-4000:]}")
    return p.stdout


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def declarations(clang, source):
    """Read one top-level declaration at a time from Clang's JSON AST.

    sqlite3.c alone produces over 500 MiB of pretty-printed JSON. Check the
    delimiters explicitly so a formatting change cannot silently skip a node.
    """
    with tempfile.TemporaryFile(dir=source.parent) as f:
        run([clang, "-fsyntax-only", "-Wno-everything", "-Xclang", "-ast-dump=json", source],
            stdout=f)
        with mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as ast:
            header = b'\n  "inner": ['
            i = ast.find(header)
            if i < 0 or b'"TranslationUnitDecl"' not in ast[:i]:
                raise ValueError("Expected a Clang translation unit")
            i += len(header)
            while ast[i:i+6] == b"\n    {":
                end = ast.find(b"\n    }", i + 6)
                if end < 0:
                    raise ValueError("Truncated Clang AST")
                yield json.loads(ast[i:end + 6])
                i = end + 6
                if ast[i:i+1] != b",":
                    break
                i += 1
            if ast[i:].strip() != b"]\n}":
                raise ValueError("Unsupported Clang AST formatting")


def has_static_local(node):
    return ((node["kind"] == "VarDecl" and node.get("storageClass") == "static")
            or any(has_static_local(child) for child in node.get("inner", ()) if "kind" in child))


@dataclass
class Interface:
    functions: set
    data: set
    private: set
    noinline: set


EXPORTS = "__stogir_experiment_exports"


def expose(source, decls):
    """Preserve private calls and make the C ABI observable at every boundary."""
    functions, data, private, noinline = set(), set(), set(), set()
    edits = {}
    for decl in decls:
        kind = decl["kind"]
        if decl.get("isImplicit") or kind not in ("FunctionDecl", "VarDecl"):
            continue
        name = decl["name"]
        storage = decl.get("storageClass")
        children = decl.get("inner", ())
        if kind == "FunctionDecl":
            body = next((ch for ch in children if ch.get("kind") == "CompoundStmt"), None)
            if not body:
                continue
            state = has_static_local(body)
            if decl.get("inline"):
                if state:
                    raise ValueError(f"{name} is inline and owns static storage")
                continue
        elif storage == "extern" and not decl.get("init"):
            continue
        if (not re.fullmatch(r"[a-zA-Z_]\w*", name, re.ASCII) or name == EXPORTS
                or decl.get("mangledName", name) != name or decl.get("tls")
                or any(ch.get("kind") in ("WeakAttr", "AliasAttr", "SectionAttr", "AsmLabelAttr")
                       for ch in children)):
            raise ValueError(f"Unsupported storage, name or attribute for {name}")
        start = decl["range"]["begin"]["offset"]
        loc = decl["loc"]["offset"]
        if source[loc:loc + len(name)] != name.encode():
            raise ValueError(f"Unresolved source location for {name}")
        if kind == "VarDecl":
            data.add(name)
            if storage == "static":
                # All named file-scope objects belong to the host. Keep C
                # initializers, incomplete array bounds and types untouched.
                matches = list(re.finditer(rb"\bstatic\b", source[start:loc]))
                if len(matches) != 1:
                    raise ValueError(f"Ambiguous storage specifier for {name}")
                pos = start + matches[0].start()
                edits[pos, pos + 6] = b'__attribute__((visibility("hidden")))'
            continue
        functions.add(name)
        if storage == "static":
            private.add(name)
        # A function that owns a static local must not leave copies of
        # that storage in callers compiled by the other compiler.
        barrier = ""
        if state:
            if any(ch.get("kind") == "AlwaysInlineAttr" for ch in children):
                raise ValueError(f"{name} owns static storage and requires inlining")
            noinline.add(name)
            barrier = "noinline, "
        # Force cross-function references through symbol relocations. The
        # assembler cannot resolve a local displacement within .text early.
        edits[start, start] = f'__attribute__(({barrier}section(".text.{name}"))) '.encode()
    if not functions:
        raise ValueError("No interchangeable C functions")
    parts, pos = [], 0
    for (start, end), replacement in sorted(edits.items()):
        if start < pos:
            raise ValueError("Overlapping source declarations")
        parts.extend((source[pos:start], replacement))
        pos = end
    parts.append(source[pos:])
    # Taking these addresses in an externally visible table forces a real
    # callable definition, even for private helpers normally specialized or
    # inlined everywhere. Drop this unused table after code generation.
    if private:
        parts.append(f'\n__attribute__((section(".hybrid.keep"))) const void *const {EXPORTS}[] = {{\n'.encode())
        parts.extend(f" (const void *)&{name},\n".encode() for name in sorted(private))
        parts.append(b"};\n")
    return b"".join(parts), Interface(functions, data, private, noinline)


def symbols(path, *, exported=False, names=None):
    """Read (type, address, size) for each definition we intend to resolve."""
    args = ["nm", "-S", "--defined-only", "--format=posix"]
    if exported:
        args.append("-g")
    result = {}
    for line in run([*args, path]).decode().splitlines():
        fields = line.split()
        name = fields[0]
        if names is not None and name not in names:
            continue
        if len(fields) != 4 or name in result:
            raise ValueError(f"Missing size or ambiguous definition in {path}: {line}")
        result[name] = (fields[1].upper(), int(fields[2], 16), int(fields[3], 16))
    if names is not None and names - result.keys():
        raise ValueError(f"Missing definitions in {path}: {sorted(names - result.keys())[:10]}")
    return result


def build_object(cc, source, interface, obj, *, clang, flags):
    """Promote internal functions only after the compiler finishes inlining."""
    assembly = obj.with_suffix(".s")
    extra = ["-fno-addrsig", "-ffunction-sections"] if clang else []
    run([cc, *flags, *extra, "-S", source, "-o", assembly])
    with assembly.open("a") as f:
        for name in sorted(interface.private):
            f.write(f"\n.globl {name}\n.hidden {name}\n")
    run(["as", "--64", "-o", obj, assembly])
    if interface.private:
        run(["objcopy", "--remove-section=.hybrid.keep", obj])
    syms = symbols(obj, exported=True)
    expected = interface.functions | interface.data
    if syms.keys() != expected:
        raise ValueError(f"Unexpected interface for {obj}: "
                         f"extra {sorted(syms.keys() - expected)[:10]}, "
                         f"missing {sorted(expected - syms.keys())[:10]}")
    for name, (kind, _, _) in syms.items():
        if kind not in ({"T"} if name in interface.functions else {"B", "R", "D"}):
            raise ValueError(f"Unsupported definition {name} ({kind}) in {obj}")
    return syms


def data_alignments(assembly, data):
    """Collect the explicit byte and power-of-two alignments emitted for shared data."""
    result = {}
    with assembly.open() as f:
        align = 1
        for line in f:
            text = line.partition("#")[0].strip()
            if not text:
                continue
            directive = re.match(r"^\.(p2align|balign)\s+(\d+)", text)
            if directive:
                value = int(directive[2])
                align = (1 << value) if directive[1] == "p2align" else value
            elif text.endswith(":"):
                if text[:-1] in data:
                    result[text[:-1]] = align
                align = 1
            elif not text.startswith((".type", ".globl", ".hidden", ".local")):
                align = 1
    if result.keys() != data:
        raise ValueError(f"Missing data labels in {assembly}: {sorted(data - result.keys())[:10]}")
    return result


def pad(work, n):
    """Shift the next object's text after aligning to a cache line."""
    obj = work / f"pad-{n}.o"
    if not obj.exists():
        asm = (f'.text\n.balign 64\n.fill {n},1,0x90\n'
               '.section .note.GNU-stack,"",@progbits\n')
        run(["as", "--64", "-o", obj, "-"], stdin=asm.encode())
    return obj


def link(clang, driver, objects, exe):
    run([clang, driver, *objects, "-Wl,--no-gc-sections", "-ldl", "-lm", "-pthread", "-o", exe])


def weaken(obj, names, work):
    if not names:
        return obj
    path = work / "weak.txt"
    path.write_text("".join(f"{name}\n" for name in sorted(names)))
    weak = work / obj.name
    run(["objcopy", f"--weaken-symbols={path}", obj, weak])
    return weak


def unique_driver(driver, names, work):
    # speedtest1 and SQLite both define a private randomFunc. Keep the
    # driver's local binding, but give it a distinct name in the symbol map.
    flags = []
    listing = run(["nm", "--defined-only", "--format=posix", driver])
    for line in listing.decode().splitlines():
        name, kind, *_ = line.split()
        if name in names:
            if not kind.islower():
                raise ValueError(f"The driver also exports {name}")
            flags.append(f"--redefine-sym={name}=__driver_{name}")
    if not flags:
        return driver
    clean = work / "unique-driver.o"
    run(["objcopy", *flags, driver, clean])
    return clean


class Exchange:
    """Link two complete copies, then check every symbol against both controls."""

    def __init__(self, work, cc, clang, driver, source, *, flags=("-O2", "-fPIC")):
        self.work = work
        self.clang = clang
        prepared = work / "exposed.c"
        data, iface = expose(source.read_bytes(), declarations(clang, source))
        prepared.write_bytes(data)
        self.interface = iface
        self.names = iface.functions | iface.data
        self.driver = unique_driver(driver, self.names, work)
        self.objects = (work / "stogir.o", work / "clang.o")
        self.definitions = [
            build_object(tool, prepared, iface, obj, clang=i == 1, flags=flags)
            for i, (tool, obj) in enumerate(zip((cc, clang), self.objects))]
        a, b = self.definitions
        aligns = [data_alignments(obj.with_suffix(".s"), iface.data) for obj in self.objects]
        self.alignments = {name: max(table[name] for table in aligns) for name in iface.data}
        for name in iface.data:
            if a[name][2] != b[name][2]:
                raise ValueError(f"Data size mismatch for {name}: {a[name][2]} vs {b[name][2]}")
        self.controls = {}

    def pairs(self, host, selected, layouts, label):
        """Build the same layout variants for each selection. Build controls first."""
        if selected - self.interface.functions:
            raise ValueError(f"Unknown functions: {sorted(selected - self.interface.functions)}")
        strong = [self.names - selected, selected]
        if host == 1:
            strong.reverse()
        paths = {}
        with tempfile.TemporaryDirectory(dir=self.work) as tmp:
            a, b = (weaken(obj, self.names - keep, Path(tmp))
                    for obj, keep in zip(self.objects, strong))
            for n in layouts:
                path = self.work / f"{label}-{host}-{n}"
                objs = [pad(self.work, n), a, pad(self.work, (3*n + 16) % 64), b]
                link(self.clang, self.driver, objs, path)
                actual = symbols(path, names=self.names)
                if selected:
                    for i, names in enumerate(strong):
                        control = self.controls[i, n]
                        for name in names:
                            if actual[name] != control[name]:
                                raise ValueError(f"{path}: {name} resolved to {actual[name]}, "
                                                 f"expected {control[name]} from {self.objects[i]}")
                else:
                    other = self.controls.get((1-host, n))
                    for name, (kind, address, size) in actual.items():
                        expected, _, length = self.definitions[host][name]
                        if (kind, size) != (expected, length):
                            raise ValueError(f"Changed type or size for {name} in {path}")
                        if name in self.alignments and address % self.alignments[name]:
                            raise ValueError(f"{path}: {name} at {address:#x} needs "
                                             f"{self.alignments[name]}-byte alignment")
                        if other and other[name][1] == address:
                            raise ValueError(f"Indistinguishable copies of {name} in {path}")
                    self.controls[host, n] = actual
                paths[n] = path
        return paths
