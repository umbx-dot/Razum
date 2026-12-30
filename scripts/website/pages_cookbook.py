from .cookbook_concurrency import CONCURRENCY_RECIPES
from .cookbook_core import CORE_RECIPES
from .cookbook_data import DATA_RECIPES
from .cookbook_gui import GUI_AND_FFI_RECIPES
from .cookbook_http import HTTP_RECIPES
from .cookbook_net import NET_RECIPES
from .cookbook_text_io import TEXT_IO_RECIPES
from .layout import code_block, wiki_page, write_page

COOKBOOK_SECTIONS = [
    ("Language & Everyday Basics", CORE_RECIPES + TEXT_IO_RECIPES),
    ("Concurrency: Coroutines, Channels & OS Threads", CONCURRENCY_RECIPES),
    ("Networking & Web", NET_RECIPES + HTTP_RECIPES),
    ("JSON, Crypto & Performance", DATA_RECIPES),
    ("Native GUI, Floating Glass & C FFI", GUI_AND_FFI_RECIPES),
]

COOKBOOK_RECIPES = CORE_RECIPES + TEXT_IO_RECIPES + CONCURRENCY_RECIPES + NET_RECIPES + HTTP_RECIPES + DATA_RECIPES + GUI_AND_FFI_RECIPES


def build_cookbook():
    toc_parts = []
    body_parts = []
    for section_title, recipes in COOKBOOK_SECTIONS:
        items = "".join(f'<li><a href="#{rid}">{title}</a></li>' for rid, title, _, _, _ in recipes)
        toc_parts.append(f'<p class="toc-title" style="margin-top:0.65rem;">{section_title}</p><ul>{items}</ul>')
        body_parts.append(f'<h2 style="margin-top:2rem;border-bottom:2px solid var(--border);padding-bottom:0.35rem;">{section_title}</h2>')
        for rid, title, desc, code, _ in recipes:
            body_parts.append(f'<h3 id="{rid}">{title}</h3>\n<p>{desc}</p>\n{code_block(code, "razum")}')

    parts = [
        "<h1>Cookbook &amp; Everyday Recipes</h1>",
        f'<p class="lead">{len(COOKBOOK_RECIPES)} complete, commented, compile-verified examples for everyday Razum 0.4 programs: error handling, CLI tools, files, strings, slices, M:N coroutines, channels, TCP/UDP servers, HTTP, JSON, and hardware crypto.</p>',
        f'<div class="toc-box">{"".join(toc_parts)}</div>',
    ] + body_parts

    write_page(
        "docs/cookbook/index.html",
        wiki_page("Cookbook & Recipes", "/docs/cookbook/", [("Docs", "/docs/"), ("Cookbook", None)], "\n".join(parts)),
    )
    return [
        {"n": f"Recipe: {title}", "p": "cookbook", "u": f"/docs/cookbook/#{rid}", "d": f"{desc} {kw}", "r": 1}
        for rid, title, desc, _, kw in COOKBOOK_RECIPES
    ]
