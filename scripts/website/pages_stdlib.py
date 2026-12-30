import json
import os

from . import PUBLIC, ROOT
from .gui_doc_categories import PACKAGE_DOC_CATEGORIES
from .layout import code_block, esc, gh_link, table_html, wiki_page, write_page
from .pages_symbol import build_symbol_page
from .stdlib_docs import PRIMARY_SYMBOLS, SYMBOL_DOCS
from .stdlib_examples import STDLIB_EXAMPLES
from .stdlib_meta import STDLIB_META


def doc_for(pkg: str, name: str):
    if name in SYMBOL_DOCS:
        return SYMBOL_DOCS[name]
    prefixed = f"{pkg}.{name}"
    if prefixed in SYMBOL_DOCS:
        return SYMBOL_DOCS[prefixed]
    return None


def clean_signature(s: dict) -> str:
    p_str = ", ".join(f"{pn} {pt}" for pn, pt in s["params"])
    r_str = ", ".join(s["returns"])
    if len(s["returns"]) > 1:
        r_str = f"({r_str})"
    ret_part = f" {r_str}" if r_str else ""
    return f'func {s["name"]}({p_str}){ret_part}'


def format_callable_rows(pkg: str, items, include_desc: bool):
    rows = []
    for s in items:
        p_str = ", ".join(f"{pn} {pt}" for pn, pt in s["params"])
        r_str = ", ".join(s["returns"]) if s["returns"] else "void"
        if len(s["returns"]) > 1:
            r_str = f"({r_str})"
        row = [
            f'<a href="{s["url"]}"><code>{esc(s["name"])}</code></a>',
            f'<code>({esc(p_str)})</code>',
            f'<code>{esc(r_str)}</code>',
        ]
        if include_desc:
            info = doc_for(pkg, s["name"])
            row.append(esc(info[0]) if info else "")
        rows.append(row)
    return rows


def export_vscode_docs(packages):
    out = {"packages": {}, "methods": {}, "symbols": {}}
    for pkg, _ in STDLIB_META:
        primary_set = set(PRIMARY_SYMBOLS.get(pkg, []))
        pkg_list = []
        for s in packages[pkg]:
            if s["kind"] not in ("func", "method"):
                continue
            info = doc_for(pkg, s["name"])
            entry = {
                "name": s["name"],
                "pkg": pkg,
                "sig": clean_signature(s),
                "params": [f"{pn} {pt}" for pn, pt in s["params"]],
                "returns": s["returns"],
                "desc": info[0] if info else "",
                "example": info[1] if info else "",
                "primary": s["name"] in primary_set,
            }
            out["symbols"][s["name"]] = entry
            if s["kind"] == "method" and "." in s["name"]:
                owner = s["name"].split(".")[0]
                out["methods"].setdefault(owner, []).append(entry)
            elif s["kind"] == "func":
                if s["name"].startswith(pkg + ".") or s["name"] in primary_set:
                    pkg_list.append(entry)
        pkg_list.sort(key=lambda x: (0 if x["primary"] else 1, x["name"].lower()))
        out["packages"][pkg] = pkg_list
    for owner in out["methods"]:
        out["methods"][owner].sort(key=lambda x: (0 if x["primary"] else 1, x["name"].lower()))
    vs_path = os.path.join(ROOT, "editors", "vscode", "stdlib_docs.json")
    with open(vs_path, "w", encoding="utf-8") as f:
        json.dump(out, f, indent=2)


def render_categorized_pkg(pkg: str, summary: str, syms, cat_defs, classifier, structs, enums, consts):
    callables = sorted([s for s in syms if s["kind"] in ("func", "method")], key=lambda x: x["name"].lower())
    buckets = {cid: [] for cid, _, _ in cat_defs}
    internals = []
    for s in callables:
        cid = classifier(s["name"], s.get("subpkg", ""))
        if cid in buckets:
            buckets[cid].append(s)
        else:
            internals.append(s)
    toc_items = ['<li><a href="#import">Quick Example</a></li>']
    for cid, ctitle, _ in cat_defs:
        if buckets[cid]:
            toc_items.append(f'<li><a href="#cat-{cid}">{esc(ctitle)} ({len(buckets[cid])})</a></li>')
    if structs:
        toc_items.append(f'<li><a href="#types">Types ({len(structs)})</a></li>')
    if enums:
        toc_items.append(f'<li><a href="#enums">Enums ({len(enums)})</a></li>')
    if internals:
        toc_items.append(f'<li><a href="#internals">Platform Internals ({len(internals)})</a></li>')
    if consts:
        toc_items.append(f'<li><a href="#constants">Constants ({len(consts)})</a></li>')
    parts = [
        f"<h1>Package <code>{pkg}</code></h1>",
        f'<p class="lead">{esc(summary)}</p>',
        f'<p>{gh_link(f"libraries/{pkg}", f"libraries/{pkg}/", tree=True)} &middot; <a href="/docs/cookbook/">See Cookbook Recipes</a></p>',
        f'<h2 id="import">Quick Example</h2>\n{code_block(STDLIB_EXAMPLES[pkg], "razum")}',
        f'<div class="toc-box"><p class="toc-title">Categories</p><ul>{"".join(toc_items)}</ul></div>',
    ]
    for cid, ctitle, cdesc in cat_defs:
        items = buckets[cid]
        if not items:
            continue
        has_desc = any(doc_for(pkg, s["name"]) for s in items)
        headers = ["Function / Method", "Inputs", "Returns", "What it does"] if has_desc else ["Function / Method", "Inputs", "Returns"]
        parts.append(
            f'<h2 id="cat-{cid}">{esc(ctitle)} ({len(items)})</h2>\n'
            f'<p>{esc(cdesc)}</p>\n'
            + table_html(headers, format_callable_rows(pkg, items, has_desc))
        )
    if structs:
        rows = [[f'<a href="{s["url"]}"><code>{esc(s["name"])}</code></a>', f'{len(s.get("fields", []))} fields', gh_link(s["files"][0][0], os.path.basename(s["files"][0][0]), s["files"][0][1])] for s in structs]
        parts.append(
            f'<h2 id="types">Types ({len(structs)})</h2>\n'
            f'<details class="lowlevel-box"><summary>Show all {len(structs)} structs</summary>\n'
            + table_html(["Struct", "Fields", "Source"], rows)
            + "\n</details>"
        )
    if enums:
        rows = [[f'<a href="{s["url"]}"><code>{esc(s["name"])}</code></a>', f'{len(s.get("members", []))} members', gh_link(s["files"][0][0], os.path.basename(s["files"][0][0]), s["files"][0][1])] for s in enums]
        parts.append('<h2 id="enums">Enums</h2>\n' + table_html(["Enum", "Members", "Source"], rows))
    if internals:
        parts.append(
            f'<h2 id="internals">Platform Internals ({len(internals)})</h2>\n'
            f'<details class="lowlevel-box"><summary>Show {len(internals)} internal Wayland, X11, Win32, Darwin, font &amp; codec helpers</summary>\n'
            + table_html(["Function / Method", "Inputs", "Returns"], format_callable_rows(pkg, internals, False))
            + "\n</details>"
        )
    if consts:
        items = "".join(f'<li><a href="{s["url"]}">{esc(s["name"])}</a></li>' for s in consts)
        parts.append(
            f'<h2 id="constants">Constants ({len(consts)})</h2>\n'
            f'<details class="lowlevel-box"><summary>Show all {len(consts)} constants</summary><ul class="sym-grid">{items}</ul></details>'
        )
    return "\n".join(parts)


def build_stdlib_pages(packages, extra_search=None):
    search_index = list(extra_search or [])
    export_vscode_docs(packages)
    for pkg, summary in STDLIB_META:
        syms = packages[pkg]
        primary_names = PRIMARY_SYMBOLS.get(pkg, [])
        primary_order = {name: i for i, name in enumerate(primary_names)}
        primary_callables = [s for s in syms if s["kind"] in ("func", "method") and s["name"] in primary_order]
        primary_callables.sort(key=lambda x: primary_order[x["name"]])
        primary_set = {s["name"] for s in primary_callables}

        structs = sorted([s for s in syms if s["kind"] == "struct"], key=lambda x: x["name"].lower())
        enums = sorted([s for s in syms if s["kind"] == "enum"], key=lambda x: x["name"].lower())
        other_funcs = sorted([s for s in syms if s["kind"] == "func" and s["name"] not in primary_set], key=lambda x: x["name"].lower())
        other_methods = sorted([s for s in syms if s["kind"] == "method" and s["name"] not in primary_set], key=lambda x: x["name"].lower())
        consts = sorted([s for s in syms if s["kind"] == "const"], key=lambda x: x["name"].lower())

        if pkg in PACKAGE_DOC_CATEGORIES:
            cat_defs, classifier = PACKAGE_DOC_CATEGORIES[pkg]
            body = render_categorized_pkg(pkg, summary, syms, cat_defs, classifier, structs, enums, consts)
            write_page(
                f"docs/stdlib/{pkg}/index.html",
                wiki_page(f"{pkg} package", f"/docs/stdlib/{pkg}/", [("Docs", "/docs/"), ("stdlib", "/docs/"), (pkg, None)], body),
            )
            search_index.append({"n": pkg, "p": "package", "u": f"/docs/stdlib/{pkg}/", "d": summary, "r": 1})
            for sym in syms:
                build_symbol_page(pkg, sym, syms)
                info = doc_for(pkg, sym["name"])
                entry = {"n": sym["name"], "p": pkg, "u": sym["url"]}
                if info:
                    entry["d"] = info[0]
                if sym["name"] in primary_set or (sym["kind"] in ("func", "method") and classifier(sym["name"], sym.get("subpkg", "")) != "internal"):
                    entry["r"] = 1
                search_index.append(entry)
            continue

        toc_items = ['<li><a href="#import">Quick Example</a></li>']
        if primary_callables:
            toc_items.append(f'<li><a href="#common">Common API ({len(primary_callables)})</a></li>')
        if structs:
            toc_items.append(f'<li><a href="#types">Types ({len(structs)})</a></li>')
        if enums:
            toc_items.append(f'<li><a href="#enums">Enums ({len(enums)})</a></li>')
        if other_funcs or other_methods:
            toc_items.append(f'<li><a href="#lowlevel">All / Low-Level Functions ({len(other_funcs) + len(other_methods)})</a></li>')
        if consts:
            toc_items.append(f'<li><a href="#constants">Constants ({len(consts)})</a></li>')

        parts = [
            f"<h1>Package <code>{pkg}</code></h1>",
            f'<p class="lead">{esc(summary)}</p>',
            f'<p>{gh_link(f"libraries/{pkg}", f"libraries/{pkg}/", tree=True)} &middot; <a href="/docs/cookbook/">See Cookbook Recipes</a></p>',
            f'<h2 id="import">Quick Example</h2>\n{code_block(STDLIB_EXAMPLES[pkg], "razum")}',
            f'<div class="toc-box"><p class="toc-title">Contents</p><ul>{"".join(toc_items)}</ul></div>',
        ]

        if primary_callables:
            parts.append(
                '<h2 id="common">Common API</h2>\n'
                '<p>Start here for everyday code. Click any symbol to see its return values, usage example, and source.</p>\n'
                + table_html(["Function / Method", "Inputs", "Returns", "What it does"], format_callable_rows(pkg, primary_callables, True))
            )

        if structs:
            rows = [[f'<a href="{s["url"]}"><code>{esc(s["name"])}</code></a>', f'{len(s.get("fields", []))} fields', gh_link(s["files"][0][0], os.path.basename(s["files"][0][0]), s["files"][0][1])] for s in structs]
            if len(structs) > 12:
                parts.append(
                    f'<h2 id="types">Types ({len(structs)})</h2>\n'
                    f'<details class="lowlevel-box"><summary>Show all {len(structs)} structs</summary>\n'
                    + table_html(["Struct", "Fields", "Source"], rows)
                    + "\n</details>"
                )
            else:
                parts.append('<h2 id="types">Types</h2>\n' + table_html(["Struct", "Fields", "Source"], rows))

        if enums:
            rows = [[f'<a href="{s["url"]}"><code>{esc(s["name"])}</code></a>', f'{len(s.get("members", []))} members', gh_link(s["files"][0][0], os.path.basename(s["files"][0][0]), s["files"][0][1])] for s in enums]
            parts.append('<h2 id="enums">Enums</h2>\n' + table_html(["Enum", "Members", "Source"], rows))

        if other_funcs or other_methods:
            inner = []
            if other_funcs:
                inner.append(table_html(["Function", "Inputs", "Returns"], format_callable_rows(pkg, other_funcs, False)))
            if other_methods:
                inner.append(table_html(["Method", "Inputs", "Returns"], format_callable_rows(pkg, other_methods, False)))
            if primary_callables:
                parts.append(
                    f'<h2 id="lowlevel">Low-Level &amp; Platform API</h2>\n'
                    f'<details class="lowlevel-box"><summary>Show {len(other_funcs) + len(other_methods)} additional low-level functions &amp; methods</summary>\n'
                    + "\n".join(inner)
                    + "\n</details>"
                )
            else:
                parts.append('<h2 id="lowlevel">Functions &amp; Methods</h2>\n' + "\n".join(inner))

        if consts:
            if len(consts) > 40:
                items = "".join(f'<li><a href="{s["url"]}">{esc(s["name"])}</a></li>' for s in consts)
                parts.append(
                    f'<h2 id="constants">Constants ({len(consts)})</h2>\n'
                    f'<details class="lowlevel-box"><summary>Show all {len(consts)} constants</summary><ul class="sym-grid">{items}</ul></details>'
                )
            else:
                rows = [[f'<a href="{s["url"]}"><code>{esc(s["name"])}</code></a>', f'<code>{esc(s["const_type"])}</code>', f'<code>{esc(s["const_value"])}</code>'] for s in consts]
                parts.append('<h2 id="constants">Constants</h2>\n' + table_html(["Constant", "Type", "Value"], rows))

        write_page(
            f"docs/stdlib/{pkg}/index.html",
            wiki_page(f"{pkg} package", f"/docs/stdlib/{pkg}/", [("Docs", "/docs/"), ("stdlib", "/docs/"), (pkg, None)], "\n".join(parts)),
        )

        search_index.append({"n": pkg, "p": "package", "u": f"/docs/stdlib/{pkg}/", "d": summary, "r": 1})
        for sym in syms:
            build_symbol_page(pkg, sym, syms)
            info = doc_for(pkg, sym["name"])
            entry = {"n": sym["name"], "p": pkg, "u": sym["url"]}
            if info:
                entry["d"] = info[0]
            if sym["name"] in primary_set:
                entry["r"] = 1
            search_index.append(entry)

    idx_path = os.path.join(PUBLIC, "assets", "search-index.json")
    with open(idx_path, "w", encoding="utf-8") as f:
        json.dump(search_index, f, separators=(",", ":"))
    return len(search_index)
