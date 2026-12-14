"""Capture SQLite 3.47.2's decimal parser calls and time mixed-compiler replays."""
import json
from pathlib import Path
import shutil

from compare_sqlite import verified
from hybrid import digest, link, pad, run
from sqlite_trials import differences, display, experiment, measure, parser, summarize, workload


DRIVER = Path(__file__).with_name("atof_driver.c")
SIGNATURE = "int sqlite3AtoF(const char *z, double *pResult, int length, u8 enc){"
CUTS = {"digits": "  while( e>0 && s<",
        "normalize": "  rr[0] = (double)s;",
        "convert": "  if( e>0 ){"}


def index(source, marker):
    if source.count(marker) != 1:
        raise ValueError(f"Expected one {marker!r} in SQLite 3.47.2")
    return source.index(marker)


def capture_source(source):
    # Keep the real parser in the amalgamation, including early returns.
    start = index(source, "SQLITE_PRIVATE " + SIGNATURE)
    end = source.index("\n}", start) + 2
    original = source[start:end].replace("sqlite3AtoF(", "recordedAtoF(", 1)
    return source[:start] + original + """
extern void record_input(const char *, int, unsigned char);
extern void record_answer(int, const double *);
SQLITE_PRIVATE """ + SIGNATURE + """
  record_input(z, length, enc);
  int rc = recordedAtoF(z, pResult, length, enc);
  record_answer(rc, pResult);
  return rc;
}""" + source[end:]


def pieces(source):
    """Use one preprocessed source for all compilers. Fail on changed boundaries."""
    def part(marker):
        start = index(source, marker)
        return source[start:source.index("\n}", start) + 2] + "\n"

    header = "#include <string.h>\ntypedef unsigned long long u64;\ntypedef unsigned char u8;\n"
    front = header + part("static const unsigned char sqlite3CtypeMap[256] =").strip() + ";\n"
    front += part("static int sqlite3IsNaN(double x){")
    helper = part("static void dekkerMul2(")
    body = part("static " + SIGNATURE).removeprefix("static ")
    yield "whole", front + helper + body, None
    external = helper.removeprefix("static ")
    yield "multiply", front + external.split("{")[0] + ";\n" + body, header + external
    store = "  *pResult = rr[0]+rr[1];\n"
    end = index(body, store)
    for name, marker in CUTS.items():
        start = index(body, marker)
        if start >= end:
            raise ValueError(f"Invalid parser split at {name}")
        if name == "convert":
            decl = "double suffix(double hi, double lo, int e)"
            call = "suffix(rr[0], rr[1], e)"
            init = "  double rr[2] = {hi, lo};"
        else:
            decl = "double suffix(u64 s, int e)"
            call = "suffix(s, e)"
            init = "  u64 s2; double rr[2];"
        before = front + decl + ";\n" + body[:start] + f"  *pResult = {call};\n" + body[end+len(store):]
        after = header + helper + decl + "{\n" + init + "\n" + body[start:end] + "  return rr[0]+rr[1];\n}\n"
        yield name, before, after


def check_answers(name, expected, actual):
    if len(actual) != len(expected):
        raise ValueError(f"{name} returned {len(actual)} bytes, expected {len(expected)}")
    if actual != expected:
        pos = next(i for i, (a, b) in enumerate(zip(actual, expected)) if a != b)
        record = slice(pos // 12 * 12, pos // 12 * 12 + 12)
        raise ValueError(f"{name} call {pos // 12 + 1} returned {actual[record].hex()}, "
                         f"expected {expected[record].hex()}")


def capture(args, work, driver):
    inputs, answers = work / "inputs.bin", work / "answers.bin"
    src, exe = work / "capture.c", work / "capture"
    src.write_text(capture_source(args.sqlite.read_text()))
    obj = work / "capture.o"
    run([args.clang, *args.sqlite_flags, "-c", src, "-o", obj])
    link(args.clang, driver, [obj, "-O2", "-DCAPTURE", f"-DINPUTS={json.dumps(str(inputs))}",
                              f"-DANSWERS={json.dumps(str(answers))}", DRIVER], exe)
    _, verification, _ = verified([exe, *workload(args)], None)
    if not answers.exists() or not answers.stat().st_size:
        raise ValueError(f"No sqlite3AtoF calls in {args.testset!r}. Try --testset fp")
    if answers.stat().st_size % 12:
        raise ValueError("Partial parser record")
    calls = answers.stat().st_size // 12
    print(f"Captured {calls} calls, speedtest1 verification {verification}", flush=True)
    return inputs, answers.read_bytes(), {
        "workload": workload(args), "speedtest_verification": verification, "calls": calls,
        "inputs_sha256": digest(inputs), "answers_sha256": digest(answers), "driver_sha256": digest(DRIVER)}


def replays(args, work):
    compilers = {"s": args.cc, "c": args.clang}

    def compile_part(name, text, choices):
        src = work / f"{name}.c"
        src.write_text(text)
        objects = {}
        for key, cc in choices.items():
            obj = work / f"{name}-{key}.o"
            run([cc, *args.sqlite_flags, "-c", src, "-o", obj])
            objects[key] = obj
        return objects

    expanded = run([args.clang, *args.sqlite_flags, "-E", "-P", args.sqlite]).decode()
    for name, first, second in pieces(expanded):
        if second is None:
            choices = dict(compilers, candidate=args.candidate) if args.candidate else compilers
            for a, obj in compile_part(name, first, choices).items():
                yield f"{name}-{a}", [obj]
            if args.whole_only:
                break
            continue
        left = compile_part(f"{name}-prefix", first, compilers)
        right = compile_part(f"{name}-suffix", second, compilers)
        for a, prefix in left.items():
            for b, suffix in right.items():
                yield f"{name}-{a}{b}", [prefix, suffix]


def compare(args, work, driver):
    if not 1 <= args.passes <= 0x7fffffff:
        raise ValueError("Pass count must be a positive int")
    inputs, answers, info = capture(args, work, driver)
    runner = work / "replay.o"
    run([args.clang, "-O2", "-c", DRIVER, "-o", runner])
    paths, names = {}, []
    for name, objects in replays(args, work):
        names.append(name)
        for offset in args.offsets:
            key = f"{name}-{offset}"
            exe = work / key
            link(args.clang, runner, [pad(work, offset), *objects], exe)
            check_answers(key, answers, run([exe, inputs, "dump"]))
            paths[key] = exe
    print(f"Matched all return codes and double bits for {len(paths)} builds", flush=True)
    data = measure(args, paths, "whole-c-0", test=[str(inputs), str(args.passes)])
    samples = data["samples"]
    print("Median per pass at each offset (CPU ms" + (", M cycles, M instructions)" if args.perf else ")"))
    summary = {}
    for name in names:
        rows = [summarize(samples[f"{name}-{n}"]) for n in args.offsets]
        summary[name] = [{k: v / args.passes for k, v in row.items()} for row in rows]
        print(f"{name:16}", " | ".join(display(r) for r in summary[name]))
    deltas = {}
    if args.candidate:
        for offset in args.offsets:
            diff = differences(samples[f"whole-s-{offset}"], samples[f"whole-candidate-{offset}"])
            deltas[offset] = {k: v / args.passes for k, v in diff.items()}
        print("Saved per pass  ", " | ".join(display(r) for r in deltas.values()))
    compilers = [args.cc, args.clang] + ([args.candidate] if args.candidate else [])
    return {**info, **data, "passes": args.passes, "per_pass": summary, "candidate_savings": deltas,
            "compiler_sha256": {cc: digest(Path(shutil.which(cc))) for cc in compilers}}


if __name__ == "__main__":
    p = parser(__doc__)
    p.set_defaults(testset="fp")
    p.add_argument("--passes", type=int, default=2, help="corpus passes per timed process")
    p.add_argument("--whole-only", action="store_true", help="skip the mixed-compiler splits")
    p.add_argument("--candidate", help="second Stogir build for the intact parser")
    experiment(p, compare)
