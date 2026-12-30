from .layout import esc, page_shell, table_html, write_page
from .stdlib_meta import STDLIB_META


def build_home(packages):
    hero_src = """import (
    "stdio"
)

func clamp(x int, lo int, hi int) int
    requires lo <= hi
    ensures result >= lo && result <= hi
{
    if x < lo {
        return lo
    }
    if x > hi {
        return hi
    }
    return x
}

func main() {
    var table [6]int = {4, 8, 15, 16, 23, 42}
    idx := clamp(99, 0, 5)
    print("Razum 0.6.0 on WebAssembly")
    print("verified lookup:", table[idx])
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

    bench_rows = [
        ["Sieve (10M)", '<span class="win">9.71 ms</span>', "11.19 ms", "12.13 ms", "16.80 ms", "1.7 KB"],
        ["File I/O (64 MiB)", '<span class="win">25.55 ms</span>', "28.10 ms", "27.90 ms", "36.40 ms", "5.4 KB"],
        ["SHA-256 (64 MiB)", '<span class="win">31.49 ms</span>', "n/a", "n/a", "31.72 ms", "16.6 KB"],
        ["Sort (2M ints)", '<span class="win">28.79 ms</span>', "28.76 ms", "34.10 ms", "59.40 ms", "5.5 KB"],
        ["N-Body (2M)", '<span class="win">69.40 ms</span>', "65.62 ms", "104.52 ms", "118.70 ms", "3.7 KB"],
        ["AES-GCM (32 MiB)", "6.75 ms", "n/a", "n/a", "6.71 ms", "12.0 KB"],
    ]

    body = f"""<main class="page-wrap">
  <div class="home-grid">
    <div>
      <h1 class="hero-title">Ultra-fast systems code.<br><span class="hero-accent">Go simplicity, zero GC.</span></h1>
      <p class="lead">
        Razum compiles in under 10 ms to tiny standalone native binaries that rival or beat C, Rust, and Go. Write clean Go-like code with struct value returns, interfaces, tagged unions &amp; exhaustive <code>match</code>, generics, automatic RAII ownership, M:N coroutines, compile-time <code>go scope</code> data-race safety, a built-in formal verifier, and <code>rz bindgen</code> C FFI, targeting 60 architectures with zero external linkers.
      </p>
      <div class="action-links">
        <a class="btn btn-accent" href="/get-started/">Get Started</a>
        <a class="btn" href="/download/">Download</a>
        <a class="btn" href="/docs/">Docs</a>
        <a class="btn" href="/try/">Try in Browser</a>
      </div>
    </div>

    <div class="code-box">
      <div class="code-box-head">
        <span>main.rz (local rzc.wasm)</span>
        <span style="display:inline-flex;gap:6px;">
          <button type="button" id="hero-verify-btn" class="btn btn-sm">Verify</button>
          <button type="button" id="hero-run-btn" class="btn btn-accent btn-sm">Run</button>
        </span>
      </div>
      <pre><code id="hero-code" class="lang-razum">{esc(hero_src)}</code></pre>
      <div id="hero-output" class="code-box-out">Click Run to compile and execute locally in WebAssembly.</div>
    </div>
  </div>

  <div class="stat-strip">
    <div class="stat-cell">
      <div class="stat-val">&lt; 10 ms</div>
      <div class="stat-lbl">Native compile time</div>
    </div>
    <div class="stat-cell">
      <div class="stat-val">1.7 - 16 KB</div>
      <div class="stat-lbl">Static native binaries</div>
    </div>
    <div class="stat-cell">
      <div class="stat-val">60 targets</div>
      <div class="stat-lbl">Built-in assembler &amp; linker</div>
    </div>
    <div class="stat-cell">
      <div class="stat-val">0 GC / 0 deps</div>
      <div class="stat-lbl">RAII + static race &amp; contract proofs</div>
    </div>
  </div>

  <h2>Measured Performance (Linux x86-64, Zen 3)</h2>
  <p class="lead">
    Wall-clock medians against Rust, GCC 16, and Go 1.27, plus verified bounds-check elision and M:N work-stealing coroutines. <a href="/docs/internals/optimizer/">Full optimizer architecture &amp; methodology</a>.
  </p>
  {table_html(["Benchmark", "Razum 0.4", "Rust", "C (GCC 16)", "Go 1.27", "Razum Binary"], bench_rows)}

  <div class="two-col" style="margin: 24px 0 28px;">
    <div class="wiki-panel">
      <div class="wiki-panel-head">Start Building</div>
      <div class="wiki-panel-body">
        <ul>
          <li><a href="/get-started/">Get Started</a>: install, <code>rz init</code>, format, verify, and cross-compile</li>
          <li><a href="/docs/cookbook/">Cookbook &amp; Recipes</a>: copy-pasteable TCP, HTTP, JSON, channels, and file I/O</li>
          <li><a href="/docs/language/">Language Reference</a>: types, <code>go scope</code>, <code>requires</code>/<code>ensures</code>, and C FFI</li>
          <li><a href="/try/">Try Razum</a>: compile, run, and formally verify Razum locally via Wasm</li>
        </ul>
      </div>
    </div>
    <div class="wiki-panel">
      <div class="wiki-panel-head">Compiler &amp; Architecture</div>
      <div class="wiki-panel-body">
        <ul>
          <li><a href="/docs/internals/rzc/">rzc Compiler</a>: self-hosted frontend, static race checker, built-in formal prover</li>
          <li><a href="/docs/internals/rz/">rz Build Driver</a>: <code>razum.toml</code>, incremental receipts, 1,024-worker DAG</li>
          <li><a href="/docs/internals/rasm/">rasm &amp; Targets</a>: native ELF64/32, PE32/PE32+, pure-PIC .so/.dll, and Wasm</li>
          <li><a href="/docs/internals/optimizer/">Optimizer &amp; Benchmarks</a>: cross-module inliner, linear-scan regalloc, SIMD</li>
        </ul>
      </div>
    </div>
  </div>

  <h2>Standard Library ({total_syms} symbols)</h2>
  <p class="lead">25 embedded packages. Unused imports and dead functions are stripped to 0 bytes.</p>
  {table_html(["Package", "Contents", "Description"], pkg_rows)}
</main>"""
    scripts = [
        "/assets/runner_wasi.js",
        "/assets/runner_compiler.js",
        "/assets/runner.js",
    ]
    write_page("index.html", page_shell("Razum Programming Language", "home", body, scripts=scripts))
