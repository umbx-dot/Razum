import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RZC = Path(os.environ.get("RZC_BIN", str(ROOT / "build" / "rzc")))

DEFER_TRY_SRC = """import (
    "stdio"
    "os"
)
var log_seq [16]int
var log_len int = 0
func push_log(v int) { log_seq[log_len] = v; log_len++ }
func fallible(fail bool) (int, error) {
    if fail { return 0, "boom" }
    return 42, nil
}
func run_case(fail bool) (int, error) {
    defer push_log(1)
    defer push_log(2)
    var x int = fallible(fail)?
    defer push_log(3)
    return x, nil
}
func nested_case(fail bool, path string) error {
    defer push_log(10)
    if true {
        defer os.Remove(path)
        defer push_log(20)
        var v int = fallible(fail)?
        defer push_log(30)
        if v != 42 { return "bad" }
    }
    push_log(40)
    return nil
}
func main() int {
    log_len = 0
    v1, e1 := run_case(true)
    if e1 == nil || v1 != 0 { return 1 }
    if log_len != 2 || log_seq[0] != 2 || log_seq[1] != 1 { return 2 }
    log_len = 0
    v2, e2 := run_case(false)
    if e2 != nil || v2 != 42 { return 3 }
    if log_len != 3 || log_seq[0] != 3 || log_seq[1] != 2 || log_seq[2] != 1 { return 4 }
    var tmp string = "/tmp/rz_defer_try_cleanup.tmp"
    os.WriteFile(tmp, "hi")
    log_len = 0
    if nested_case(true, tmp) == nil { return 5 }
    if log_len != 2 || log_seq[0] != 20 || log_seq[1] != 10 { return 6 }
    if os.Exists(tmp) { return 7 }
    os.WriteFile(tmp, "ok")
    log_len = 0
    if nested_case(false, tmp) != nil { return 8 }
    if log_len != 4 || log_seq[0] != 30 || log_seq[1] != 20 || log_seq[2] != 40 || log_seq[3] != 10 { return 9 }
    if os.Exists(tmp) { return 10 }
    print("DEFER_TRY_OK")
    return 0
}
"""

SELECT_SRC = """import (
    "stdio"
    "threads"
)
type BoxChan[T] struct {
    has bool
    val T
}
func (c *BoxChan[T]) TryRecv() (T, bool) {
    if !c.has { var z T; return z, false }
    c.has = false
    return c.val, true
}
func (c *BoxChan[T]) TrySend(v T) bool {
    if c.has { return false }
    c.val = v
    c.has = true
    return true
}
func main() int {
    var ch1 *Channel = channel_new(4)
    var ch2 *Channel = channel_new(4)
    var got_default bool = false
    select {
    case _ := <-ch1:
        return 1
    case _ := ch2.TryRecv():
        return 2
    default:
        got_default = true
    }
    if !got_default { return 3 }
    var sent_ok bool = false
    select {
    case ch1 <- 123:
        sent_ok = true
    default:
        return 4
    }
    if !sent_ok { return 5 }
    var rval int = 0
    var rok bool = false
    select {
    case v, ok := <-ch1:
        rval = v
        rok = ok
    default:
        return 6
    }
    if !rok || rval != 123 { return 7 }
    var ch3 *Channel = channel_new(4)
    var ch4 *Channel = channel_new(4)
    go func(c *Channel) { c.send(999) }(ch4)
    var woke int = 0
    select {
    case v := ch3.Recv():
        woke = v
    case v := <-ch4:
        woke = v
    }
    if woke != 999 { return 8 }
    var count1 int = 0
    var count2 int = 0
    for i := 0; i < 20; i++ {
        ch1.send(1)
        ch2.send(2)
        select {
        case v := <-ch1:
            count1 += v
        case _ := ch2.TryRecv():
            count2 += 1
        }
        select { case <-ch1: default: }
        select { case <-ch2: default: }
    }
    if count1 == 0 || count2 == 0 { return 9 }
    var gch BoxChan[int] = BoxChan[int]{false, 0}
    select {
    case gch.Send(77):
    default:
        return 10
    }
    var gv int = 0
    select {
    case v := gch.Recv():
        gv = v
    default:
        return 11
    }
    if gv != 77 { return 12 }
    var flag bool = true
    var cond_hit bool = false
    select {
    case !flag:
        return 13
    case flag:
        cond_hit = true
    default:
        return 14
    }
    if !cond_hit { return 15 }
    channel_free(ch1)
    channel_free(ch2)
    channel_free(ch3)
    channel_free(ch4)
    print("SELECT_OK")
    return 0
}
"""

def run_case(name, src, expect, opt):
    with tempfile.TemporaryDirectory() as td:
        src_path = Path(td) / f"{name}.rz"
        bin_path = Path(td) / f"{name}.bin"
        src_path.write_text(src)
        cmd = [str(RZC), str(src_path), "-o", str(bin_path)]
        if opt:
            cmd.append("-O")
        res = subprocess.run(cmd, capture_output=True, text=True)
        if res.returncode != 0:
            raise AssertionError(f"{name} ({'-O' if opt else '-O0'}) compile failed:\n{res.stdout}\n{res.stderr}")
        run = subprocess.run([str(bin_path)], capture_output=True, text=True, timeout=15)
        if run.returncode != 0 or expect not in run.stdout:
            raise AssertionError(f"{name} ({'-O' if opt else '-O0'}) run failed rc={run.returncode}:\n{run.stdout}\n{run.stderr}")

def main():
    for opt in (False, True):
        run_case("defer_try", DEFER_TRY_SRC, "DEFER_TRY_OK", opt)
        run_case("select", SELECT_SRC, "SELECT_OK", opt)
    print("ALL_PASSED")

if __name__ == "__main__":
    sys.exit(main())
