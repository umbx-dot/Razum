import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "encoder"))
from legacy import assemble_legacy


WINDOWS = os.name == "nt"
COMPILER = Path(sys.argv[1]).resolve()
WITHOUT_NASM = {**os.environ, "PATH": "", "RZ_NASM": "missing-nasm"}
TRAP = 0xC000001D if WINDOWS else -signal.SIGILL

if WINDOWS:
    import ctypes

    ctypes.windll.kernel32.SetErrorMode(0x0001 | 0x0002)
else:
    import resource

    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))


MANAGED_CASES = (
    ("""
int main() {
    owned int[] values = new int[4];
    for (int i = 0; i < values.length; i++) {
        values = new int[0];
        return values[i];
    }
    return 0;
}
""", TRAP),
    ("""
int main() {
    owned int[] values = new int[3];
    borrow int[] view = slice(values, 0, 1);
    return view[1];
}
""", TRAP),
    ("""
int main() {
    owned int[] values = new int[3];
    borrow int[] view = slice(values, 3, 18446744073709551615);
    return view.length;
}
""", TRAP),
    ("""
int main() {
    owned int[] values = new int[3];
    borrow int[] view = slice(values, -1, 0);
    return view.length;
}
""", TRAP),
    ("""
int main() {
    owned int[] values = new int[2147483648];
    return values.length;
}
""", TRAP),
    ("""
struct Buffer { owned int[] values }
int read_last(borrow Buffer *buffer, int index) {
    return buffer.values[index]
}
int main() {
    Buffer buffer = {new int[2]}
    return read_last(&buffer, 2)
}
""", TRAP),
    ("""
struct Buffer { owned int[] values }
borrow int[] part(borrow Buffer *buffer) from buffer {
    return slice(buffer.values, 1, 1)
}
int main() {
    Buffer buffer = {new int[2]}
    borrow int[] view = part(&buffer)
    return view[1]
}
""", TRAP),
)

CASES = (
    ("""
int read(int index) {
    int values[3] = {11, 17, 23};
    return values[index];
}
int main() { return read(-1); }
""", TRAP),
    ("""
int first(int values[]) { return values[3]; }
int main() {
    int values[3];
    return first(values);
}
""", TRAP),
    ("""
int write_value(ulong index) {
    int values[3];
    values[index] = 17;
    return values[0];
}
int main() { return write_value(18446744073709551615); }
""", TRAP),
    ("""
int find(int index) {
    int values[3];
    int *place = &values[index];
    return *place;
}
int main() { return find(3); }
""", TRAP),
    ("""
int read(int values[]) { return values.first + values.last; }
int main() {
    int values[3] = {9, 14, 19};
    return read(values);
}
""", 28),
    ("""
int main() {
    int values[3];
    for (int i = 0; i < values.length; i++) {
        i = 3;
        return values[i];
    }
    return 0;
}
""", TRAP),
    ("""
void advance(int *index) { *index = 3; }
int main() {
    int values[3];
    for (int i = 0; i < values.length; i++) {
        advance(&i);
        return values[i];
    }
    return 0;
}
""", TRAP),
    ("""
int counter;
int next() {
    counter++;
    return 1;
}
int main() {
    int matrix[2][2] = {{5, 7}, {11, 13}};
    return matrix[next()][next()] + counter;
}
""", 15),
)

BOUNDED_LOOP = """
int sum(int values[]) {
    int result = 0;
    for (int i = 0; i < values.length; i++) {
        result += values[i];
        result += 1;
    }
    return result;
}
int main() {
    int values[5] = {1, 2, 3, 4, 5};
    return sum(values);
}
"""

VECTOR_LOOP = """
int sum(int values[], int first, int end) {
    int result = 0;
    for (int i = first; i < end; i++) {
        result += values[i];
    }
    return result;
}
int main() {
    int values[9] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
    return sum(values, FIRST, END);
}
"""

FOREIGN_CALL = """
import ctypes
import sys

library = ctypes.CDLL(sys.argv[1])
read = library.read_last
read.argtypes = [ctypes.POINTER(ctypes.c_int32), ctypes.c_int64]
read.restype = ctypes.c_int32
values = (ctypes.c_int32 * 2)(7, 11)
raise SystemExit(read(values, int(sys.argv[2])))
"""


def compile_program(source, flags, output, env=None, *, legacy=False):
    compile_with = assemble_legacy if legacy else subprocess.run
    compile_with([COMPILER, output.with_suffix(".rz"), "--stdin", *flags, "-o", output],
                   input=source.encode(), env=env, check=True, timeout=30)


def check_run(executable, expected):
    result = subprocess.run([executable], capture_output=True, timeout=15)
    assert (result.returncode, result.stdout, result.stderr) == (expected, b"", b""), result


with tempfile.TemporaryDirectory(prefix="razum-bounds-") as directory:
    work = Path(directory)
    executable = work / ("bounds.exe" if WINDOWS else "bounds")
    assembly = work / "bounds.asm"
    help_text = subprocess.check_output([COMPILER, "--help"])
    for source, expected in (*CASES, (BOUNDED_LOOP, 20)):
        for flags in ([], ["-O"]):
            compile_program(source, flags, executable, legacy=True)
            check_run(executable, expected)
            if b"Built-in encoder enabled" in help_text:
                compile_program(source, flags, executable, WITHOUT_NASM)
                check_run(executable, expected)
    managed_loop = BOUNDED_LOOP.replace("int values[])", "borrow int[] values)")
    for source, expected in (*MANAGED_CASES, (managed_loop, 20)):
        for flags in ([], ["-O"], ["-march=znver3"]):
            compile_program(source, flags, executable, WITHOUT_NASM)
            check_run(executable, expected)
    compile_program(managed_loop, ["-S"], assembly)
    assert "jae .@bounds_failure" in assembly.read_text()
    compile_program(managed_loop, ["-O", "-S"], assembly)
    assert ".@bounds_failure" not in assembly.read_text()
    compile_program(BOUNDED_LOOP, ["-S"], assembly)
    assert "jae .@bounds_failure" in assembly.read_text()
    compile_program(BOUNDED_LOOP, ["-O", "-S"], assembly)
    assert ".@bounds_failure" not in assembly.read_text()
    for first, end, expected in ((0, 9, 45), (0, 10, TRAP), (-1, 8, TRAP), (10, 10, 0)):
        source = VECTOR_LOOP.replace("FIRST", str(first)).replace("END", str(end))
        compile_program(source, ["-O"], executable, legacy=True)
        check_run(executable, expected)
    for flags in (["-O"], ["-march=znver3"]):
        compile_program(VECTOR_LOOP.replace("FIRST", "0").replace("END", "9"), [*flags, "-S"], assembly)
        listing = assembly.read_text()
        assert "cmp rax, qword [rsp + .values@length]" in listing
        assert "movdqu " in listing and "jae .@bounds_failure" in listing
    library = work / ("bounds_ffi.dll" if WINDOWS else "bounds_ffi.so")
    compile_program("export int read_last(int values[]) { return values.last; }", ["--shared"], library)
    for length, expected in ((2, 11), (0, TRAP), (-1, TRAP), (2147483648, TRAP)):
        result = subprocess.run([sys.executable, "-c", FOREIGN_CALL, library, str(length)],
                                capture_output=True, timeout=15)
        assert (result.returncode, result.stdout, result.stderr) == (expected, b"", b""), result

print("array bounds: scalar reads, writes, address formation, guarded vector loops and foreign length validation")
