from .layout import page_shell, write_page


def build_try():
    body = """<div class="runner-wrap">
  <div>
    <h1 style="margin:0 0 6px;border:0;padding:0;font-size:1.5rem;">Try Razum</h1>
    <p class="lead" style="margin:0;">
      Compiles Razum 0.6 to WebAssembly 1.0 (WASI Preview 1) and executes locally in your browser via <code>rzc.wasm</code>. No code leaves your device.
    </p>
  </div>

  <div class="runner-bar">
    <div class="runner-group">
      <label for="runner-preset" style="font-size:0.84rem;color:var(--text-muted);">Example:</label>
      <select id="runner-preset" class="runner-select">
        <option value="hello">Hello &amp; stdio</option>
        <option value="v06">Interfaces, Tagged Unions &amp; match (0.6)</option>
        <option value="verify">Formal Verification (requires / ensures)</option>
        <option value="fib">Fibonacci &amp; Struct Methods</option>
        <option value="errors">Multi-Return &amp; error</option>
        <option value="slices">Slices &amp; Loops</option>
        <option value="args">os.Args &amp; time.NowUnixMs</option>
        <option value="warnings">Warnings &amp; Dead-Code Stripping</option>
      </select>
      <label for="runner-args" style="font-size:0.84rem;color:var(--text-muted);">Args:</label>
      <input id="runner-args" class="runner-input" type="text" value="alpha beta" placeholder="CLI args for os.Args">
    </div>
    <div class="runner-group">
      <button type="button" id="runner-fmt" class="btn btn-sm">Format</button>
      <button type="button" id="runner-download" class="btn btn-sm" disabled>.wasm</button>
      <button type="button" id="runner-verify" class="btn btn-sm">Verify</button>
      <button type="button" id="runner-run" class="btn btn-accent btn-sm">Run</button>
    </div>
  </div>

  <div class="runner-split">
    <div class="pane">
      <div class="pane-head">
        <span>main.rz</span>
        <span>target: wasip1-wasm</span>
      </div>
      <div class="editor-stage">
        <pre id="runner-highlight" class="editor-hl" aria-hidden="true"></pre>
        <textarea id="runner-editor" class="editor-ta" spellcheck="false" autocomplete="off" autocorrect="off" autocapitalize="off" aria-label="Razum code editor"></textarea>
      </div>
    </div>

    <div class="pane">
      <div class="pane-head">
        <span>Output</span>
        <span>WASI Preview 1</span>
      </div>
      <pre id="runner-output" class="out-pre">Loading rzc.wasm...</pre>
      <div id="runner-diag" class="diag-box" hidden></div>
      <div id="runner-metrics" class="metrics-line">Ready</div>
    </div>
  </div>
</div>"""
    scripts = [
        "/assets/runner_presets.js",
        "/assets/runner_wasi.js",
        "/assets/runner_compiler.js",
        "/assets/runner.js",
    ]
    write_page("try/index.html", page_shell("Try Razum", "try", body, scripts=scripts))
