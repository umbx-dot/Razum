(function () {
  const ABORT = Symbol("RZC_ABORT");
  const WASM_URL = "/wasm/rzc.wasm?v=0.4.3";
  let modulePromise = null;

  async function loadModule() {
    if (!modulePromise) {
      modulePromise = (async function () {
        const resp = await fetch(WASM_URL, { cache: "no-cache" });
        if (!resp.ok) throw new Error("Failed to fetch " + WASM_URL + " (" + resp.status + ")");
        const bytes = await resp.arrayBuffer();
        return WebAssembly.compile(bytes);
      })().catch(function (err) {
        modulePromise = null;
        throw err;
      });
    }
    return modulePromise;
  }

  async function newCompilerExports() {
    const mod = await loadModule();
    const inst = await WebAssembly.instantiate(mod, {
      env: {
        rzc_js_abort: function () {
          throw ABORT;
        }
      }
    });
    return inst.exports;
  }

  function writeSource(ex, source) {
    const enc = new TextEncoder();
    ex.rzc_wasm_reset();
    const encoded = enc.encode(source);
    const ptr = ex.rzc_wasm_alloc(encoded.length);
    const mem = new Uint8Array(ex.memory.buffer);
    mem.set(encoded, ptr);
    mem[ptr + encoded.length] = 0;
    return { ptr: ptr, len: encoded.length };
  }

  function readSlice(ex, ptr, len) {
    const mem = new Uint8Array(ex.memory.buffer);
    if (len <= 0 || ptr <= 0 || ptr + len > mem.length) return new Uint8Array(0);
    return mem.subarray(ptr, ptr + len);
  }

  function fmtMs(ms) {
    if (ms < 0.05) return "< 1 ms";
    return ms.toFixed(1) + " ms";
  }

  async function compileAndRun(source, args) {
    const t0 = performance.now();
    const ex = await newCompilerExports();
    const dec = new TextDecoder();
    const src = writeSource(ex, source);

    let status = 1;
    try {
      status = ex.rzc_wasm_compile(src.ptr, src.len);
    } catch (e) {
      if (e !== ABORT) throw e;
      status = 1;
    }
    const compileMs = performance.now() - t0;
    const diag = dec.decode(readSlice(ex, ex.rzc_wasm_diag_ptr(), ex.rzc_wasm_diag_len()));

    if (status !== 0) {
      return {
        ok: false,
        compileMs: compileMs,
        runMs: 0,
        wasmBytes: null,
        stdout: "",
        stderr: "",
        diag: diag,
        exitCode: 1
      };
    }

    const wasmBytes = readSlice(ex, ex.rzc_wasm_output_ptr(), ex.rzc_wasm_output_len()).slice();
    if (wasmBytes.length < 8) {
      return {
        ok: false,
        compileMs: compileMs,
        runMs: 0,
        wasmBytes: null,
        stdout: "",
        stderr: "",
        diag: diag || "Compiler emitted empty WebAssembly module.",
        exitCode: 1
      };
    }

    const argv = ["app.wasm"].concat(args || []);
    const wasi = window.createWasiShim(argv);
    const r0 = performance.now();
    const mod = await WebAssembly.instantiate(wasmBytes, wasi.imports);
    wasi.setMemory(mod.instance.exports.memory);
    if (typeof mod.instance.exports._start !== "function") {
      return {
        ok: false,
        compileMs: compileMs,
        runMs: 0,
        wasmBytes: wasmBytes,
        stdout: "",
        stderr: "",
        diag: "No main() entry point found in program.",
        exitCode: 1
      };
    }
    try {
      mod.instance.exports._start();
    } catch (e) {
      if (e !== wasi.EXIT) throw e;
    }
    const runMs = performance.now() - r0;
    const res = wasi.result();
    return {
      ok: true,
      compileMs: compileMs,
      runMs: runMs,
      wasmBytes: wasmBytes,
      stdout: res.stdout,
      stderr: res.stderr,
      diag: diag,
      exitCode: res.exitCode
    };
  }

  async function verifySource(source) {
    const t0 = performance.now();
    const ex = await newCompilerExports();
    const dec = new TextDecoder();
    const src = writeSource(ex, source);
    let status = 2;
    try {
      status = ex.rzc_wasm_verify(src.ptr, src.len);
    } catch (e) {
      if (e !== ABORT) throw e;
      status = 2;
    }
    const verifyMs = performance.now() - t0;
    const diag = dec.decode(readSlice(ex, ex.rzc_wasm_diag_ptr(), ex.rzc_wasm_diag_len()));
    const report = dec.decode(readSlice(ex, ex.rzc_wasm_output_ptr(), ex.rzc_wasm_output_len()));
    return {
      ok: status === 0,
      status: status,
      verifyMs: verifyMs,
      report: report,
      diag: diag
    };
  }

  async function formatSource(source) {
    const ex = await newCompilerExports();
    const dec = new TextDecoder();
    const src = writeSource(ex, source);
    let status = 1;
    try {
      status = ex.rzc_wasm_fmt(src.ptr, src.len);
    } catch (e) {
      if (e !== ABORT) throw e;
      return source;
    }
    if (status !== 0) return source;
    return dec.decode(readSlice(ex, ex.rzc_wasm_output_ptr(), ex.rzc_wasm_output_len()));
  }

  window.RazumWasm = {
    compileAndRun: compileAndRun,
    verifySource: verifySource,
    formatSource: formatSource,
    fmtMs: fmtMs
  };
})();
