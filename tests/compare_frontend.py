from pathlib import Path
import argparse
import difflib
import statistics
import subprocess
import tempfile
import time

from frontend_parser_fixtures import parser_fixtures


ROOT = Path(__file__).resolve().parents[1]


def invoke(command, paths, flags=()):
    result = subprocess.run([*command, *flags, *paths], cwd=ROOT, capture_output=True, timeout=60)
    return (result.returncode, result.stdout.replace(b"\r\n", b"\n"),
            result.stderr.replace(b"\r\n", b"\n"))


def compare(reference, candidate, paths, output):
    expected = invoke(reference, paths)
    actual = invoke(candidate, paths)
    if actual == expected:
        return
    if len(paths) > 1:
        for path in paths:
            compare(reference, candidate, [path], output)
        raise AssertionError(f"batch mismatch for {paths[0]} through {paths[-1]}")
    for title, old, new in zip(("exit code", output, "diagnostics"), expected, actual):
        if old == new:
            continue
        if isinstance(old, int):
            print(f"{title} for {paths[0]}: {old} -> {new}")
        else:
            before = old.decode("utf-8", "backslashreplace").splitlines()
            after = new.decode("utf-8", "backslashreplace").splitlines()
            print("\n".join(difflib.unified_diff(before, after, f"C {title}", f"Razum {title}")))
    raise AssertionError(f"frontend mismatch for {paths[0]}")


def corpus():
    folders = ("libraries", "rz", "toolchain/encoder", "toolchain/frontend",
               "tests/programs", "tests/errors", "tests/modules", "benchmarks")
    paths = [path for folder in folders for path in sorted((ROOT / folder).rglob("*.rz"))]
    return paths + [ROOT / "examples/hello.rz", ROOT / "examples/tour.rz"]


def fixtures(directory):
    limit = str((2**54 - 1) * 2**970).encode()
    samples = {
        "empty": b"",
        "bom": b"\xef\xbb\xbf\tname\r\n\tvalue\n// missing final LF",
        "raw-byte": b"\x00",
        "unicode": b'print("Gr\xc3\xbc\xc3\x9fe")\n\xce\xbb',
        "unknown-operator": b"@",
        "vocabulary": (
            b"import if else while for return break continue true false struct switch case default do extern export "
            b"null new sizeof fn const enum void bool char byte sbyte short ushort int uint long ulong float double "
            b"string local localconst checked borrow in program _if imported\n"
            b"<<= >>= ++ -- += -= *= /= %= &= |= ^= -> == != <= >= && || << >> + - * / % < > = ! & | ^ ~ ? : ( ) "
            b"{ } [ ] , ; ."
        ),
        "operators": b"0. 1..3 .4 12e+30 2.5e-2 0XFFf 0x0 000000 18446744073709551615 0xffffffffffffffff",
        "leading-zeroes": b"0.00017976931348623157e312 0e999999999999999999999 1e-999999999999999999999999",
        "double-below-limit": limit[:-1] + b"1.0",
        "double-at-limit": limit + b".0",
        "double-above-limit": b"1.79769313486231581e308",
        "double-normalized-limit": limit[:1] + b"." + limit[1:] + b"e308",
        "double-overflow-exponent": b"1e999999999999999999999",
        "double-missing-exponent": b"1.04e-",
        "decimal-overflow": b"18446744073709551616",
        "hexadecimal-overflow": b"0x10000000000000000",
        "hexadecimal-no-digits": b"0x",
        "number-letter": b"2.13k",
        "hexadecimal-letter": b"0xFA_P",
        "literal-escapes": b'''"\\n\\t\\r\\0\\\\\\"\\'" '\\0' '\\\\' '\\"' "a\x00b"''',
        "unclosed-string": b'"one\nnext',
        "unknown-string-escape": b' "one\\q"',
        "unfinished-escape": b'"one\\',
        "invalid-char": b"'too long'",
        "empty-char": b"''",
        "unknown-char-escape": b"'\\q'",
        "empty-format": b'f""',
        "format-nesting": b'f"{{start}} {f"inner {{x}} {scores[0]}"} { {1, 2} } tail"',
        "format-comments": b'f"{ /* comment */\r\n name // before end\n }"',
        "format-truncated": b'f"result { 1',
        "format-unclosed": b'f"result \n',
        "format-unmatched-brace": b'f"text }"',
        "format-unknown-escape": b'f"text \\q"',
        "unclosed-comment": b"\r\n\t/* never closed",
        "asm-block": b"asm\r\n { db '}', `\\`{}`, \"{\" ; }\n{ nested }\n} next",
        "asm-no-block": b"asm\r\n nope",
        "asm-unclosed-quote": b"asm { db 'bad\n }",
        "asm-unclosed-block": b"asm { instruction",
        "large-interpolation": b'f"' + b'left ' + b'{ 1 + f"inner { 2 }" }' * 200 + b' right"',
    }
    paths = []
    for name, source in samples.items():
        path = directory / f"{name}.rz"
        path.write_bytes(source)
        paths.append(path)
    return paths


def benchmark(reference, candidate, directory, source_files):
    source = directory / "combined.rz"
    source.write_bytes(b"\n".join(path.read_bytes() for path in source_files if "libraries" in path.parts))
    commands = (reference, candidate)
    samples = ([], [])
    count = None
    iterations = 24
    for sample in range(10):
        for index in (range(2) if sample % 2 == 0 else reversed(range(2))):
            start = time.perf_counter_ns()
            code, out, error = invoke(commands[index], [source], ["--repeat", str(iterations)])
            elapsed = (time.perf_counter_ns() - start) / iterations / 1e6
            assert code == 0 and not error, (code, out, error)
            if count is None:
                count = int(out)
            assert int(out) == count, (out, count)
            if sample:
                samples[index].append(elapsed)
    print(f"{source.stat().st_size:,} source bytes, {count:,} tokens and interpolation parts")
    print(f"C lexer {statistics.median(samples[0]):.3f} ms, Razum lexer {statistics.median(samples[1]):.3f} ms")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("reference", type=Path)
    parser.add_argument("candidate", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--benchmark", action="store_true")
    mode.add_argument("--parser", action="store_true")
    parser.add_argument("--wrap-reference", default="")
    parser.add_argument("--wrap-candidate", default="")
    args = parser.parse_args()
    reference = [args.wrap_reference, args.reference] if args.wrap_reference else [args.reference]
    candidate = [args.wrap_candidate, args.candidate] if args.wrap_candidate else [args.candidate]
    sources = corpus()
    stage = "Parser" if args.parser else "Lexer"
    output = "syntax tree" if args.parser else "tokens"
    with tempfile.TemporaryDirectory(prefix="razum-frontend-") as directory:
        generated = (parser_fixtures if args.parser else fixtures)(Path(directory))
        paths = sources + generated
        for start in range(0, len(paths), 40):
            compare(reference, candidate, paths[start:start + 40], output)
        print(f"{stage} parity verified over {len(sources):,} source files and {len(generated)} boundary fixtures")
        if args.benchmark:
            benchmark(reference, candidate, Path(directory), sources)


if __name__ == "__main__":
    main()
