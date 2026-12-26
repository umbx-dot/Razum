import json
import os

from . import PUBLIC
from .layout import code_block, esc, gh_link, table_html, wiki_page, write_page
from .pages_symbol import build_symbol_page
from .stdlib_examples import STDLIB_EXAMPLES
from .stdlib_meta import STDLIB_META


def format_callable_rows(items):
    rows = []
    for s in items:
        p_str = ", ".join(f"{pn} {pt}" for pn, pt in s["params"])
        r_str = ", ".join(s["returns"]) if s["returns"] else "void"
        if len(s["returns"]) > 1:
            r_str = f"({r_str})"
        rows.append([
            f'<a href="{s["url"]}"><code>{esc(s["name"])}</code></a>',
            f'<code>({esc(p_str)})</code>',
            f'<code>{esc(r_str)}</code>',
        ])
    return rows


def build_stdlib_pages(packages):
    search_index = []
    for pkg, summary in STDLIB_META:
        syms = packages[pkg]
        structs = sorted([s for s in syms if s["kind"] == "struct"], key=lambda x: x["name"].lower())
        enums = sorted([s for s in syms if s["kind"] == "enum"], key=lambda x: x["name"].lower())
        funcs = sorted([s for s in syms if s["kind"] == "func"], key=lambda x: (0 if "." in x["name"] else 1, x["name"].lower()))
        methods = sorted([s for s in syms if s["kind"] == "method"], key=lambda x: x["name"].lower())
        consts = sorted([s for s in syms if s["kind"] == "const"], key=lambda x: x["name"].lower())

        toc_items = ['<li><a href="#import">Import</a></li>']
        if structs:
            toc_items.append(f'<li><a href="#types">Types ({len(structs)})</a></li>')
        if enums:
            toc_items.append(f'<li><a href="#enums">Enums ({len(enums)})</a></li>')
        if funcs:
            toc_items.append(f'<li><a href="#functions">Functions ({len(funcs)})</a></li>')
        if methods:
            toc_items.append(f'<li><a href="#methods">Methods ({len(methods)})</a></li>')
        if consts:
            toc_items.append(f'<li><a href="#constants">Constants ({len(consts)})</a></li>')
        toc_items.append('<li><a href="#example">Example</a></li>')

        import_src = f'import (\n    "{pkg}"\n)'
        parts = [
            f"<h1>Package <code>{pkg}</code></h1>",
            f'<p class="lead">{esc(summary)}</p>',
            f'<p>{gh_link(f"libraries/{pkg}", f"libraries/{pkg}/", tree=True)}</p>',
            f'<div class="toc-box"><p class="toc-title">Contents</p><ul>{"".join(toc_items)}</ul></div>',
            f'<h2 id="import">Import</h2>\n{code_block(import_src, "razum")}',
        ]

        if structs:
            rows = [[f'<a href="{s["url"]}"><code>{esc(s["name"])}</code></a>', f'{len(s.get("fields", []))} fields', gh_link(s["files"][0][0], os.path.basename(s["files"][0][0]), s["files"][0][1])] for s in structs]
            parts.append('<h2 id="types">Types</h2>\n' + table_html(["Struct", "Fields", "Source"], rows))

        if enums:
            rows = [[f'<a href="{s["url"]}"><code>{esc(s["name"])}</code></a>', f'{len(s.get("members", []))} members', gh_link(s["files"][0][0], os.path.basename(s["files"][0][0]), s["files"][0][1])] for s in enums]
            parts.append('<h2 id="enums">Enums</h2>\n' + table_html(["Enum", "Members", "Source"], rows))

        if funcs:
            parts.append('<h2 id="functions">Functions</h2>\n' + table_html(["Function", "Inputs", "Returns"], format_callable_rows(funcs)))

        if methods:
            parts.append('<h2 id="methods">Methods</h2>\n' + table_html(["Method", "Inputs", "Returns"], format_callable_rows(methods)))

        if consts:
            if len(consts) > 40:
                items = "".join(f'<li><a href="{s["url"]}">{esc(s["name"])}</a></li>' for s in consts)
                parts.append(f'<h2 id="constants">Constants ({len(consts)})</h2>\n<ul class="sym-grid">{items}</ul>')
            else:
                rows = [[f'<a href="{s["url"]}"><code>{esc(s["name"])}</code></a>', f'<code>{esc(s["const_type"])}</code>', f'<code>{esc(s["const_value"])}</code>'] for s in consts]
                parts.append('<h2 id="constants">Constants</h2>\n' + table_html(["Constant", "Type", "Value"], rows))

        parts.append(f'<h2 id="example">Example</h2>\n{code_block(STDLIB_EXAMPLES[pkg], "razum")}')

        write_page(
            f"docs/stdlib/{pkg}/index.html",
            wiki_page(f"{pkg} package", f"/docs/stdlib/{pkg}/", [("Docs", "/docs/"), ("stdlib", "/docs/"), (pkg, None)], "\n".join(parts)),
        )

        search_index.append({"n": pkg, "p": "package", "u": f"/docs/stdlib/{pkg}/"})
        for sym in syms:
            build_symbol_page(pkg, sym, syms)
            search_index.append({"n": sym["name"], "p": pkg, "u": sym["url"]})

    idx_path = os.path.join(PUBLIC, "assets", "search-index.json")
    with open(idx_path, "w", encoding="utf-8") as f:
        json.dump(search_index, f, separators=(",", ":"))
    return len(search_index)
