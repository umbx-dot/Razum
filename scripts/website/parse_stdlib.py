import os
import re

from . import LIB_DIR, ROOT
from .parse_syntax import (
    assign_slugs,
    display_name,
    extract_block,
    inject_builtins,
    parse_params,
    parse_returns,
)
from .stdlib_meta import STDLIB_META

FUNC_RE = re.compile(
    r'^(?:export\s+|extern\s+"[^"]+"\s+)?func\s+(?:\(([^)]+)\)\s+)?([A-Za-z_][A-Za-z0-9_]*)\s*(?:\[[^\]]+\])?\s*\(([^)]*)\)\s*([^{;]*)'
)
STRUCT_RE = re.compile(r'^type\s+([A-Za-z_][A-Za-z0-9_]*)\s+struct\s*\{')
ENUM_RE = re.compile(r'^enum\s+([A-Za-z_][A-Za-z0-9_]*)\s*\{')
CONST_RE = re.compile(r'^const\s+([A-Za-z_][A-Za-z0-9_]*)\s+([^=]+?)\s*=\s*(.+)$')
VAR_RE = re.compile(r'^var\s+([A-Za-z_][A-Za-z0-9_]*)\s+(.+)$')


def collect_package_files(pkg_dir: str):
    all_files = []
    for dp, dnames, fns in os.walk(pkg_dir):
        dnames.sort()
        rel_d = os.path.relpath(dp, pkg_dir)
        parts = [] if rel_d == "." else rel_d.split(os.sep)
        if "internal" in parts or "assembly" in parts:
            dnames[:] = []
            continue
        for fn in sorted(fns):
            if fn.endswith(".rz"):
                all_files.append(os.path.join(dp, fn))
    all_files.sort(key=lambda p: (
        1 if "/windows/" in p or "/wasm/" in p or "/native-" in p else 0,
        p,
    ))
    return all_files


def parse_file_symbols(pkg: str, fpath: str, pkg_dir: str, seen: dict, symbols: list):
    rel_repo = os.path.relpath(fpath, ROOT).replace(os.sep, "/")
    rel_pkg = os.path.relpath(fpath, pkg_dir).replace(os.sep, "/")
    if rel_pkg.startswith("linux/abi/native-") and "native-x64" not in rel_pkg:
        return
    if rel_pkg.startswith("wasm/"):
        return
    subpkg = os.path.dirname(rel_pkg) or pkg
    with open(fpath, encoding="utf-8") as fh:
        lines = fh.read().splitlines()
    for idx, line in enumerate(lines):
        if line.startswith(" ") or line.startswith("\t"):
            continue
        s = line.strip()
        if not s:
            continue
        sym = match_symbol_line(pkg, s, lines, idx, rel_repo, subpkg, seen)
        if sym is not None:
            symbols.append(sym)


def match_symbol_line(pkg, s, lines, idx, rel_repo, subpkg, seen):
    m = FUNC_RE.match(s)
    if m:
        recv, raw_name, params_s, ret_s = m.group(1), m.group(2), m.group(3), m.group(4).strip()
        if raw_name.startswith("__"):
            return None
        dname = display_name(pkg, raw_name, recv)
        kind = "method" if recv else "func"
        key = (kind, dname)
        if key in seen:
            seen[key]["files"].append((rel_repo, idx + 1))
            return None
        sym = {
            "pkg": pkg,
            "kind": kind,
            "name": dname,
            "raw_name": raw_name,
            "receiver": recv.strip() if recv else None,
            "params": parse_params(params_s),
            "returns": parse_returns(ret_s),
            "signature": s.rstrip("{").strip(),
            "source": extract_block(lines, idx, 60),
            "files": [(rel_repo, idx + 1)],
            "subpkg": subpkg,
        }
        seen[key] = sym
        return sym
    m = STRUCT_RE.match(s)
    if m:
        name = m.group(1)
        if name.startswith("__"):
            return None
        key = ("struct", name)
        if key in seen:
            seen[key]["files"].append((rel_repo, idx + 1))
            return None
        block = extract_block(lines, idx, 80)
        fields = []
        for bl in block.splitlines()[1:]:
            bs = bl.strip()
            if not bs or bs == "}":
                continue
            fp = bs.split()
            if len(fp) >= 2:
                fields.append((fp[0], " ".join(fp[1:])))
        sym = {
            "pkg": pkg,
            "kind": "struct",
            "name": name,
            "raw_name": name,
            "fields": fields,
            "signature": f"type {name} struct",
            "source": block,
            "files": [(rel_repo, idx + 1)],
            "subpkg": subpkg,
        }
        seen[key] = sym
        return sym
    m = ENUM_RE.match(s)
    if m:
        name = m.group(1)
        if name.startswith("__"):
            return None
        key = ("enum", name)
        if key in seen:
            seen[key]["files"].append((rel_repo, idx + 1))
            return None
        block = extract_block(lines, idx, 80)
        members = [bl.strip().rstrip(",") for bl in block.splitlines()[1:] if bl.strip() and bl.strip() != "}"]
        sym = {
            "pkg": pkg,
            "kind": "enum",
            "name": name,
            "raw_name": name,
            "members": members,
            "signature": f"enum {name}",
            "source": block,
            "files": [(rel_repo, idx + 1)],
            "subpkg": subpkg,
        }
        seen[key] = sym
        return sym
    m = CONST_RE.match(s)
    if m:
        name, ctype, cval = m.group(1), m.group(2).strip(), m.group(3).strip()
        if name.startswith("__"):
            return None
        key = ("const", name)
        if key in seen:
            seen[key]["files"].append((rel_repo, idx + 1))
            return None
        sym = {
            "pkg": pkg,
            "kind": "const",
            "name": name,
            "raw_name": name,
            "const_type": ctype,
            "const_value": cval,
            "signature": s,
            "source": s,
            "files": [(rel_repo, idx + 1)],
            "subpkg": subpkg,
        }
        seen[key] = sym
        return sym
    return None


def parse_stdlib_symbols():
    packages = {}
    for pkg, _ in STDLIB_META:
        pkg_dir = os.path.join(LIB_DIR, pkg)
        symbols = []
        seen = {}
        if os.path.isdir(pkg_dir):
            for fpath in collect_package_files(pkg_dir):
                parse_file_symbols(pkg, fpath, pkg_dir, seen, symbols)
        inject_builtins(pkg, symbols)
        assign_slugs(pkg, symbols)
        packages[pkg] = symbols
    return packages
