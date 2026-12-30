import struct
import sys

def fail(msg):
    sys.stderr.write("verify_android_pie FAIL: " + msg + "\n")
    sys.exit(1)

def check_elf64(data, expect_machine, expect_align):
    if len(data) < 64 or data[:7] != b"\x7fELF\x02\x01\x01":
        fail("invalid ELF64 magic/header")
    e_type, e_machine, _, e_entry, e_phoff = struct.unpack_from("<HHIQQ", data, 16)
    e_phentsize, e_phnum = struct.unpack_from("<HH", data, 54)
    if e_type != 3:
        fail(f"expected ET_DYN (3), got {e_type}")
    if e_machine != expect_machine:
        fail(f"expected machine {expect_machine}, got {e_machine}")
    if e_entry == 0:
        fail("e_entry is 0")
    if e_phentsize != 56 or e_phnum < 5:
        fail(f"unexpected phdr table phentsize={e_phentsize} phnum={e_phnum}")
    phdrs = {}
    loads = []
    interp = None
    dyn_off = dyn_sz = 0
    for i in range(e_phnum):
        p_type, p_flags, p_off, p_va, _, p_fsz, p_msz, p_align = struct.unpack_from("<IIQQQQQQ", data, e_phoff + i * 56)
        phdrs[p_type] = phdrs.get(p_type, 0) + 1
        if p_type == 1:
            loads.append((p_flags, p_off, p_va, p_fsz, p_msz, p_align))
            if p_align != expect_align:
                fail(f"PT_LOAD align {hex(p_align)} != {hex(expect_align)}")
            if (p_off % p_align) != (p_va % p_align):
                fail(f"PT_LOAD off {hex(p_off)} and vaddr {hex(p_va)} not congruent mod {hex(p_align)}")
        elif p_type == 3:
            interp = data[p_off:p_off + p_fsz].rstrip(b"\x00").decode("ascii", "replace")
        elif p_type == 2:
            dyn_off, dyn_sz = p_off, p_fsz
        elif p_type == 0x6474e551:
            if (p_flags & 1) != 0:
                fail("PT_GNU_STACK must be non-executable")
    for req, name in [(6, "PT_PHDR"), (3, "PT_INTERP"), (2, "PT_DYNAMIC"), (0x6474e551, "PT_GNU_STACK")]:
        if req not in phdrs:
            fail(f"missing {name}")
    if interp != "/system/bin/linker64":
        fail(f"expected /system/bin/linker64, got {interp!r}")
    dyn = {}
    for k in range(0, dyn_sz, 16):
        tag, val = struct.unpack_from("<QQ", data, dyn_off + k)
        if tag == 0:
            break
        dyn[tag] = val
    for tag, name in [(1, "DT_NEEDED"), (4, "DT_HASH"), (5, "DT_STRTAB"), (6, "DT_SYMTAB"), (0x6ffffffb, "DT_FLAGS_1")]:
        if tag not in dyn:
            fail(f"missing {name}")
    if (dyn[0x6ffffffb] & 0x08000000) == 0:
        fail("DT_FLAGS_1 missing DF_1_PIE")
    str_va = dyn[5]
    needed_off = dyn[1]
    str_file = None
    for _, off, va, fsz, _, _ in loads:
        if va <= str_va < va + fsz:
            str_file = off + (str_va - va)
            break
    if str_file is None:
        fail("DT_STRTAB not in any PT_LOAD")
    needed = data[str_file + needed_off:].split(b"\x00", 1)[0].decode("ascii", "replace")
    if needed != "libc.so":
        fail(f"expected DT_NEEDED libc.so, got {needed!r}")
    return f"ELF64 PIE machine={e_machine} entry={hex(e_entry)} loads={len(loads)} interp={interp} needed={needed} align={hex(expect_align)}"

def check_elf32(data, expect_machine):
    if len(data) < 52 or data[:7] != b"\x7fELF\x01\x01\x01":
        fail("invalid ELF32 magic/header")
    e_type, e_machine, _, e_entry, e_phoff = struct.unpack_from("<HHIII", data, 16)
    e_phentsize, e_phnum = struct.unpack_from("<HH", data, 42)
    if e_type != 3:
        fail(f"expected ET_DYN (3), got {e_type}")
    if e_machine != expect_machine:
        fail(f"expected machine {expect_machine}, got {e_machine}")
    if e_entry == 0:
        fail("e_entry is 0")
    if e_phentsize != 32 or e_phnum < 5:
        fail(f"unexpected phdr table phentsize={e_phentsize} phnum={e_phnum}")
    phdrs = {}
    loads = []
    interp = None
    dyn_off = dyn_sz = 0
    for i in range(e_phnum):
        p_type, p_off, p_va, _, p_fsz, p_msz, p_flags, p_align = struct.unpack_from("<IIIIIIII", data, e_phoff + i * 32)
        phdrs[p_type] = phdrs.get(p_type, 0) + 1
        if p_type == 1:
            loads.append((p_flags, p_off, p_va, p_fsz, p_msz, p_align))
            if (p_off % p_align) != (p_va % p_align):
                fail(f"PT_LOAD off {hex(p_off)} and vaddr {hex(p_va)} not congruent mod {hex(p_align)}")
        elif p_type == 3:
            interp = data[p_off:p_off + p_fsz].rstrip(b"\x00").decode("ascii", "replace")
        elif p_type == 2:
            dyn_off, dyn_sz = p_off, p_fsz
        elif p_type == 0x6474e551:
            if (p_flags & 1) != 0:
                fail("PT_GNU_STACK must be non-executable")
    for req, name in [(6, "PT_PHDR"), (3, "PT_INTERP"), (2, "PT_DYNAMIC"), (0x6474e551, "PT_GNU_STACK")]:
        if req not in phdrs:
            fail(f"missing {name}")
    if interp != "/system/bin/linker":
        fail(f"expected /system/bin/linker, got {interp!r}")
    dyn = {}
    for k in range(0, dyn_sz, 8):
        tag, val = struct.unpack_from("<II", data, dyn_off + k)
        if tag == 0:
            break
        dyn[tag] = val
    for tag, name in [(1, "DT_NEEDED"), (4, "DT_HASH"), (5, "DT_STRTAB"), (6, "DT_SYMTAB"), (0x6ffffffb, "DT_FLAGS_1")]:
        if tag not in dyn:
            fail(f"missing {name}")
    if (dyn[0x6ffffffb] & 0x08000000) == 0:
        fail("DT_FLAGS_1 missing DF_1_PIE")
    str_va = dyn[5]
    needed_off = dyn[1]
    str_file = None
    for _, off, va, fsz, _, _ in loads:
        if va <= str_va < va + fsz:
            str_file = off + (str_va - va)
            break
    if str_file is None:
        fail("DT_STRTAB not in any PT_LOAD")
    needed = data[str_file + needed_off:].split(b"\x00", 1)[0].decode("ascii", "replace")
    if needed != "libc.so":
        fail(f"expected DT_NEEDED libc.so, got {needed!r}")
    return f"ELF32 PIE machine={e_machine} entry={hex(e_entry)} loads={len(loads)} interp={interp} needed={needed}"

def main():
    if len(sys.argv) != 3:
        fail("usage: verify_android_pie.py <arch> <path>")
    arch, path = sys.argv[1], sys.argv[2]
    with open(path, "rb") as f:
        data = f.read()
    if arch == "arm64":
        summary = check_elf64(data, 183, 0x10000)
    elif arch == "x64":
        summary = check_elf64(data, 62, 0x1000)
    elif arch == "armv7":
        summary = check_elf32(data, 40)
    elif arch == "x86":
        summary = check_elf32(data, 3)
    else:
        fail(f"unknown arch {arch}")
    print("OK:", path, summary)

if __name__ == "__main__":
    main()
