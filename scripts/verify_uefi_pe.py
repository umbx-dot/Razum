import struct
import sys


def verify_uefi_pe(path: str, expected_machine: int | None = None) -> tuple[bool, str]:
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < 0x100:
        return False, "file too small"
    if data[:2] != b"MZ":
        return False, "missing MZ header"
    pe_off = struct.unpack_from("<I", data, 0x3C)[0]
    if pe_off + 24 > len(data) or data[pe_off:pe_off + 4] != b"PE\x00\x00":
        return False, "invalid PE signature"
    machine, nsecs, _, _, _, opt_size, _ = struct.unpack_from("<HHIIIHH", data, pe_off + 4)
    if machine not in (0x8664, 0xAA64):
        return False, f"unexpected machine 0x{machine:04x}"
    if expected_machine is not None and machine != expected_machine:
        return False, f"expected machine 0x{expected_machine:04x}, got 0x{machine:04x}"
    opt_off = pe_off + 24
    if opt_off + opt_size > len(data) or opt_size < 240:
        return False, "truncated optional header"
    magic = struct.unpack_from("<H", data, opt_off)[0]
    if magic != 0x020B:
        return False, f"expected PE32+ magic 0x020b, got 0x{magic:04x}"
    entry_rva = struct.unpack_from("<I", data, opt_off + 16)[0]
    image_base = struct.unpack_from("<Q", data, opt_off + 24)[0]
    subsystem, dll_chars = struct.unpack_from("<HH", data, opt_off + 68)
    if subsystem != 10:
        return False, f"expected EFI_APPLICATION subsystem 10, got {subsystem}"
    num_dirs = struct.unpack_from("<I", data, opt_off + 108)[0]
    if num_dirs < 16:
        return False, f"expected 16 data directories, got {num_dirs}"
    dirs_off = opt_off + 112
    imp_rva, imp_size = struct.unpack_from("<II", data, dirs_off + 8)
    if imp_rva != 0 or imp_size != 0:
        return False, f"import directory must be zero, got ({imp_rva}, {imp_size})"
    reloc_rva, reloc_size = struct.unpack_from("<II", data, dirs_off + 40)
    iat_rva, iat_size = struct.unpack_from("<II", data, dirs_off + 96)
    if iat_rva != 0 or iat_size != 0:
        return False, f"IAT directory must be zero, got ({iat_rva}, {iat_size})"
    sec_off = opt_off + opt_size
    if sec_off + nsecs * 40 > len(data):
        return False, "truncated section table"
    sections = {}
    for i in range(nsecs):
        s = sec_off + i * 40
        name = data[s:s + 8].rstrip(b"\x00").decode("ascii", errors="replace")
        vsize, vaddr, rsize, rptr = struct.unpack_from("<IIII", data, s + 8)
        chars = struct.unpack_from("<I", data, s + 36)[0]
        if rptr + rsize > len(data):
            return False, f"section {name} raw data out of bounds"
        sections[name] = (vsize, vaddr, rsize, rptr, chars)
    if ".idata" in sections:
        return False, ".idata section must not be present"
    if ".text" not in sections:
        return False, "missing .text section"
    tvsize, tvaddr, _, _, _ = sections[".text"]
    if not (tvaddr <= entry_rva < tvaddr + tvsize):
        return False, f"entry 0x{entry_rva:x} outside .text [0x{tvaddr:x}, 0x{tvaddr + tvsize:x})"
    if ".reloc" not in sections:
        return False, "missing .reloc section"
    rvsize, rvaddr, _, rrptr, _ = sections[".reloc"]
    if reloc_rva != rvaddr or reloc_size != rvsize or rvsize < 8:
        return False, "invalid .reloc directory"
    pos = rrptr
    end = rrptr + rvsize
    dir64_count = 0
    while pos < end:
        if pos + 8 > end:
            return False, "truncated .reloc block"
        page, bsize = struct.unpack_from("<II", data, pos)
        if bsize < 8 or (bsize % 2) != 0 or pos + bsize > end:
            return False, f"invalid .reloc block size {bsize} at page 0x{page:x}"
        for epos in range(pos + 8, pos + bsize, 2):
            entry = struct.unpack_from("<H", data, epos)[0]
            rtype = entry >> 12
            if rtype == 10:
                dir64_count += 1
            elif rtype != 0:
                return False, f"unexpected reloc type {rtype}"
        pos += bsize
    return True, (
        f"OK machine=0x{machine:04x} base=0x{image_base:x} entry=0x{entry_rva:x} "
        f"subsys={subsystem} dllchars=0x{dll_chars:04x} sections={list(sections.keys())} "
        f"dir64_relocs={dir64_count}"
    )


def main() -> int:
    if len(sys.argv) < 2:
        print("usage: verify_uefi_pe.py <file.efi> [--x64|--arm64]", file=sys.stderr)
        return 2
    expected = None
    if len(sys.argv) >= 3:
        if sys.argv[2] == "--x64":
            expected = 0x8664
        elif sys.argv[2] == "--arm64":
            expected = 0xAA64
        else:
            print(f"unknown arch flag: {sys.argv[2]}", file=sys.stderr)
            return 2
    ok, msg = verify_uefi_pe(sys.argv[1], expected)
    print(msg)
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
