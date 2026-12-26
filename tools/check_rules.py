"""End-to-end tests for policies loaded by one installed compiler."""
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "tests" / "policy"
CC = Path(os.environ.get("STOGIR_CC", ROOT / "out" / "bin" / "stogir-cc")).resolve()
ENV = dict(os.environ, DECLARATIVE_CHECK="1")
ENV.pop("STOGIR_PROFILE_FILE", None)
ENV.setdefault("DEVELOPER_DIR", "/Library/Developer/CommandLineTools")


def command(args, *, error=None, env=ENV, cwd=None):
    result = subprocess.run(args, text=True, capture_output=True, env=env, cwd=cwd, timeout=60)
    if error is None:
        if result.returncode:
            raise AssertionError(f"{args}\n{result.stdout}\n{result.stderr}")
    elif result.returncode <= 0 or error not in result.stderr:
        raise AssertionError(f"{args} should fail with {error!r}\n{result.stderr}")
    return result


def inline(folder):
    source = TESTS / "inline.c"
    policy = folder / "app.rules"
    parent = folder / "parent rules"
    parent.write_text('import O2\nrule change match call when caller.name == "apply" => inline-budget(0)\n')
    policy.write_text('import "parent rules"\n')
    exe = folder / "app"
    deps = folder / "app.d"
    options = [CC, "-O2", f"-frules={policy}", "-fexplain-rules", "-MD", "-MF", deps, source, "-o", exe]
    result = command(options)
    assert "worker: inline budget 25 -> 0, skipped" in result.stderr, result.stderr
    assert "parent\\ rules" in deps.read_text() and policy.name in deps.read_text()
    assert command([exe]).stdout == "784336\n"
    old_code = exe.read_bytes()
    policy.write_text('import "parent rules"\noverride change match call when caller.name == "apply" => inline-budget(512)\n')
    result = command(options)
    assert "worker: inline budget 25 -> 512, inlined" in result.stderr, result.stderr
    assert "opaque: inline budget 25 -> 512, skipped, noinline" in result.stderr
    assert "calls=unknown, size=" in result.stderr and "cost=unused" in result.stderr
    assert command([exe]).stdout == "784336\n"
    assert old_code != exe.read_bytes()
    result = command([*options, "-fno-inline"])
    # Nothing is asked of a rule there, as no body is kept to put in place of a call.
    assert "inlined" not in result.stderr
    assert command([exe]).stdout == "784336\n"
    # A later invocation cannot inherit a preceding invocation's policy.
    assert "rule change" not in command([CC, "-O2", source, "-o", exe]).stderr
    policy.write_text('import "app.rules"\n')
    command(options, error="cyclic policy import")
    policy.write_text('rule bad match call when missing => inline-budget(1)\n')
    command(options, error="unknown or unavailable fact")
    command([CC, "-O0", f"-frules={policy}", source, "-o", exe], error="rules require")
    command([CC, "-O2", "-frules=", source, "-o", exe], error="requires a path")


def train(folder):
    source = TESTS / "callback.c"
    first = folder / "first.prof"
    second = folder / "second.prof"
    exe = folder / "trained"
    ref = folder / "ref"
    command(["cc", "-O2", "-pthread", source, "-o", ref])
    expected = command([ref]).stdout
    unseen = command([ref, "unseen"]).stdout
    assert expected != unseen
    command([CC, "-O2", "-pthread", f"-fprofile-generate={first}", source, "-o", exe])
    assert command([exe]).stdout == expected
    assert command([exe], env=dict(ENV, STOGIR_PROFILE_FILE=str(second))).stdout == expected
    assert first.read_bytes() == second.read_bytes()
    lines = first.read_text().splitlines()
    assert lines[0] == "stogir-profile 1" and lines[-1] == f"end {len(lines) - 2}"
    rows = [list(map(int, line.split())) for line in lines[1:-1]]
    assert sorted(r[-1] for r in rows if r[3] == 2) == [30000, 90000], rows
    flags = [CC, "-O2", "-pthread", f"-fprofile-use={first}", "-fexplain-rules", source, "-o", exe]
    result = command(flags, env=dict(ENV, DECLARATIVE_SHOW="choose"))
    assert "taken=768 misses=-1" in result.stdout, result.stdout
    assert "edge counts 90000 30000" in result.stderr, result.stderr
    assert "rule very-hot-inline" in result.stderr
    assert "guarded plus (90000) and times (30000) of 120000, indirect fallback" in result.stderr
    for target, count in (("plus", 90000), ("times", 30000)):
        assert any("rule hot-inline in apply" in line and f" {target}: inline budget" in line
                   and f"calls={count}, size=" in line and "cost=" in line
                   for line in result.stderr.splitlines()), result.stderr
    assert "__stogir_record_v1" not in command(["nm", exe]).stdout
    assert command([exe]).stdout == expected
    assert command([exe, "unseen"]).stdout == unseen
    # Reload the entire policy from disk instead of using the embedded copy.
    custom = folder / "custom.rules"
    custom.write_text(command([CC, "-fprint-rules"]).stdout)
    dep = folder / "profile.d"
    result = command([*flags, "-MD", "-MF", dep, "-fno-standard-pgo", f"-frules={custom}"])
    assert first.name in dep.read_text() and custom.name in dep.read_text()
    assert "guarded plus (90000) and times (30000)" in result.stderr
    assert command([exe]).stdout == expected and command([exe, "unseen"]).stdout == unseen
    result = command([*flags, f"-fprofile-use={second}"])
    assert "edge counts 180000 60000" in result.stderr
    assert "guarded plus (180000) and times (60000) of 240000" in result.stderr
    assert command([exe]).stdout == expected
    command([*flags, "-fprofile-generate"], error="train an executable")
    command([CC, "-O2", f"-fprofile-use={first}", TESTS / "inline.c", "-o", exe], error="stale or missing")
    second.write_text("stogir-profile 1\n2 3 4 3 1 5\n")
    command([*flags, f"-fprofile-use={second}"], error="missing footer")
    second.write_text("stogir-profile 2\n")
    command([*flags, f"-fprofile-use={second}"], error="expected 'stogir-profile 1'")
    custom.write_text("disable very-hot-inline\ndisable measured-branches\n")
    result = command([*flags, f"-frules={custom}"])
    assert "rule very-hot-inline" not in result.stderr and "edge counts" not in result.stderr
    assert "rule hot-inline" in result.stderr
    assert command([exe]).stdout == expected

    custom.write_text('rule a match indirect-call when profile.first == "plus" => promote(1)\n')
    result = command([*flags, "-fno-standard-pgo", f"-frules={custom}"])
    assert "standard-pgo" not in result.stderr and "guarded plus (90000) of 120000" in result.stderr
    assert command([exe]).stdout == expected
    assert command([exe, "unseen"]).stdout == unseen

    # Increase the denominator with a target from another unit.
    entry = next(r for r in rows if r[3] == 2)
    missing = " ".join(map(str, [*entry[:4], 0, 150000]))
    second.write_text(f"stogir-profile 1\n{missing}\nend 1\n")
    result = command([*flags, f"-fprofile-use={second}"])
    assert "indirect fallback" not in result.stderr
    assert command([exe]).stdout == expected


def guards(folder):
    source = TESTS / "guards.c"
    rule = folder / "guards.rules"
    exe = folder / "guards"
    command(["cc", "-O2", source, "-o", exe])
    expected = command([exe]).stdout
    options = [CC, "-O2", f"-frules={rule}", "-fexplain-rules", source, "-o", exe]
    base = ('rule normal match call when callee.name == "adjust" => specialize(1, 0)\n'
            'rule fast match indirect-call when caller.name == "fold" => promote("advance")\n'
            'rule inline match call when callee.name == "adjust" or callee.name == "advance"'
            ' => inline-budget(200)\n')
    rule.write_text(base)
    result = command(options)
    assert "guarded argument 1 == 0, original fallback" in result.stderr, result.stderr
    assert "guarded advance, indirect fallback" in result.stderr, result.stderr
    assert command([exe]).stdout == expected  # Includes side-effect and multi-result checks.
    rule.write_text(base + 'rule fit match module => growth-limit(1)\n')
    result = command(options)
    assert "caller growth limit" in result.stderr and "fallback" not in result.stderr
    assert command([exe]).stdout == expected
    rule.write_text(base.replace("advance", "adjust").replace("specialize(1", "specialize(5"))
    result = command(options)
    assert "incompatible target" in result.stderr and "argument out of range" in result.stderr
    assert command([exe]).stdout == expected
    rule.write_text('rule absent match indirect-call => promote(1)\n')
    result = command(options)
    assert "insufficient measured local targets" in result.stderr
    assert command([exe]).stdout == expected


def tail_calls(folder):
    source = TESTS / "tail.c"
    path = folder / "tail.prof"
    exe = folder / "tail"
    command([CC, "-O2", f"-fprofile-generate={path}", source, "-o", exe])
    command([exe])
    rows = [list(map(int, line.split())) for line in path.read_text().splitlines()[1:-1]]
    assert [r[-1] for r in rows if r[3] == 2] == [117], rows
    assert any(r[3] == 1 and r[-1] == 233 for r in rows), rows
    rule = folder / "tail.rules"
    rule.write_text('rule fast match indirect-call => promote("inc")\n')
    result = command([CC, "-O2", f"-fprofile-use={path}", f"-frules={rule}", "-fexplain-rules", source, "-o", exe])
    assert "guarded inc (117) of 117" in result.stderr, result.stderr
    command([exe])


def memory(folder):
    rules = folder / "memory.rules"
    rules.write_text("rule shortcuts match builtin => expand()\n")
    driver = folder / "driver.o"
    source = TESTS / "memory.c"
    obj = folder / "memory.o"
    exe = folder / "memory"
    profile = folder / "memory.prof"
    command(["cc", "-O2", "-fno-builtin", "-c", TESTS / "memory_check.c", "-o", driver])
    flags = [CC, "-O2", "-fexplain-rules", "-c", source, "-o", obj]

    def verify(trace):
        for caller in ["run_copy", "run_move", "run_set", "run_cmp", "run_span", "discard_copy"]:
            assert any(f"in {caller} " in line and "expanded with original fallback" in line
                       for line in trace.splitlines()), trace
        command(["cc", driver, obj, "-o", exe])
        assert command([exe]).stdout == "ok\n"

    verify(command([*flags, f"-frules={rules}"]).stderr)
    command([CC, "-O2", f"-fprofile-generate={profile}", source, driver, "-o", exe])
    command([exe, "train"])
    verify(command([*flags, f"-fprofile-use={profile}"]).stderr)
    for opt in ["-fno-builtin", "-ffreestanding"]:
        result = command([*flags, opt, f"-frules={rules}"])
        assert "expanded" not in result.stderr, result.stderr
    result = command([*flags, "-fno-builtin-memcpy", f"-frules={rules}"])
    assert "memcpy: expanded" not in result.stderr and "memmove: expanded" in result.stderr
    result = command([CC, "-O2", "-fexplain-rules", f"-frules={rules}",
                      "-c", TESTS / "contracts.c", "-o", obj])
    assert "expanded" not in result.stderr, result.stderr
    assert "no certified library contract" in result.stderr
    assert "__memcpy_chk" in command(["nm", obj]).stdout


def multi_unit(folder):
    # Register the identities of linked objects even when they have no
    # sites, only unexecuted sites, or only data.
    source = folder / "entry.c"
    idle = folder / "idle.c"
    data = folder / "data.c"
    source.write_text("int main(void) { return 0; }\n")
    idle.write_text("int idle(int x) { if (x) return 37; return 0; }\n")
    data.write_text("int numbers[64];\n")
    exe = folder / "idle"
    profile = folder / "multi.prof"
    flags = [CC, "-O2", source, idle, data, "-o", exe]
    command([*flags, f"-fprofile-generate={profile}"])
    command([exe])
    lines = profile.read_text().splitlines()
    assert lines[-1] == "end 3" and len({row.split()[0] for row in lines[1:-1]}) == 3, lines
    assert all(row.endswith(" 0 0 0 0 1") for row in lines[1:-1])
    command([*flags, f"-fprofile-use={profile}"])
    command([exe])
    assert "__stogir_unit_v1" not in command(["nm", exe]).stdout
    idle.write_text("int idle(int x) { if (x) return 39; return 0; }\n")
    command([*flags, f"-fprofile-use={profile}"], error="stale or missing")

    # A callback outside the calling unit contributes to the denominator
    # without becoming a guessed local target. Both objects use one file.
    source.write_text("extern int dispatch(int), inc(int);\n"
                      "int main(void) { int n = 0; for (int i = 0; i < 12000; ++i) n += dispatch(i);"
                      "return n != 72006000; }\nint inc(int i) { return i + 1; }\n")
    idle.write_text("extern int inc(int);\nstatic int (*volatile op)(int) = inc;\n"
                    "int dispatch(int n) { return op(n); }\n")
    flags = [CC, "-O2", source, idle, "-o", exe]
    command([*flags, f"-fprofile-generate={profile}"])
    command([exe])
    records = [list(map(int, row.split())) for row in profile.read_text().splitlines()[1:-1]]
    assert [row[4:] for row in records if row[3] == 2] == [[0, 12000]], records
    result = command([*flags, f"-fprofile-use={profile}", "-fexplain-rules"])
    assert "indirect fallback" not in result.stderr
    command([exe])


def identity(folder):
    source = folder / "static.c"
    header = folder / "value.h"
    exe = folder / "static-init"
    profile = folder / "static.prof"
    header.write_text("#define INIT 12\n")
    source.write_text('#include "value.h"\nstatic volatile int n = INIT;\nint main(void) { return n != 12; }\n')
    args = [CC, "-O2", source, "-o", exe]
    command([*args, f"-fprofile-generate={profile}"])
    command([exe])
    args.append(f"-fprofile-use={profile}")
    header.write_text("#define INIT    12  /* unchanged */\n")
    command(args)
    command([exe])
    command([*args, "-O3"], error="stale or missing")
    command([*args, "-fno-optimize-sibling-calls"], error="stale or missing")
    header.write_text("#define INIT 27\n")
    command(args, error="stale or missing")
    header.write_text("#define INIT 12\n")
    corrupt = folder / "corrupt.prof"
    unit = profile.read_text().splitlines()[1].split()[0]
    corrupt.write_text(f"stogir-profile 1\n{unit} 0 4294967295 2 0 1\nend 1\n")
    command([*args, f"-fprofile-use={corrupt}"], error="profile site does not match")
    corrupt.write_text(f"stogir-profile 1\n{unit} 0 0 1 0 92233720368547759\nend 1\n")
    command([*args, f"-fprofile-use={corrupt}"], error="count overflow")


def installed_rules(folder):
    src = TESTS / "callback.c"
    path = folder / "printed.rules"
    default = command([CC, "-fprint-rules"]).stdout
    assert default == command([CC, "-fprint-rules=standard-pgo"]).stdout
    assert "match indirect-call" in default and "promote(2)" in default
    for name in ("O2", "O3", "Os"):
        assert "inline-limits" in command([CC, f"-fprint-rules={name}"]).stdout
    command([CC, "-fprint-rules=missing"], error="unknown bundled policy")
    path.write_text(default)
    # A policy file can be checked without compiling or executing the C input.
    command([CC, "-fsyntax-only", f"-frules={path}", src])


def policy_equivalence(folder, compiler=(CC,), reference=("cc",), runner=()):
    # A profile supplies observations. Only policy actions should affect
    # this object's code, whether loaded from disk or from the compiler.
    if not __debug__:
        raise RuntimeError("policy tests require Python assertions")
    source = TESTS / "callback.c"
    path = folder / "standard.rules"
    path.write_text(command([*compiler, "-fprint-rules"]).stdout)
    rules = f"-frules={path}"
    obj = folder / "callback.o"
    exe = folder / "record"
    command([*reference, "-O2", "-pthread", source, "-o", exe])
    expected = command([*runner, exe]).stdout
    unseen = command([*runner, exe, "unseen"]).stdout
    assert expected != unseen
    for opt in ("-O2", "-O3", "-Os", "-Oz"):
        profile = folder / f"callback{opt}.prof"
        use = f"-fprofile-use={profile}"

        def emit(*flags):
            command([*compiler, opt, "-pthread", *flags, "-c", source, "-o", obj])
            return obj.read_bytes()

        command([*compiler, opt, "-pthread", f"-fprofile-generate={profile}", source, "-o", exe])
        assert command([*runner, exe]).stdout == expected, opt
        rows = [line.split() for line in profile.read_text().splitlines()[1:-1]]
        assert sorted(int(row[-1]) for row in rows if row[3] == "2") == [30000, 90000], opt
        ordinary = emit()
        assert ordinary == emit(rules), opt
        assert ordinary == emit(use, "-fno-standard-pgo"), opt
        trained = emit(use)
        assert trained != ordinary, opt
        assert trained == emit(use, "-fno-standard-pgo", rules), opt
        command([*compiler, "-pthread", obj, "-o", exe])
        assert command([*runner, exe]).stdout == expected, opt
        assert command([*runner, exe, "unseen"]).stdout == unseen, opt


def separate_link(folder):
    # An exec gets a fresh profile. A fork alone must not publish a copy
    # of its parent's partial counters or re-enter the inherited registry.
    src = folder / "fork.c"
    src.write_text('#include <unistd.h>\n#include <sys/wait.h>\n#include <stdlib.h>\n'
                   'int main(void) { int p = fork(); if (p < 0) return 1;'
                   ' if (!p) exit(0); int status; if (waitpid(p, &status, 0) != p || status) return 2;'
                   ' return access(getenv("PROFILE_TEST"), F_OK) == 0; }\n')
    obj = folder / "fork.o"
    exe = folder / "fork"
    first = folder / "object.prof"
    last = folder / "link 'output'.prof"
    command([CC, "-O2", "-c", src, "-o", obj, f"-fprofile-generate={first}"])
    command([CC, obj, "-o", exe, f"-fprofile-generate={last}"])
    command([exe], env=dict(ENV, PROFILE_TEST=str(last)))
    assert last.is_file() and not first.exists()
    command([CC, "-O2", "-c", src, "-o", obj, f"-fprofile-use={last}"])
    assert "__stogir_" not in command(["nm", obj]).stdout

    # Relative output names are relative to the launch directory, even for
    # applications that finish their work elsewhere.
    src.write_text('#include <unistd.h>\nint main(void) { return chdir("child"); }\n')
    (folder / "child").mkdir()
    command([CC, "-O2", "-fprofile-generate", src, "-o", exe])
    command([exe], cwd=folder, env=dict(ENV, STOGIR_PROFILE_FILE="from-start.prof"))
    assert (folder / "from-start.prof").is_file()
    assert not (folder / "child/from-start.prof").exists()


def check():
    if not __debug__:
        raise RuntimeError("tests require Python assertions")
    with tempfile.TemporaryDirectory(prefix="stogir-rules-") as tmp:
        inline(Path(tmp))
        train(Path(tmp))
        tail_calls(Path(tmp))
        guards(Path(tmp))
        memory(Path(tmp))
        multi_unit(Path(tmp))
        identity(Path(tmp))
        installed_rules(Path(tmp))
        policy_equivalence(Path(tmp))
        separate_link(Path(tmp))


if __name__ == "__main__":
    check()
    print("PASS application rules")
