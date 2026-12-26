(function () {
  document.addEventListener("DOMContentLoaded", function () {
    const wasm = window.RazumWasm;
    if (!wasm) return;
    const compileAndRun = wasm.compileAndRun;
    const formatSource = wasm.formatSource;
    const fmtMs = wasm.fmtMs;

    const heroBtn = document.getElementById("hero-run-btn");
    if (heroBtn) {
      heroBtn.addEventListener("click", async function () {
        const codeEl = document.getElementById("hero-code");
        const outEl = document.getElementById("hero-output");
        if (!codeEl || !outEl) return;
        heroBtn.disabled = true;
        heroBtn.textContent = "Compiling...";
        try {
          const r = await compileAndRun(codeEl.textContent || "", ["razum", "wasm"]);
          if (r.ok) {
            outEl.textContent = r.stdout + "\n[compiled in " + fmtMs(r.compileMs) + " | " + r.wasmBytes.length + " bytes .wasm | ran in " + fmtMs(r.runMs) + "]";
          } else {
            outEl.textContent = r.diag || "Compilation failed.";
          }
        } catch (err) {
          outEl.textContent = "Error: " + err.message;
        } finally {
          heroBtn.disabled = false;
          heroBtn.textContent = "Run";
        }
      });
    }

    const editor = document.getElementById("runner-editor");
    const highlight = document.getElementById("runner-highlight");
    if (!editor || !highlight) return;

    const samples = window.RAZUM_SAMPLES || {};
    const presetEl = document.getElementById("runner-preset");
    const argsEl = document.getElementById("runner-args");
    const runBtn = document.getElementById("runner-run");
    const fmtBtn = document.getElementById("runner-fmt");
    const dlBtn = document.getElementById("runner-download");
    const outEl = document.getElementById("runner-output");
    const diagEl = document.getElementById("runner-diag");
    const metricsEl = document.getElementById("runner-metrics");
    let lastWasm = null;

    function syncHighlight() {
      highlight.innerHTML = window.highlightRazum(editor.value) + "\n";
      highlight.scrollTop = editor.scrollTop;
      highlight.scrollLeft = editor.scrollLeft;
    }

    editor.addEventListener("input", syncHighlight);
    editor.addEventListener("scroll", function () {
      highlight.scrollTop = editor.scrollTop;
      highlight.scrollLeft = editor.scrollLeft;
    });
    editor.addEventListener("keydown", function (e) {
      if ((e.ctrlKey || e.metaKey) && e.key === "Enter") {
        e.preventDefault();
        runCurrent();
        return;
      }
      if (e.key === "Tab") {
        e.preventDefault();
        const s = editor.selectionStart;
        const end = editor.selectionEnd;
        editor.value = editor.value.slice(0, s) + "    " + editor.value.slice(end);
        editor.selectionStart = editor.selectionEnd = s + 4;
        syncHighlight();
      }
    });

    async function runCurrent() {
      runBtn.disabled = true;
      runBtn.textContent = "Compiling...";
      const rawArgs = (argsEl ? argsEl.value : "").trim();
      const args = rawArgs ? rawArgs.split(/\s+/) : [];
      try {
        const r = await compileAndRun(editor.value, args);
        lastWasm = r.wasmBytes;
        if (dlBtn) dlBtn.disabled = !lastWasm;
        if (r.ok) {
          outEl.textContent = (r.stdout || "(no stdout)") + (r.stderr ? "\n[stderr]\n" + r.stderr : "");
          metricsEl.textContent = "Compiled in " + fmtMs(r.compileMs) + " | Output: " + r.wasmBytes.length + " bytes (.wasm) | Ran in " + fmtMs(r.runMs) + " | Exit: " + r.exitCode;
          if (r.diag && r.diag.trim()) {
            diagEl.hidden = false;
            diagEl.className = "diag-box is-warn";
            diagEl.textContent = r.diag.trim();
          } else {
            diagEl.hidden = true;
            diagEl.textContent = "";
          }
        } else {
          outEl.textContent = "";
          metricsEl.textContent = "Compile failed in " + fmtMs(r.compileMs);
          diagEl.hidden = false;
          diagEl.className = "diag-box is-err";
          diagEl.textContent = (r.diag || "Compilation failed.").trim();
        }
      } catch (err) {
        outEl.textContent = "";
        diagEl.hidden = false;
        diagEl.className = "diag-box is-err";
        diagEl.textContent = "Runtime error: " + err.message;
      } finally {
        runBtn.disabled = false;
        runBtn.textContent = "Run (Ctrl+Enter)";
      }
    }

    if (presetEl) {
      presetEl.addEventListener("change", function () {
        if (samples[presetEl.value]) {
          editor.value = samples[presetEl.value];
          syncHighlight();
          runCurrent();
        }
      });
    }
    if (runBtn) runBtn.addEventListener("click", runCurrent);
    if (fmtBtn) {
      fmtBtn.addEventListener("click", async function () {
        editor.value = await formatSource(editor.value);
        syncHighlight();
      });
    }
    if (dlBtn) {
      dlBtn.addEventListener("click", function () {
        if (!lastWasm) return;
        const blob = new Blob([lastWasm], { type: "application/wasm" });
        const url = URL.createObjectURL(blob);
        const a = document.createElement("a");
        a.href = url;
        a.download = "razum-app.wasm";
        a.click();
        URL.revokeObjectURL(url);
      });
    }

    editor.value = samples.hello || "";
    syncHighlight();
    runCurrent();
  });
})();
