import struct
import sys

SPECS = {
    "freebsd": {
        "osabi": 9,
        "interp": b"/libexec/ld-elf.so.1",
        "needed": {b"libc.so.7", b"libthr.so.3"},
        "note_name": b"FreeBSD",
        "note_type": 1,
        "note_desc": 1400000,
        "randomize": False,
    },
    "openbsd": {
        "osabi": 0,
        "interp": b"/usr/libexec/ld.so",
        "needed": {b"libc.so", b"libpthread.so"},
        "note_name": b"OpenBSD",
        "note_type": 1,
        "note_desc": 0,
        "randomize": True,
    },
    "netbsd": {
        "osabi": 2,
        "interp": b"/usr/libexec/ld.elf_so",
        "needed": {b"libc.so.12", b"libpthread.so.1"},
        "note_name": b"NetBSD",
        "note_type": 1,
        "note_desc": 1000000000,
        "randomize": False,
    },
}

MACHINES = {
    "x64": 62,
    "arm64": 183,
    "riscv64": 243,
}

def read_cstr(data, off):
    end = data.index(b"\x00", off)
    return data[off:end]

def vaddr_to_off(loads, va):
    for p_off, p_va, p_filesz in loads:
        if p_va <= va < p_va + p_filesz:
            return p_off + (va - p_va)
    raise AssertionError(f"vaddr {va:#x} not mapped in PT_LOAD")

def verify(path, os_name, arch_name, shared=False):
    spec = SPECS[os_name]
    data = open(path, "rb").read()
    assert len(data) >= 64, "file too small"
    assert data[:7] == b"\x7fELF\x02\x01\x01", f"bad ELF64 ident: {data[:7]!r}"
    assert data[7] == spec["osabi"], f"EI_OSABI {data[7]} != {spec['osabi']}"
    e_type, e_machine, e_version, e_entry, e_phoff = struct.unpack_from("<HHIQQ", data, 16)
    e_phentsize, e_phnum = struct.unpack_from("<HH", data, 54)
    assert e_type == 3, f"e_type {e_type} != ET_DYN(3)"
    assert e_machine == MACHINES[arch_name], f"e_machine {e_machine} != {MACHINES[arch_name]}"
    assert e_version == 1, f"e_version {e_version} != 1"
    assert e_phentsize == 56, f"e_phentsize {e_phentsize} != 56"
    phdrs = {}
    loads = []
    for i in range(e_phnum):
        p_type, p_flags, p_off, p_va, p_pa, p_filesz, p_memsz, p_align = struct.unpack_from(
            "<IIQQQQQQ", data, e_phoff + i * 56
        )
        phdrs.setdefault(p_type, []).append((p_flags, p_off, p_va, p_filesz, p_memsz, p_align))
        if p_type == 1:
            loads.append((p_off, p_va, p_filesz))
            assert (p_flags & 3) != 3, f"W+X PT_LOAD at {p_va:#x}"
            assert p_off % p_align == p_va % p_align, f"unaligned PT_LOAD at {p_va:#x}"
    assert 6 in phdrs, "missing PT_PHDR"
    assert 4 in phdrs, "missing PT_NOTE"
    assert 2 in phdrs, "missing PT_DYNAMIC"
    assert 0x6474e551 in phdrs, "missing PT_GNU_STACK"
    assert (phdrs[0x6474e551][0][0] & 1) == 0, "PT_GNU_STACK is executable"
    if not shared:
        assert 3 in phdrs, "missing PT_INTERP"
        _, ioff, _, isz, _, _ = phdrs[3][0]
        interp = data[ioff:ioff + isz].rstrip(b"\x00")
        assert interp == spec["interp"], f"PT_INTERP {interp!r} != {spec['interp']!r}"
        assert e_entry != 0, "zero entry point"
    _, noff, _, nsz, _, _ = phdrs[4][0]
    namesz, descsz, ntype = struct.unpack_from("<III", data, noff)
    name = data[noff + 12:noff + 12 + namesz].rstrip(b"\x00")
    desc_off = noff + 12 + ((namesz + 3) & ~3)
    desc = struct.unpack_from("<I", data, desc_off)[0]
    assert name == spec["note_name"], f"PT_NOTE name {name!r} != {spec['note_name']!r}"
    assert ntype == spec["note_type"], f"PT_NOTE type {ntype} != {spec['note_type']}"
    assert descsz == 4 and desc == spec["note_desc"], f"PT_NOTE desc {desc} != {spec['note_desc']}"
    assert nsz >= 12 + ((namesz + 3) & ~3) + 4, "truncated PT_NOTE"
    if spec["randomize"]:
        assert 0x65a3db66 in phdrs, "missing PT_OPENBSD_RANDOMIZE"
        _, roff, rva, rfsz, rmsz, _ = phdrs[0x65a3db66][0]
        assert rfsz == 8 and rmsz == 8, "PT_OPENBSD_RANDOMIZE size != 8"
        assert roff + 8 <= len(data) and rva != 0, "invalid PT_OPENBSD_RANDOMIZE range"
    else:
        assert 0x65a3db66 not in phdrs, "unexpected PT_OPENBSD_RANDOMIZE"
    _, doff, _, dsz, _, _ = phdrs[2][0]
    dyn = {}
    needed_offs = []
    for pos in range(doff, doff + dsz, 16):
        tag, val = struct.unpack_from("<QQ", data, pos)
        if tag == 0:
            break
        if tag == 1:
            needed_offs.append(val)
        dyn[tag] = val
    for req in (4, 5, 6, 10, 11, 30, 0x6ffffffb):
        assert req in dyn, f"missing dynamic tag {req:#x}"
    assert dyn[11] == 24, f"DT_SYMENT {dyn[11]} != 24"
    assert (dyn[30] & 8) != 0, "DF_BIND_NOW not set"
    assert (dyn[0x6ffffffb] & 1) != 0, "DF_1_NOW not set"
    if not shared:
        assert (dyn[0x6ffffffb] & 0x08000000) != 0, "DF_1_PIE not set"
    else:
        assert 14 in dyn, "missing DT_SONAME"
    str_off = vaddr_to_off(loads, dyn[5])
    needed = {read_cstr(data, str_off + o) for o in needed_offs}
    assert spec["needed"].issubset(needed), f"DT_NEEDED {needed!r} missing {spec['needed']!r}"
    hash_off = vaddr_to_off(loads, dyn[4])
    nbucket, nchain = struct.unpack_from("<II", data, hash_off)
    assert nbucket >= 1 and nchain >= 1, "empty DT_HASH"
    sym_off = vaddr_to_off(loads, dyn[6])
    for idx in range(1, nchain):
        st_name = struct.unpack_from("<I", data, sym_off + idx * 24)[0]
        sname = read_cstr(data, str_off + st_name)
        assert b"$" not in sname, f"unnormalized symbol {sname!r}"
        assert sname != b"___error", "unnormalized ___error"
    if 7 in dyn:
        assert dyn[9] == 24, f"DT_RELAENT {dyn[9]} != 24"
        assert dyn[8] % 24 == 0, "DT_RELASZ not multiple of 24"
    return True

def main():
    args = sys.argv[1:]
    shared = False
    if "--shared" in args:
        shared = True
        args.remove("--shared")
    if len(args) != 3:
        sys.stderr.write("usage: verify_bsd_elf.py [--shared] <path> <freebsd|openbsd|netbsd> <x64|arm64|riscv64>\n")
        return 2
    verify(args[0], args[1], args[2], shared=shared)
    print(f"OK {args[0]} ({args[1]}-{args[2]}{' shared' if shared else ''})")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
