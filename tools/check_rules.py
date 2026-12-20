"""End-to-end tests for policies loaded by one installed compiler."""
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TESTS = ROOT / "tests" / "policy"
CC = Path(os.environ.get("STOGIR_CC", ROOT / "out" / "bin" / "stogir-cc")).resolve()
ENV = dict(os.environ, DECLARATIVE_CHECK="1")
ENV.setdefault("DEVELOPER_DIR", "/Library/Developer/CommandLineTools")


def command(args, *, error=None, env=ENV):
    result = subprocess.run(args, text=True, capture_output=True, env=env, timeout=60)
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
    assert command([exe]).stdout == "784336\n"
    assert old_code != exe.read_bytes()
    # A later invocation cannot inherit a preceding invocation's policy.
    assert "rule change" not in command([CC, "-O2", source, "-o", exe]).stderr
    policy.write_text('import "app.rules"\n')
    command(options, error="cyclic policy import")
    policy.write_text('rule bad match call when missing => inline-budget(1)\n')
    command(options, error="unknown or unavailable fact")
    command([CC, "-O0", f"-frules={policy}", source, "-o", exe], error="rules require")
    command([CC, "-O2", "-frules=", source, "-o", exe], error="requires a path")


def check():
    if not __debug__:
        raise RuntimeError("tests require Python assertions")
    with tempfile.TemporaryDirectory(prefix="stogir-rules-") as tmp:
        inline(Path(tmp))


if __name__ == "__main__":
    check()
    print("PASS application rules")
