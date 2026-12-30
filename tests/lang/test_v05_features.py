import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RZC = Path(os.environ.get("RZC_BIN", str(ROOT / "build" / "rzc")))

GENERIC_SRC = """import (
    "stdio"
)

type Box[T] struct {
    value T
}

type Pair[A, B] struct {
    first A
    second B
}

func (b Box[T]) Get() T { return b.value }
func (b *Box[T]) Set(v T) { b.value = v }
func Identity[T](x T) T { return x }
func PickSecond[A, B](a A, b B) B { return b }
func Unwrap[T](b Box[T]) T { return b.value }

func main() int {
    var bi Box[int] = Box[int]{42}
    bs := Box[string]{"razum"}
    p := Pair[string, int]{"ok", 7}
    bi.Set(99)
    var boxes []Box[int] = make([]Box[int], 3)
    boxes[0].value = 10
    boxes[1].value = 20
    boxes[2].value = 30
    if Identity[int](42) != 42 { return 1 }
    if Identity(77) != 77 { return 2 }
    if Identity("hi") != "hi" { return 3 }
    if PickSecond[string, int]("x", 13) != 13 { return 4 }
    if PickSecond("x", 29) != 29 { return 5 }
    if bi.Get() != 99 { return 6 }
    if bs.Get() != "razum" { return 7 }
    if p.first != "ok" || p.second != 7 { return 8 }
    if Unwrap(bi) != 99 { return 9 }
    if Unwrap(bs) != "razum" { return 10 }
    if boxes[0].value + boxes[1].value + boxes[2].value != 60 { return 11 }
    print("GENERICS_OK")
    return 0
}
"""

CLOSURE_SRC = """import (
    "stdio"
    "threads"
)

func apply(f func(int) int, x int) int { return f(x) }

func main() int {
    dbl := func(x int) int { return x * 2 }
    if dbl(21) != 42 { return 1 }
    if apply(dbl, 15) != 30 { return 2 }
    if apply(func(x int) int { return x + 5 }, 10) != 15 { return 3 }
    offset := 10
    add := func(x int) int { return x + offset }
    offset = 999
    if add(5) != 15 { return 4 }
    iife := func(x int) int { return x + offset }(1)
    if iife != 1000 { return 5 }
    count := 0
    inc := func() int {
        count = count + 1
        return count
    }
    if inc() != 1 || inc() != 2 || count != 2 { return 6 }
    var ch *Channel = channel_new(4)
    val := 42
    go func() {
        channel_send(ch, val)
    }()
    got, ok := ch.receive()
    if !ok { return 7 }
    channel_free(ch)
    if got != 42 { return 8 }
    print("CLOSURES_OK")
    return 0
}
"""

TRY_SRC = """import (
    "stdio"
)

func parse_pos(n int) (int, error) {
    if n < 0 { return 0, error("negative") }
    return n * 2, nil
}

func check_even(n int) error {
    if n % 2 != 0 { return error("odd") }
    return nil
}

func chain_ok(a int) (int, error) {
    x := parse_pos(a)?
    check_even(x)?
    y := parse_pos(x)?
    return y, nil
}

func chain_nested(a int) (int, error) {
    return parse_pos(parse_pos(a)?)?, nil
}

func only_err(a int) error {
    check_even(a)?
    return nil
}

func main() int {
    v1, e1 := chain_ok(5)
    if e1 != nil || v1 != 20 { return 1 }
    _, e2 := chain_ok(-3)
    if e2 == nil { return 2 }
    v3, e3 := chain_nested(4)
    if e3 != nil || v3 != 16 { return 3 }
    _, e4 := chain_nested(-1)
    if e4 == nil { return 4 }
    if only_err(4) != nil || only_err(3) == nil { return 5 }
    flag := true
    t1 := flag ? 10 : 20
    t2 := !flag ? -1 : -2
    if t1 != 10 || t2 != -2 { return 6 }
    print("TRY_OK")
    return 0
}
"""

TRY_ERR_SRC = """func fail() (int, error) { return 0, error("boom") }
func caller() int {
    x := fail()?
    return x
}
func main() int { return caller() }
"""

def compile_and_run(src: str, name: str, opt_flags: list[str], tmp: Path) -> str:
    rz = tmp / f"{name}.rz"
    exe = tmp / name
    rz.write_text(src)
    res = subprocess.run([str(RZC), str(rz), *opt_flags, "-o", str(exe)], capture_output=True, text=True)
    if res.returncode != 0:
        raise AssertionError(f"{name} {opt_flags} compile failed:\n{res.stdout}\n{res.stderr}")
    run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=15)
    if run.returncode != 0:
        raise AssertionError(f"{name} {opt_flags} exited {run.returncode}:\n{run.stdout}\n{run.stderr}")
    return run.stdout.strip()

def main() -> int:
    with tempfile.TemporaryDirectory(prefix="rz_v05_") as td:
        tmp = Path(td)
        for label, flags in [("O0", []), ("O", ["-O"])]:
            assert compile_and_run(GENERIC_SRC, f"generics_{label}", flags, tmp) == "GENERICS_OK"
            assert compile_and_run(CLOSURE_SRC, f"closures_{label}", flags, tmp) == "CLOSURES_OK"
            assert compile_and_run(TRY_SRC, f"try_{label}", flags, tmp) == "TRY_OK"
            print(f"PASS {label}")
        bad_rz = tmp / "bad_try.rz"
        bad_rz.write_text(TRY_ERR_SRC)
        res = subprocess.run([str(RZC), str(bad_rz), "-o", str(tmp / "bad_try")], capture_output=True, text=True)
        assert res.returncode != 0
        print("PASS try_compile_error")
    return 0

if __name__ == "__main__":
    sys.exit(main())
