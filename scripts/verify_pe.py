import struct
import sys

def fail(msg):
    sys.stderr.write("verify_pe FAIL: " + msg + "\n")
    sys.exit(1)

def main():
    if len(sys.argv) != 3:
        fail("usage: verify_pe.py <arm64|386> <path>")
    arch, path = sys.argv[1], sys.argv[2]
    with open(path, "rb") as f:
        data = f.read()
    if len(data) < 0x100 or data[:2] != b"MZ":
        fail("missing MZ header")
    pe_off = struct.unpack_from("<I", data, 0x3C)[0]
    if pe_off + 24 > len(data) or data[pe_off:pe_off + 4] != b"PE\x00\x00":
        fail("missing PE signature")
    machine, nsect, _, _, _, opt_sz, chars = struct.unpack_from("<HHIIIHH", data, pe_off + 4)
    opt_off = pe_off + 24
    magic = struct.unpack_from("<H", data, opt_off)[0]
    if arch == "arm64":
        if machine != 0xAA64 or magic != 0x20B:
            fail(f"expected ARM64 PE32+ (0xAA64/0x20B), got {hex(machine)}/{hex(magic)}")
        dd_off = opt_off + 112
    elif arch == "386":
        if machine != 0x014C or magic != 0x10B:
            fail(f"expected i386 PE32 (0x014C/0x10B), got {hex(machine)}/{hex(magic)}")
        dd_off = opt_off + 96
    else:
        fail(f"unknown arch {arch}")
    entry_rva = struct.unpack_from("<I", data, opt_off + 16)[0]
    if entry_rva == 0:
        fail("AddressOfEntryPoint is 0")
    exp_rva, exp_sz = struct.unpack_from("<II", data, dd_off + 0)
    imp_rva, imp_sz = struct.unpack_from("<II", data, dd_off + 8)
    rel_rva, rel_sz = struct.unpack_from("<II", data, dd_off + 40)
    if imp_rva == 0 or imp_sz == 0:
        fail("missing import directory")
    sects = []
    sec_off = opt_off + opt_sz
    for i in range(nsect):
        name = data[sec_off + i * 40:sec_off + i * 40 + 8].rstrip(b"\x00").decode("ascii", "replace")
        vsz, rva, raw_sz, raw_off = struct.unpack_from("<IIII", data, sec_off + i * 40 + 8)
        sects.append((name, rva, vsz, raw_off, raw_sz))
    def rva_to_off(rva):
        for _, srva, vsz, roff, rsz in sects:
            if srva <= rva < srva + max(vsz, rsz):
                return roff + (rva - srva)
        return None
    imp_off = rva_to_off(imp_rva)
    if imp_off is None:
        fail("import directory RVA outside sections")
    dlls = []
    pos = imp_off
    while pos + 20 <= len(data):
        ilt, ts, fc, name_rva, iat = struct.unpack_from("<IIIII", data, pos)
        if ilt == 0 and name_rva == 0 and iat == 0:
            break
        noff = rva_to_off(name_rva)
        if noff is None:
            fail(f"bad DLL name RVA {hex(name_rva)}")
        dll_name = data[noff:].split(b"\x00", 1)[0].decode("ascii", "replace")
        dlls.append(dll_name)
        pos += 20
    if not dlls:
        fail("zero imported DLLs")
    print(f"OK: {path} PE({'64' if magic == 0x20B else '32'}) machine={hex(machine)} entry={hex(entry_rva)} sections={[s[0] for s in sects]} dlls={dlls} reloc={rel_sz}B export={exp_sz}B")

if __name__ == "__main__":
    main()
