import argparse
from collections import Counter
from pathlib import Path
import re
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[2]
LABEL = re.compile(r"^[\w@.$?]+:\s*")
EQU = re.compile(r"^[\w@.$?]+\s+equ\s+", re.IGNORECASE)
TOKEN = re.compile(r"^%?[A-Za-z][A-Za-z0-9]*\b")
MODES = ((), ("-O",), ("-march=znver3",))


def operations(assembly):
    for line in assembly.splitlines():
        body = LABEL.sub("", line.strip()).strip()
        if EQU.match(body):
            yield "equ"
            continue
        token = TOKEN.match(body)
        if token:
            yield token[0].lower()


def sources(host):
    for folder in ("tests/programs", "benchmarks/razum"):
        for source in sorted((ROOT / folder).glob("*.rz")):
            text = source.read_text(encoding="utf-8-sig")
            platform = re.search(r"^// platform: (\w+)", text, re.MULTILINE)
            if not platform or platform[1] == host:
                yield source
    yield ROOT / "examples/hello.rz"
    yield ROOT / "website/learn.rz"


def main():
    parser = argparse.ArgumentParser(description="count the leading operations in emitted NASM and bundled runtime units")
    parser.add_argument("rzc", type=Path)
    parser.add_argument("--host", choices=("linux", "windows"), required=True)
    args = parser.parse_args()
    inputs = list(sources(args.host))
    counts = [Counter() for _ in MODES]
    with tempfile.TemporaryDirectory(prefix="razum-asm-inventory-") as directory:
        output = Path(directory) / "inventory.asm"
        for source in inputs:
            for count, flags in zip(counts, MODES):
                subprocess.run([args.rzc.resolve(), source, *flags, "-S", "-o", output], check=True)
                count.update(operations(output.read_text(encoding="utf-8")))

    runtime_files = sorted((ROOT / "libraries").rglob("*.asm"))
    runtime = Counter()
    for source in runtime_files:
        runtime.update(operations(source.read_text(encoding="utf-8-sig")))
    print(f"{len(inputs)} source programs per mode and {len(runtime_files)} bundled assembly files")
    print("Operation\tPlain\t-O\tZen 3\tRuntime")
    for name in sorted(set(runtime).union(*counts)):
        columns = [count[name] for count in counts] + [runtime[name]]
        print(name + "\t" + "\t".join(map(str, columns)))


if __name__ == "__main__":
    main()
