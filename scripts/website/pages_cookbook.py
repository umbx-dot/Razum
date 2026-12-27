from .cookbook_core import CORE_RECIPES
from .cookbook_net import NET_RECIPES
from .layout import code_block, wiki_page, write_page

COOKBOOK_RECIPES = CORE_RECIPES + NET_RECIPES


def build_cookbook():
    toc = "".join(f'<li><a href="#{rid}">{title}</a></li>' for rid, title, _, _, _ in COOKBOOK_RECIPES)
    parts = [
        "<h1>Cookbook &amp; Everyday Recipes</h1>",
        '<p class="lead">Short, complete, copy-pasteable examples for everyday tasks in Razum 0.4: error checking, files, strings, threads, channels, networking, HTTP, and crypto.</p>',
        f'<div class="toc-box"><p class="toc-title">Recipes</p><ul>{toc}</ul></div>',
    ]
    for rid, title, desc, code, _ in COOKBOOK_RECIPES:
        parts.append(f'<h2 id="{rid}">{title}</h2>\n<p>{desc}</p>\n{code_block(code, "razum")}')
    write_page(
        "docs/cookbook/index.html",
        wiki_page("Cookbook & Recipes", "/docs/cookbook/", [("Docs", "/docs/"), ("Cookbook", None)], "\n".join(parts)),
    )
    return [
        {"n": f"Recipe: {title}", "p": "cookbook", "u": f"/docs/cookbook/#{rid}", "d": f"{desc} {kw}", "r": 1}
        for rid, title, desc, _, kw in COOKBOOK_RECIPES
    ]
