from .layout import code_block, esc, gh_link, table_html, wiki_page, write_page
from .stdlib_docs import SYMBOL_DOCS


def lookup_doc(pkg: str, name: str):
    if name in SYMBOL_DOCS:
        return SYMBOL_DOCS[name]
    prefixed = f"{pkg}.{name}"
    if prefixed in SYMBOL_DOCS:
        return SYMBOL_DOCS[prefixed]
    return None


def unpack_hint(name: str, returns: list) -> str:
    if len(returns) <= 1:
        return ""
    vars_out = []
    for i, rt in enumerate(returns):
        if i == len(returns) - 1 and rt == "error":
            vars_out.append("err")
        elif i == 1 and rt == "bool":
            vars_out.append("ok")
        else:
            vars_out.append(chr(97 + i))
    return f'<p class="lead">Returns <strong>{len(returns)} values</strong>. Unpack them as <code>{", ".join(vars_out)} := {esc(name)}(...)</code> (use <code>_</code> to ignore an unused value).</p>'


def build_symbol_page(pkg: str, sym: dict, siblings: list):
    kind = sym["kind"]
    title = sym["name"]
    files_html = " ".join(gh_link(path, f"{path}:{line}", line=line) for path, line in sym["files"])
    import_src = f'import (\n    "{pkg}"\n)'
    info = lookup_doc(pkg, title)

    sections = []
    if info:
        sections.append(f"<p>{esc(info[0])}</p>")
    sections.append(f'<div class="sig-box"><pre><code class="lang-razum">{esc(sym["signature"])}</code></pre></div>')
    if kind in ("func", "method") and len(sym["returns"]) > 1:
        sections.append(unpack_hint(title, sym["returns"]))
    if info and info[1]:
        sections.append(f"<h2>Usage Example</h2>\n{code_block(info[1], 'razum')}")
    sections.append(f"<h2>Import</h2>\n{code_block(import_src, 'razum')}")

    if kind in ("func", "method"):
        if sym.get("receiver"):
            sections.append(f"<h2>Receiver</h2>\n<p><code>({esc(sym['receiver'])})</code></p>")
        if sym["params"]:
            rows = [[f"<code>{esc(pn)}</code>", f"<code>{esc(pt)}</code>"] for pn, pt in sym["params"]]
            sections.append("<h2>Parameters</h2>\n" + table_html(["Name", "Type"], rows))
        else:
            sections.append("<h2>Parameters</h2>\n<p>None.</p>")
        if sym["returns"]:
            rows = [[str(i + 1), f"<code>{esc(rt)}</code>"] for i, rt in enumerate(sym["returns"])]
            sections.append("<h2>Returns</h2>\n" + table_html(["Position", "Type"], rows))
        else:
            sections.append("<h2>Returns</h2>\n<p><code>void</code> (no return value).</p>")

    elif kind == "struct":
        if sym.get("fields"):
            rows = [[f"<code>{esc(fn)}</code>", f"<code>{esc(ft)}</code>"] for fn, ft in sym["fields"]]
            sections.append("<h2>Fields</h2>\n" + table_html(["Field", "Type"], rows))
        methods = [s for s in siblings if s["kind"] == "method" and s["name"].startswith(sym["name"] + ".")]
        if methods:
            mrows = [[f'<a href="{m["url"]}"><code>{esc(m["name"])}</code></a>', f'<code>{esc(m["signature"])}</code>'] for m in methods]
            sections.append("<h2>Methods</h2>\n" + table_html(["Method", "Signature"], mrows))

    elif kind == "enum":
        if sym.get("members"):
            rows = [[f"<code>{esc(sym['name'])}.{esc(mem)}</code>"] for mem in sym["members"]]
            sections.append("<h2>Members</h2>\n" + table_html(["Member"], rows))

    elif kind == "const":
        rows = [[f"<code>{esc(sym['const_type'])}</code>", f"<code>{esc(sym['const_value'])}</code>"]]
        sections.append("<h2>Value</h2>\n" + table_html(["Type", "Value"], rows))

    if sym.get("is_compiler_builtin"):
        sections.append(f"<h2>Details</h2>\n<p>{esc(sym['source'])}</p>")
    else:
        sections.append(f"<h2>Definition</h2>\n{code_block(sym['source'], 'razum')}")

    sections.append(f"<h2>Source Location</h2>\n<p>{files_html}</p>")

    same_file = [s for s in siblings if s["slug"] != sym["slug"] and s["files"][0][0] == sym["files"][0][0]]
    if same_file:
        items = "".join(f'<li><a href="{s["url"]}">{esc(s["name"])}</a></li>' for s in same_file[:24])
        sections.append(f'<h2>Defined in the Same File</h2>\n<ul class="sym-grid">{items}</ul>')

    content = f"""
<h1><code>{esc(title)}</code></h1>
<p class="lead">Package <a href="/docs/stdlib/{pkg}/"><code>{pkg}</code></a> | kind: <code>{esc(kind)}</code></p>
{"".join(sections)}
"""
    write_page(
        f"docs/stdlib/{pkg}/{sym['slug']}/index.html",
        wiki_page(
            f"{title} ({pkg})",
            sym["url"],
            [("Docs", "/docs/"), ("stdlib", "/docs/"), (pkg, f"/docs/stdlib/{pkg}/"), (title, None)],
            content,
        ),
    )
