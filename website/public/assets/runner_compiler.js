(function () {
  const ABORT = Symbol("RZC_ABORT");
  let modulePromise = null;

  async function loadModule() {
    if (!modulePromise) {
      modulePromise = (async function () {
        const resp = await fetch("/wasm/rzc.wasm");
        if (!resp.ok) throw new Error("Failed to fetch /wasm/rzc.wasm (" + resp.status + ")");
        const bytes = await resp.arrayBuffer();
        return WebAssembly.compile(bytes);
      })();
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
    const m2 = new Uint8Array(ex.memory.buffer);
    const diagPtr = ex.rzc_wasm_diag_ptr();
    const diagLen = ex.rzc_wasm_diag_len();
    const diag = dec.decode(m2.subarray(diagPtr, diagPtr + diagLen));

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

    const outPtr = ex.rzc_wasm_output_ptr();
    const outLen = ex.rzc_wasm_output_len();
    const wasmBytes = new Uint8Array(m2.subarray(outPtr, outPtr + outLen)).slice();

    const argv = ["app.wasm"].concat(args || []);
    const wasi = window.createWasiShim(argv);
    const r0 = performance.now();
    const mod = await WebAssembly.instantiate(wasmBytes, wasi.imports);
    wasi.setMemory(mod.instance.exports.memory);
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
    const m2 = new Uint8Array(ex.memory.buffer);
    const outPtr = ex.rzc_wasm_output_ptr();
    const outLen = ex.rzc_wasm_output_len();
    return dec.decode(m2.subarray(outPtr, outPtr + outLen));
  }

  window.RazumWasm = {
    compileAndRun: compileAndRun,
    formatSource: formatSource,
    fmtMs: fmtMs
  };
})();
