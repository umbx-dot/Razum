import hashlib
import struct
import sys


def verify_macho(path, expected_arch=None, expected_platform=None, expected_kind="exe"):
    with open(path, "rb") as f:
        data = f.read()
    magic, cputype, cpusub, filetype, ncmds, sizeofcmds, flags, reserved = struct.unpack_from("<8I", data, 0)
    assert magic == 0xFEEDFACF, f"bad magic {hex(magic)}"
    is_dylib = expected_kind == "dylib"
    assert filetype == (6 if is_dylib else 2), f"bad filetype {filetype}"
    req_flags = 0x100085 if is_dylib else 0x200085
    assert (flags & req_flags) == req_flags, f"bad flags {hex(flags)}"
    if expected_arch == "arm64":
        assert cputype == 0x0100000C, f"expected arm64, got {hex(cputype)}"
    elif expected_arch == "x64":
        assert cputype == 0x01000007, f"expected x86_64, got {hex(cputype)}"
    page_size = 0x4000 if cputype == 0x0100000C else 0x1000
    off = 32
    segs = {}
    fixups_cmd = None
    exports_cmd = None
    codesig_cmd = None
    main_off = None
    dylinker = None
    id_dylib = None
    build_plat = None
    dylibs = []
    for _ in range(ncmds):
        cmd, cmdsize = struct.unpack_from("<II", data, off)
        if cmd == 0x19:
            name = data[off + 8 : off + 24].split(b"\x00", 1)[0].decode()
            vmaddr, vmsize, fileoff, filesize, maxp, initp, nsects, sflags = struct.unpack_from("<4Q4I", data, off + 24)
            segs[name] = (vmaddr, vmsize, fileoff, filesize, maxp, initp, nsects)
        elif cmd == 0x80000034:
            fixups_cmd = struct.unpack_from("<II", data, off + 8)
        elif cmd == 0x80000033:
            exports_cmd = struct.unpack_from("<II", data, off + 8)
        elif cmd == 0x1D:
            codesig_cmd = struct.unpack_from("<II", data, off + 8)
        elif cmd == 0x80000028:
            main_off = struct.unpack_from("<Q", data, off + 8)[0]
        elif cmd == 0x0E:
            no = struct.unpack_from("<I", data, off + 8)[0]
            dylinker = data[off + no : off + cmdsize].split(b"\x00", 1)[0].decode()
        elif cmd == 0x0D:
            no = struct.unpack_from("<I", data, off + 8)[0]
            id_dylib = data[off + no : off + cmdsize].split(b"\x00", 1)[0].decode()
        elif cmd == 0x0C:
            no = struct.unpack_from("<I", data, off + 8)[0]
            dylibs.append(data[off + no : off + cmdsize].split(b"\x00", 1)[0].decode())
        elif cmd == 0x32:
            build_plat = struct.unpack_from("<I", data, off + 8)[0]
        off += cmdsize
    assert off == 32 + sizeofcmds, "sizeofcmds mismatch"
    plat_map = {
        "macos": 1, "ios": 2, "tvos": 3, "watchos": 4,
        "ios-sim": 7, "tvos-sim": 8, "watchos-sim": 9,
        "visionos": 11, "visionos-sim": 12,
    }
    if expected_platform is not None:
        assert build_plat == plat_map[expected_platform], f"expected platform {expected_platform}, got {build_plat}"
    assert "/usr/lib/libSystem.B.dylib" in dylibs, f"missing libSystem in {dylibs}"
    if is_dylib:
        assert id_dylib is not None and id_dylib.startswith("@rpath/"), f"bad LC_ID_DYLIB {id_dylib}"
        req_segs = ("__TEXT", "__DATA", "__LINKEDIT")
        base_vm = 0
    else:
        assert dylinker == "/usr/lib/dyld", f"bad dylinker {dylinker}"
        req_segs = ("__PAGEZERO", "__TEXT", "__DATA", "__LINKEDIT")
        base_vm = 0x100000000
    for req in req_segs:
        assert req in segs, f"missing segment {req}"
    t_vm, t_vmsz, t_fo, t_fsz, _, _, _ = segs["__TEXT"]
    d_vm, d_vmsz, d_fo, d_fsz, _, _, _ = segs["__DATA"]
    l_vm, l_vmsz, l_fo, l_fsz, _, _, _ = segs["__LINKEDIT"]
    assert t_vm == base_vm and t_fo == 0
    assert t_vmsz % page_size == 0 and d_vmsz % page_size == 0
    assert d_vm == t_vm + t_vmsz and d_fo == t_fo + t_fsz
    assert l_vm == d_vm + d_vmsz and l_fo == d_fo + d_fsz
    assert l_fo + l_fsz == len(data), "LINKEDIT does not reach EOF"
    if not is_dylib:
        assert main_off is not None and 0 < main_off < t_fsz, f"bad LC_MAIN {main_off}"
    assert fixups_cmd is not None and exports_cmd is not None
    foff, fsize = fixups_cmd
    ver, soff, ioff, symoff, icnt, ifmt, sfmt = struct.unpack_from("<7I", data, foff)
    assert ver == 0 and ifmt == 1 and sfmt == 0
    seg_cnt = struct.unpack_from("<I", data, foff + soff)[0]
    assert seg_cnt == (3 if is_dylib else 4)
    data_idx = 1 if is_dylib else 2
    data_si = struct.unpack_from("<I", data, foff + soff + 4 + data_idx * 4)[0]
    binds = 0
    rebases = 0
    if data_si != 0:
        base_si = foff + soff + data_si
        sz, ps, pfmt, seg_off, mvp, pcnt = struct.unpack_from("<IHHQIH", data, base_si)
        assert ps == page_size and pfmt == 6 and seg_off == d_vm - t_vm
        for p in range(pcnt):
            pstart = struct.unpack_from("<H", data, base_si + 22 + p * 2)[0]
            if pstart == 0xFFFF:
                continue
            cur = p * page_size + pstart
            while True:
                word = struct.unpack_from("<Q", data, d_fo + cur)[0]
                is_bind = (word >> 63) & 1
                nxt = (word >> 51) & 0xFFF
                if is_bind:
                    assert (word & 0xFFFFFF) < icnt
                    binds += 1
                else:
                    target = word & 0xFFFFFFFFF
                    assert 0 < target < (t_vmsz + d_vmsz)
                    rebases += 1
                if nxt == 0:
                    break
                cur += nxt * 4
    assert codesig_cmd is not None
    coff, csize = codesig_cmd
    assert coff % 16 == 0 and coff + csize == len(data)
    sb_magic, sb_len, sb_cnt = struct.unpack_from(">3I", data, coff)
    assert sb_magic == 0xFADE0CC0 and sb_len == csize and sb_cnt == 1
    btype, boff = struct.unpack_from(">2I", data, coff + 12)
    cd = coff + boff
    cd_magic, cd_len, cd_ver, cd_flags, hoff, idoff, nspec, ncode, climit = struct.unpack_from(">9I", data, cd)
    hsize, htype, plat, pshift = struct.unpack_from(">4B", data, cd + 36)
    ex_base, ex_lim, ex_flags = struct.unpack_from(">3Q", data, cd + 64)
    assert cd_magic == 0xFADE0C02 and cd_ver == 0x20400 and cd_flags == 0x20002
    assert hsize == 32 and htype == 2 and pshift == 12 and climit == coff
    assert ex_base == 0 and ex_lim == t_fsz and ex_flags == (0 if is_dylib else 1)
    assert ncode == (coff + 4095) // 4096
    for i in range(ncode):
        start = i * 4096
        end = min(start + 4096, coff)
        expected = hashlib.sha256(data[start:end]).digest()
        actual = data[cd + hoff + i * 32 : cd + hoff + (i + 1) * 32]
        assert actual == expected, f"page {i} SHA-256 mismatch"
    arch_name = "arm64" if cputype == 0x0100000C else "x86_64"
    plat_name = {
        1: "macOS", 2: "iOS", 3: "tvOS", 4: "watchOS",
        7: "iOS-Simulator", 8: "tvOS-Simulator", 9: "watchOS-Simulator",
        11: "visionOS", 12: "visionOS-Simulator",
    }.get(build_plat, str(build_plat))
    kind_name = "dylib" if is_dylib else "exe"
    print(f"OK {path}: Mach-O {plat_name} {arch_name} {kind_name}, {len(data)}B, {icnt} imports ({binds} binds, {rebases} rebases), {ncode} SHA-256 pages")


if __name__ == "__main__":
    arch = sys.argv[2] if len(sys.argv) > 2 else None
    plat = sys.argv[3] if len(sys.argv) > 3 else None
    kind = sys.argv[4] if len(sys.argv) > 4 else "exe"
    verify_macho(sys.argv[1], arch, plat, kind)
