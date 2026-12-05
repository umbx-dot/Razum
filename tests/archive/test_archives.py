import binascii
import ctypes
import gzip
import os
from pathlib import Path
import struct
import subprocess
import sys
import tarfile
import tempfile
import zipfile


ROOT = Path(__file__).resolve().parents[2]
COMPILER = Path(sys.argv[1]).resolve()
EXE = ".exe" if os.name == "nt" else ""


def run(*args, **kwargs):
    result = subprocess.run(args, capture_output=True, timeout=45, **kwargs)
    assert result.returncode == 0, (args, result.returncode, result.stdout, result.stderr)
    return result.stdout.decode("utf-8").splitlines()


def rar_file(folder, name):
    source = ROOT / "tests/archive/fixtures" / f"test_read_format_{name}.rar.uu"
    target = folder / f"{name}.rar"
    data = source.read_bytes().splitlines()[1:-2]
    target.write_bytes(b"".join(binascii.a2b_uu(line) for line in data))
    return target.name


with tempfile.TemporaryDirectory(prefix="razum archive tests ") as directory:
    folder = Path(directory)
    unused = folder / "unused.rz"
    minimal = folder / f"minimal{EXE}"
    body = "int main() { return 0; }\n"
    unused.write_text(body, encoding="utf-8")
    run(COMPILER, unused, "-O", "-o", minimal)
    original = minimal.read_bytes()
    unused.write_text("import archive;\n" + body, encoding="utf-8")
    run(COMPILER, unused, "-O", "-o", minimal)
    assert minimal.read_bytes() == original
    probe = folder / f"probe{EXE}"
    help_output = subprocess.run([COMPILER, "--help"], capture_output=True, check=True, timeout=10)
    build_env = {**os.environ, "RZ_NASM": "missing-nasm"} if b"Built-in encoder enabled" in help_output.stdout else None
    run(COMPILER, ROOT / "tests/archive/probe.rz", "-O", "-o", probe, env=build_env)
    native = str(Path(os.environ["SystemRoot"]) / "System32/archiveint.dll") if EXE else "libarchive.so.13"
    try:
        ctypes.CDLL(native)
    except OSError:
        print("skip archive round trips: system libarchive backend is unavailable")
        sys.exit(0)
    env = {**os.environ, "PATH": ""}

    def call(*args):
        return run(probe, *args, cwd=folder, env=env)

    blob = (bytes(range(256)) + b"\r\n\x00data\xff") * 400
    source = "données source.bin"
    member = "folder/café data.bin"
    (folder / source).write_bytes(blob)
    (folder / "empty").touch()
    assert call("unset") == ["-1"]
    assert not (folder / "unset.zip").exists()

    for code, extension in enumerate(("zip", "tar", "tar.gz", "7z"), 1):
        archive = f"test.{extension}"
        assert call("pack", archive, str(code), source, member, "two") == ["0"], extension
        listed = call("list", archive, "16")
        assert listed[0] == "2", (extension, listed)
        entries = {listed[i]: (int(listed[i + 1]), int(listed[i + 2])) for i in range(1, len(listed), 3)}
        assert entries == {member: (len(blob), 1), "empty.txt": (0, 1)}, (extension, entries)
        assert call("list", archive, "1") == ["-4"], extension
        output = folder / f"extracted-{code}"
        assert call("extract", archive, member, output.name, str(len(blob) - 1)) == ["-4"], extension
        assert not output.exists(), extension
        assert call("extract", archive, member, output.name, str(len(blob))) == ["0"], extension
        assert output.read_bytes() == blob, extension
        assert call("extract", archive, "empty.txt", f"empty-{code}", "0") == ["0"], extension
        assert (folder / f"empty-{code}").read_bytes() == b"", extension
        assert call("extract", archive, member, output.name, str(len(blob))) == ["-6"], extension
        assert output.read_bytes() == blob, extension
        assert call("extract", archive, "absent", "missing", str(len(blob))) == ["-5"], extension
        assert not (folder / "missing").exists(), extension
        original = (folder / archive).read_bytes()
        assert call("pack", archive, str(code), source, member, "one") == ["-6"], extension
        assert (folder / archive).read_bytes() == original, extension
        if extension == "zip":
            with zipfile.ZipFile(folder / archive) as reader:
                assert reader.read(member) == blob
        if extension.startswith("tar"):
            with tarfile.open(folder / archive) as reader:
                assert reader.extractfile(member).read() == blob
        print(f"ok   {extension} create, list, bounded extraction and no overwrite")

    assert call("pack", "unsafe.zip", "1", source, "../outside", "one") == ["-1"]
    assert not (folder / "unsafe.zip").exists()
    assert call("pack", "bad.zip", "1", "missing", "safe.txt", "one") == ["-2"]
    assert not (folder / "bad.zip").exists()
    with zipfile.ZipFile(folder / "external.zip", "w", compression=zipfile.ZIP_DEFLATED) as writer:
        writer.writestr("from-python.bin", blob)
    assert call("extract", "external.zip", "from-python.bin", "external.out", str(len(blob))) == ["0"]
    assert (folder / "external.out").read_bytes() == blob

    assert call("gzip", source, "sample.gz") == ["0"]
    assert gzip.decompress((folder / "sample.gz").read_bytes()) == blob
    (folder / "external.gz").write_bytes(gzip.compress(blob))
    assert call("gunzip", "external.gz", "limit", str(len(blob) - 1)) == ["-4"]
    assert not (folder / "limit").exists()
    assert call("gunzip", "external.gz", "gunzip.out", str(len(blob))) == ["0"]
    assert (folder / "gunzip.out").read_bytes() == blob
    (folder / "truncated.gz").write_bytes((folder / "external.gz").read_bytes()[:-7])
    assert call("gunzip", "truncated.gz", "corrupt.out", str(len(blob))) == ["-3"]
    assert not (folder / "corrupt.out").exists()
    assert call("gzip", "empty", "empty.gz") == ["0"]
    assert gzip.decompress((folder / "empty.gz").read_bytes()) == b""
    assert call("gunzip", "empty.gz", "zero.out", "0") == ["0"]
    assert (folder / "zero.out").read_bytes() == b""
    print("ok   gzip interoperates with Python and checks output limits and truncation")

    samples = [
        ("rar", "test.txt", b"test text document\r\n"),
        ("rar5_stored", "helloworld.txt", b"hello libarchive test suite!\n"),
        ("rar5_compressed", "test.bin", b"".join(struct.pack("<I", max(0, k * k - 3 * k + 1)) for k in range(1, 301))),
    ]
    for name, entry, expected in samples:
        archive = rar_file(folder, name)
        assert entry in call("list", archive, "16"), name
        assert call("extract", archive, entry, f"{name}.out", str(len(expected))) == ["0"], name
        assert (folder / f"{name}.out").read_bytes() == expected, name
    assert call("extract", "rar.rar", "testlink", "link.out", "100") == ["-8"]
    assert not (folder / "link.out").exists()
    print("ok   RAR4, RAR5 stored and RAR5 compressed data, with links kept as metadata")
