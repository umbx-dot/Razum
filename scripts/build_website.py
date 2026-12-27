#!/usr/bin/env python3
import os
import shutil

from website import PUBLIC
from website.export_cli_docs import export_cli_docs
from website.pages_compiler import (
    build_internals_optimizer,
    build_internals_rasm,
    build_internals_rz,
    build_internals_rzc,
)
from website.pages_cookbook import build_cookbook
from website.pages_docs import build_docs_hub, build_language_guide
from website.pages_guide import build_download, build_get_started
from website.pages_home import build_home
from website.pages_stdlib import build_stdlib_pages
from website.pages_try import build_try
from website.parse_stdlib import parse_stdlib_symbols


def clean_old_docs():
    stdlib_dir = os.path.join(PUBLIC, "docs", "stdlib")
    if os.path.isdir(stdlib_dir):
        shutil.rmtree(stdlib_dir)


def main():
    clean_old_docs()
    packages = parse_stdlib_symbols()
    build_home(packages)
    build_get_started()
    build_download()
    build_try()
    build_docs_hub(packages)
    build_language_guide()
    recipe_search = build_cookbook()
    build_internals_rzc()
    build_internals_rz()
    build_internals_rasm()
    build_internals_optimizer()
    sym_count = build_stdlib_pages(packages, recipe_search)
    cli_count = export_cli_docs(packages)
    html_count = sum(
        1 for _, _, fns in os.walk(PUBLIC) for fn in fns if fn.endswith(".html")
    )
    print(f"Generated {html_count} HTML pages, {sym_count} search entries, and {cli_count} CLI doc symbols under {PUBLIC}")


if __name__ == "__main__":
    main()
