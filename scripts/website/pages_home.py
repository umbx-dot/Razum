from .layout import esc, page_shell, table_html, write_page
from .stdlib_meta import STDLIB_META


def build_home(packages):
    hero_src = """import (
    "fmt"
    "os"
)

func fib(n int) int {
    if n <= 1 {
        return n
    }
    return fib(n - 1) + fib(n - 2)
}

func main() {
    fmt.Println("Razum on WebAssembly")
    fmt.Println("fib(20) =", fib(20))
    fmt.Println("args:", len(os.Args))
}"""

    total_syms = sum(len(v) for v in packages.values())
    pkg_rows = []
    for pkg, summary in STDLIB_META:
        cnt = len(packages[pkg])
        pkg_rows.append([
            f'<a href="/docs/stdlib/{pkg}/"><code>{pkg}</code></a>',
            f"{cnt} symbols",
            esc(summary),
        ])

    body = f"""<main class="page-wrap">
  <div class="home-grid">
    <div>
      <h1>Razum Programming Language</h1>
      <p class="lead">
        A compiled, statically typed systems language with Go-like syntax, deterministic RAII memory management (no garbage collector), compile-time nil safety, and a built-in self-hosted assembler and linker targeting 30 architectures.
      </p>
      <div class="action-links">
        <a class="btn btn-accent" href="/get-started/">Get Started</a>
        <a class="btn" href="/download/">Download</a>
        <a class="btn" href="/docs/">Documentation</a>
        <a class="btn" href="/try/">Try Razum in Browser</a>
      </div>
      <div class="table-wrap">
        <table>
          <tbody>
            <tr><th>Toolchain</th><td><code>rzc</code> (compiler + self-hosted <code>rasm</code>), <code>rz</code> (parallel project builder)</td></tr>
            <tr><th>Memory model</th><td>Zero GC, automatic RAII ownership, compile-time nil checks</td></tr>
            <tr><th>Targets</th><td>30 built-in architectures across Linux, Windows, Android, and WASI WebAssembly (<a href="/docs/internals/rasm/">full list</a>)</td></tr>
            <tr><th>Standard library</th><td>17 embedded packages, {total_syms} indexed symbols (unused imports stripped to 0 bytes)</td></tr>
          </tbody>
        </table>
      </div>
    </div>

    <div class="code-box">
      <div class="code-box-head">
        <span>main.rz (compiles locally via rzc.wasm)</span>
        <button type="button" id="hero-run-btn" class="btn btn-accent btn-sm">Run</button>
      </div>
      <pre><code id="hero-code" class="lang-razum">{esc(hero_src)}</code></pre>
      <div id="hero-output" class="code-box-out">Click Run to compile and execute locally in WebAssembly.</div>
    </div>
  </div>

  <div class="two-col" style="margin-bottom: 28px;">
    <div class="wiki-panel">
      <div class="wiki-panel-head">Documentation</div>
      <div class="wiki-panel-body">
        <ul>
          <li><a href="/get-started/">Get Started</a>: install, create a project, format, and cross-compile</li>
          <li><a href="/docs/language/">Language Reference</a>: types, functions, multi-return errors, ownership, concurrency</li>
          <li><a href="/download/">Download</a>: prebuilt binaries, source bootstrap, editor extension</li>
          <li><a href="/try/">Try Razum</a>: run Razum 0.4 locally in WebAssembly with no server</li>
        </ul>
      </div>
    </div>
    <div class="wiki-panel">
      <div class="wiki-panel-head">Toolchain &amp; Architecture</div>
      <div class="wiki-panel-body">
        <ul>
          <li><a href="/docs/internals/rzc/">How rzc works</a>: self-hosted frontend, checking, warnings, global DCE</li>
          <li><a href="/docs/internals/rz/">How rz works</a>: TOML manifests, incremental receipts, 1,024-worker DAG</li>
          <li><a href="/docs/internals/rasm/">How rasm works</a>: native ELF, PE32/PE32+, pure-PIC .so/.dll, and Wasm</li>
          <li><a href="/docs/internals/optimizer/">Optimizer &amp; benchmarks</a>: register allocation, SIMD, peephole passes, results</li>
        </ul>
      </div>
    </div>
  </div>

  <h2>Standard Library Index</h2>
  <p class="lead">Select a package to browse its types, functions, methods, and constants. Every symbol links to its own reference page.</p>
  {table_html(["Package", "Contents", "Description"], pkg_rows)}
</main>"""
    scripts = [
        "/assets/runner_wasi.js",
        "/assets/runner_compiler.js",
        "/assets/runner.js",
    ]
    write_page("index.html", page_shell("Razum Programming Language", "home", body, scripts=scripts))
