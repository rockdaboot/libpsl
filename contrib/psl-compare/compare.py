"""Check registrable domains against the official cases and a local C build."""
import argparse
import ctypes as c
import hashlib
from pathlib import Path
import re
import subprocess

HERE = Path(__file__).resolve().parent
LIST = HERE.parents[1] / "list"
DATA = LIST / "public_suffix_list.dat"
CASES = LIST / "tests" / "test_psl.txt"
CASE = re.compile(r"checkPublicSuffix\((?:'([^']*)'|null), (?:'([^']*)'|null)\);")


def fixtures():
    for number, line in enumerate(CASES.read_text(encoding="utf8").splitlines(), 1):
        line = line.strip()
        if not line or line.startswith("//"):
            continue
        match = CASE.fullmatch(line)
        if not match:
            raise ValueError(f"Unrecognized test on line {number}")
        yield match.groups()


def load_library(path):
    lib = c.CDLL(str(path.resolve(strict=True)))
    lib.psl_builtin.argtypes = []
    lib.psl_builtin.restype = c.c_void_p
    lib.psl_builtin_sha1sum.argtypes = []
    lib.psl_builtin_sha1sum.restype = c.c_char_p
    lib.psl_registrable_domain.argtypes = [c.c_void_p, c.c_char_p]
    lib.psl_registrable_domain.restype = c.c_char_p
    checksum = hashlib.sha1(DATA.read_bytes()).hexdigest()
    if lib.psl_builtin_sha1sum() != checksum.encode():
        raise SystemExit("Built-in list differs from the checked-out list. Rebuild libpsl.")
    print(f"Shared list SHA-1 (libpsl and publicsuffix) {checksum}")
    return lib


def rule_samples():
    """Probe the rule boundary and one label below it without network access."""
    names = set()
    for line in DATA.read_text(encoding="utf8").splitlines():
        rule = line.partition("//")[0].strip()
        if not rule:
            continue
        base = rule.removeprefix("!").replace("*.", "wildcard.")
        names.update((base, "probe." + base))
    return sorted(names)


def rust_results(names, raw):
    command = ["cargo", "run", "--locked", "--quiet", "--", str(DATA)]
    if raw:
        command.append("--raw")
    records = ("" if name is None else "+" + name for name in names)
    run = subprocess.run(
        command, cwd=HERE, input="".join(line + "\n" for line in records),
        stdout=subprocess.PIPE, check=True, encoding="utf8",
    )
    rows = run.stdout.splitlines()
    if len(rows) != len(names):
        raise ValueError(f"Expected {len(names)} Rust results, received {len(rows)}")
    for row in rows:
        fields = row.split("\t")
        if len(fields) != (2 if raw else 1):
            raise ValueError("Unexpected Rust output")
        yield [field or None for field in fields]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path, help="path to the compiled libpsl shared library")
    parser.add_argument("--rules", action="store_true", help="also compare generated names to C")
    parser.add_argument("--raw", action="store_true", help="measure unadapted Rust crates")
    args = parser.parse_args()
    lib = load_library(args.library)
    ctx = lib.psl_builtin()
    if not ctx:
        raise SystemExit("This experiment requires built-in PSL data")

    def lookup(name):
        result = lib.psl_registrable_domain(ctx, name.encode() if name is not None else None)
        return result.decode() if result is not None else None

    cases = list(fixtures())
    if not cases:
        raise SystemExit("No test cases")
    probes = rule_samples() if args.rules else []
    names = [name.lower() if name is not None else None for name, _ in cases]
    inputs = [n for n in names if not (args.raw and n is None)]
    results = rust_results(inputs + probes, args.raw)
    labels = ["publicsuffix", "psl (embedded list)"] if args.raw else ["Rust adapter"]
    checked = [0] * (len(labels) + 1)
    failures = [0] * len(checked)
    for name, (_, expected) in zip(names, cases):
        actual = [lookup(name)]
        if name is not None or not args.raw:
            actual.extend(next(results))
        for i, (label, value) in enumerate(zip(["libpsl"] + labels, actual)):
            checked[i] += 1
            if value != expected:
                failures[i] += 1
                print(f"{label} {name!r} expected {expected!r}, got {value!r}")
    differences = [0] * len(labels)
    for name in probes:
        domain = lookup(name)
        for i, value in enumerate(next(results)):
            if value != domain:
                differences[i] += 1
                print(f"{labels[i]} {name!r} C returned {domain!r}, Rust returned {value!r}")
    for label, total, failed in zip(["libpsl"] + labels, checked, failures):
        print(f"{label} {total - failed}/{total} passed")
    if probes:
        for label, count in zip(labels, differences):
            print(f"{label} {count} differences from C across {len(probes)} generated names")
    return int(any(failures) or any(differences))


if __name__ == "__main__":
    raise SystemExit(main())
