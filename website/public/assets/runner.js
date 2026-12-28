(function () {
  function initRazumRunner() {
    const wasm = window.RazumWasm;
    if (!wasm) return;
    const compileAndRun = wasm.compileAndRun;
    const verifySource = wasm.verifySource;
    const formatSource = wasm.formatSource;
    const fmtMs = wasm.fmtMs;

    const heroBtn = document.getElementById("hero-run-btn");
    if (heroBtn && !heroBtn.dataset.bound) {
      heroBtn.dataset.bound = "1";
      heroBtn.addEventListener("click", async function () {
        const codeEl = document.getElementById("hero-code");
        const outEl = document.getElementById("hero-output");
        if (!codeEl || !outEl) return;
        heroBtn.disabled = true;
        heroBtn.textContent = "Running...";
        try {
          const r = await compileAndRun(codeEl.textContent || "", ["razum", "wasm"]);
          if (r.ok) {
            outEl.textContent = r.stdout + "\n[compiled in " + fmtMs(r.compileMs) + " | " + r.wasmBytes.length + " B .wasm | ran in " + fmtMs(r.runMs) + "]";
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

    const heroVerifyBtn = document.getElementById("hero-verify-btn");
    if (heroVerifyBtn && !heroVerifyBtn.dataset.bound) {
      heroVerifyBtn.dataset.bound = "1";
      heroVerifyBtn.addEventListener("click", async function () {
        const codeEl = document.getElementById("hero-code");
        const outEl = document.getElementById("hero-output");
        if (!codeEl || !outEl) return;
        heroVerifyBtn.disabled = true;
        heroVerifyBtn.textContent = "Verifying...";
        try {
          const r = await verifySource(codeEl.textContent || "");
          if (r.status === 2) {
            outEl.textContent = r.diag || "Check failed.";
          } else {
            outEl.textContent = (r.report || "No obligations.").trim() + "\n[verified locally in " + fmtMs(r.verifyMs) + "]";
          }
        } catch (err) {
          outEl.textContent = "Error: " + err.message;
        } finally {
          heroVerifyBtn.disabled = false;
          heroVerifyBtn.textContent = "Verify";
        }
      });
    }

    const editor = document.getElementById("runner-editor");
    const highlight = document.getElementById("runner-highlight");
    if (!editor || !highlight || editor.dataset.bound) return;
    editor.dataset.bound = "1";

    const samples = window.RAZUM_SAMPLES || {};
    const presetEl = document.getElementById("runner-preset");
    const argsEl = document.getElementById("runner-args");
    const runBtn = document.getElementById("runner-run");
    const verifyBtn = document.getElementById("runner-verify");
    const fmtBtn = document.getElementById("runner-fmt");
    const dlBtn = document.getElementById("runner-download");
    const outEl = document.getElementById("runner-output");
    const diagEl = document.getElementById("runner-diag");
    const metricsEl = document.getElementById("runner-metrics");
    let lastWasm = null;
    let seq = 0;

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
      const mySeq = ++seq;
      if (runBtn) { runBtn.disabled = true; runBtn.textContent = "Compiling..."; }
      if (verifyBtn) verifyBtn.disabled = true;
      const rawArgs = (argsEl ? argsEl.value : "").trim();
      const args = rawArgs ? rawArgs.split(/\s+/) : [];
      try {
        const r = await compileAndRun(editor.value, args);
        if (mySeq !== seq) return;
        lastWasm = r.wasmBytes;
        if (dlBtn) dlBtn.disabled = !lastWasm;
        if (r.ok) {
          outEl.textContent = (r.stdout || "(no stdout)") + (r.stderr ? "\n[stderr]\n" + r.stderr : "");
          metricsEl.textContent = "Compiled in " + fmtMs(r.compileMs) + " | " + r.wasmBytes.length + " B .wasm | Ran in " + fmtMs(r.runMs) + " | Exit " + r.exitCode;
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
        if (mySeq !== seq) return;
        outEl.textContent = "";
        diagEl.hidden = false;
        diagEl.className = "diag-box is-err";
        diagEl.textContent = "Runtime error: " + err.message;
      } finally {
        if (mySeq === seq) {
          if (runBtn) { runBtn.disabled = false; runBtn.textContent = "Run"; }
          if (verifyBtn) verifyBtn.disabled = false;
        }
      }
    }

    async function verifyCurrent() {
      const mySeq = ++seq;
      if (verifyBtn) { verifyBtn.disabled = true; verifyBtn.textContent = "Verifying..."; }
      if (runBtn) runBtn.disabled = true;
      try {
        const r = await verifySource(editor.value);
        if (mySeq !== seq) return;
        if (r.status === 2) {
          outEl.textContent = "";
          metricsEl.textContent = "Check failed in " + fmtMs(r.verifyMs);
          diagEl.hidden = false;
          diagEl.className = "diag-box is-err";
          diagEl.textContent = (r.diag || "Syntax or type error.").trim();
        } else {
          outEl.textContent = r.report || "No obligations.";
          metricsEl.textContent = (r.ok ? "Verified OK" : "Disproved obligation found") + " in " + fmtMs(r.verifyMs);
          diagEl.hidden = false;
          diagEl.className = r.ok ? "diag-box is-ok" : "diag-box is-err";
          diagEl.textContent = r.ok ? "Formal verifier passed with 0 disproved properties." : "Formal verifier found a counterexample above.";
        }
      } catch (err) {
        if (mySeq !== seq) return;
        outEl.textContent = "";
        diagEl.hidden = false;
        diagEl.className = "diag-box is-err";
        diagEl.textContent = "Verifier error: " + err.message;
      } finally {
        if (mySeq === seq) {
          if (verifyBtn) { verifyBtn.disabled = false; verifyBtn.textContent = "Verify"; }
          if (runBtn) runBtn.disabled = false;
        }
      }
    }

    if (presetEl) {
      presetEl.addEventListener("change", function () {
        if (samples[presetEl.value]) {
          editor.value = samples[presetEl.value];
          syncHighlight();
          if (presetEl.value === "verify") verifyCurrent();
          else runCurrent();
        }
      });
    }
    if (runBtn) runBtn.addEventListener("click", runCurrent);
    if (verifyBtn) verifyBtn.addEventListener("click", verifyCurrent);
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
  }

  window.initRazumRunner = initRazumRunner;
  document.addEventListener("DOMContentLoaded", initRazumRunner);
})();
