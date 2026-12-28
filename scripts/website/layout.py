import html
import os

from . import GH, GH_TREE, PUBLIC
from .stdlib_meta import STDLIB_META


def esc(s: str) -> str:
    return html.escape(s, quote=True)


def code_block(src: str, lang: str = "razum") -> str:
    cls = f' class="lang-{lang}"' if lang else ""
    return f"<pre><code{cls}>{esc(src.strip())}</code></pre>"


def gh_link(path: str, label: str = None, line: int = None, tree: bool = False) -> str:
    base = GH_TREE if tree else GH
    suffix = f"#L{line}" if line else ""
    text = label or (f"{path}:{line}" if line else path)
    return f'<a class="src-link" href="{base}/{path}{suffix}" target="_blank" rel="noopener">{esc(text)}</a>'


def table_html(headers, rows) -> str:
    ths = "".join(f"<th>{esc(h)}</th>" for h in headers)
    trs = []
    for r in rows:
        tds = "".join(f"<td>{c}</td>" for c in r)
        trs.append(f"<tr>{tds}</tr>")
    return f'<div class="table-wrap"><table><thead><tr>{ths}</tr></thead><tbody>{"".join(trs)}</tbody></table></div>'


def topbar_html(active: str) -> str:
    def cls(k: str) -> str:
        return ' class="active"' if active == k else ""
    return f"""<header class="topbar">
  <div class="topbar-inner">
    <div class="topbar-left">
      <a class="brand" href="/" aria-label="Razum home">
        <span class="brand-mark">rz<span class="brand-cursor">_</span></span>
        <span class="brand-name">Razum</span>
      </a>
      <nav class="topnav" aria-label="Main navigation">
        <a href="/get-started/"{cls("get-started")}>Get Started</a>
        <a href="/download/"{cls("download")}>Download</a>
        <a href="/docs/"{cls("docs")}>Docs</a>
        <a href="/try/"{cls("try")}>Try Razum</a>
      </nav>
    </div>
    <div class="topbar-right">
      <div class="search-wrap">
        <input id="wiki-search" class="search-input" type="search" placeholder="Search docs (/)" autocomplete="off" aria-label="Search standard library symbols and recipes">
        <div id="wiki-search-results" class="search-results" hidden></div>
      </div>
      <a class="top-btn" href="https://github.com/umbx-dot/Razum" target="_blank" rel="noopener">GitHub</a>
      <button type="button" id="theme-toggle" class="top-btn">Light</button>
    </div>
  </div>
</header>"""


def footer_html() -> str:
    return """<footer class="footer">
  <div class="footer-inner">
    <span><strong style="color:var(--accent);font-family:var(--font-mono);">rz_</strong> Razum</span>
    <span>
      <a href="/get-started/">Get Started</a> |
      <a href="/download/">Download</a> |
      <a href="/docs/">Docs</a> |
      <a href="/try/">Try Razum</a> |
      <a href="https://github.com/umbx-dot/Razum" target="_blank" rel="noopener">GitHub</a>
    </span>
  </div>
</footer>"""


THEME_BOOT = """<script>(function(){try{var t=localStorage.getItem("razum-theme");if(!t)t=window.matchMedia&&window.matchMedia("(prefers-color-scheme: light)").matches?"light":"dark";document.documentElement.setAttribute("data-theme",t);}catch(_){document.documentElement.setAttribute("data-theme","dark");}})();</script>"""


def page_shell(title: str, active: str, body: str, scripts=None, desc: str = "Razum: ultra-fast, zero-GC compiled programming language with Go-like syntax and 30 native targets.") -> str:
    extra = "".join(f'<script src="{s}" defer></script>\n' for s in (scripts or []))
    return f"""<!DOCTYPE html>
<html lang="en" data-theme="dark">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>{esc(title)} | Razum</title>
  <meta name="description" content="{esc(desc)}">
  <link rel="icon" type="image/svg+xml" href="/favicon.svg">
  {THEME_BOOT}
  <link rel="stylesheet" href="/assets/style.css">
  <script src="/assets/site.js" defer></script>
  {extra}
</head>
<body>
{topbar_html(active)}
<div id="app-root">
{body}
</div>
{footer_html()}
</body>
</html>
"""


def wiki_sidebar(current: str) -> str:
    def link(href: str, label: str) -> str:
        cls = ' class="active"' if current == href or (href.startswith("/docs/stdlib/") and current.startswith(href)) else ""
        return f'<li><a href="{href}"{cls}>{esc(label)}</a></li>'

    std_links = "\n".join(link(f"/docs/stdlib/{name}/", name) for name, _ in STDLIB_META)
    return f"""<aside class="wiki-sidebar" aria-label="Documentation sidebar">
  <div class="sb-section">
    <p class="sb-heading">General</p>
    <ul class="sb-list">
      {link("/docs/", "Docs Index")}
      {link("/docs/cookbook/", "Cookbook & Recipes")}
      {link("/get-started/", "Get Started")}
      {link("/download/", "Download")}
      {link("/docs/language/", "Language Reference")}
    </ul>
  </div>
  <div class="sb-section">
    <p class="sb-heading">Compiler &amp; Tools</p>
    <ul class="sb-list">
      {link("/docs/internals/rzc/", "rzc Compiler")}
      {link("/docs/internals/rz/", "rz Build Driver")}
      {link("/docs/internals/rasm/", "rasm & Target Arches")}
      {link("/docs/internals/optimizer/", "Optimizer & Benchmarks")}
    </ul>
  </div>
  <div class="sb-section">
    <p class="sb-heading">Standard Library</p>
    <ul class="sb-list">
      {std_links}
    </ul>
  </div>
</aside>"""


def wiki_page(title: str, path: str, crumbs, content: str, active: str = "docs") -> str:
    crumb_parts = []
    for i, (label, href) in enumerate(crumbs):
        if i > 0:
            crumb_parts.append(" / ")
        if href:
            crumb_parts.append(f'<a href="{href}">{esc(label)}</a>')
        else:
            crumb_parts.append(esc(label))
    body = f"""<div class="wiki-layout">
  {wiki_sidebar(path)}
  <main class="wiki-main">
    <div class="crumb">{"".join(crumb_parts)}</div>
    {content}
  </main>
</div>"""
    return page_shell(title, active, body)


def write_page(rel_path: str, content: str):
    assert "\u2014" not in content, f"Em dash found in {rel_path}"
    assert "\u2013" not in content, f"En dash found in {rel_path}"
    assert "playground" not in content.lower(), f"Forbidden word 'playground' found in {rel_path}"
    full = os.path.join(PUBLIC, rel_path)
    os.makedirs(os.path.dirname(full), exist_ok=True)
    with open(full, "w", encoding="utf-8") as f:
        f.write(content)
