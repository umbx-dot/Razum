import os

from . import ROOT
from .pages_cookbook import COOKBOOK_RECIPES
from .stdlib_docs import PRIMARY_SYMBOLS, SYMBOL_DOCS
from .stdlib_examples import STDLIB_EXAMPLES
from .stdlib_meta import STDLIB_META


def c_str(s: str) -> str:
    s = s.replace("\r", "")
    out = []
    for ch in s:
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\t":
            out.append("\\t")
        else:
            out.append(ch)
    encoded = "".join(out)
    assert len(encoded) < 4000, f"String literal exceeds C17 limit ({len(encoded)} chars)"
    return f'"{encoded}"'


def lookup_doc(pkg: str, name: str):
    if name in SYMBOL_DOCS:
        return SYMBOL_DOCS[name]
    prefixed = f"{pkg}.{name}"
    if prefixed in SYMBOL_DOCS:
        return SYMBOL_DOCS[prefixed]
    return None


def make_unpack_hint(name: str, returns: list) -> str:
    if len(returns) <= 1:
        return ""
    names = []
    for i, rt in enumerate(returns):
        if i == len(returns) - 1 and rt == "error":
            names.append("err")
        elif i == 1 and rt == "bool":
            names.append("ok")
        else:
            names.append(chr(97 + i))
    return f"{', '.join(names)} := {name}(...)"


def export_cli_docs(packages):
    out_dir = os.path.join(ROOT, "compiler", "rzc", "driver")
    h_path = os.path.join(out_dir, "doc_data.h")
    c_path = os.path.join(out_dir, "doc_data.c")

    header = """#pragma once

#include <stdint.h>

typedef struct {
    const char *name;
    const char *summary;
    const char *example;
} DocPackage;

typedef struct {
    const char *pkg;
    const char *name;
    const char *kind;
    const char *sig;
    const char *desc;
    const char *example;
    const char *source;
    const char *unpack;
    int32_t is_primary;
} DocSymbol;

typedef struct {
    const char *id;
    const char *title;
    const char *desc;
    const char *code;
    const char *keywords;
} DocRecipe;

extern const DocPackage DOC_PACKAGES[];
extern const int DOC_PACKAGE_COUNT;
extern const DocSymbol DOC_SYMBOLS[];
extern const int DOC_SYMBOL_COUNT;
extern const DocRecipe DOC_RECIPES[];
extern const int DOC_RECIPE_COUNT;
"""
    with open(h_path, "w", encoding="utf-8") as f:
        f.write(header)

    sym_rows = []
    for pkg, _ in STDLIB_META:
        primary_order = {n: i for i, n in enumerate(PRIMARY_SYMBOLS.get(pkg, []))}
        pkg_syms = [s for s in packages[pkg] if s["kind"] in ("func", "method", "struct", "enum")]
        pkg_syms.sort(key=lambda s: (0 if s["name"] in primary_order else 1, primary_order.get(s["name"], 9999), s["name"].lower()))
        for s in pkg_syms:
            info = lookup_doc(pkg, s["name"])
            is_prim = s["name"] in primary_order
            desc = info[0] if info else ""
            ex = info[1] if info else ""
            src = f'{s["files"][0][0]}:{s["files"][0][1]}' if s.get("files") else ""
            unpack = make_unpack_hint(s["name"], s["returns"]) if s["kind"] in ("func", "method") else ""
            sig = s["signature"].replace(f"func {pkg}__", f"func {pkg}.")
            sym_rows.append((pkg, s["name"], s["kind"], sig, desc, ex, src, unpack, is_prim))

    lines = ['#include "driver/doc_data.h"', "", "const DocPackage DOC_PACKAGES[] = {"]
    for pkg, summary in STDLIB_META:
        ex = STDLIB_EXAMPLES.get(pkg, "").strip()
        lines.append(f"    {{{c_str(pkg)}, {c_str(summary)}, {c_str(ex)}}},")
    lines.append("};")
    lines.append(f"const int DOC_PACKAGE_COUNT = {len(STDLIB_META)};")
    lines.append("")

    lines.append("const DocRecipe DOC_RECIPES[] = {")
    for rid, title, desc, code, kw in COOKBOOK_RECIPES:
        lines.append(f"    {{{c_str(rid)}, {c_str(title)}, {c_str(desc)}, {c_str(code.strip())}, {c_str(kw)}}},")
    lines.append("};")
    lines.append(f"const int DOC_RECIPE_COUNT = {len(COOKBOOK_RECIPES)};")
    lines.append("")

    lines.append("const DocSymbol DOC_SYMBOLS[] = {")
    for pkg, name, kind, sig, desc, ex, src, unpack, is_prim in sym_rows:
        prim_c = "1" if is_prim else "0"
        lines.append(
            f"    {{{c_str(pkg)}, {c_str(name)}, {c_str(kind)}, {c_str(sig)}, "
            f"{c_str(desc)}, {c_str(ex)}, {c_str(src)}, {c_str(unpack)}, {prim_c}}},"
        )
    lines.append("};")
    lines.append(f"const int DOC_SYMBOL_COUNT = {len(sym_rows)};")
    lines.append("")

    with open(c_path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))
    return len(sym_rows)
