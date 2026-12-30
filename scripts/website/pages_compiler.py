from .layout import code_block, gh_link, table_html, wiki_page, write_page


def build_internals_rzc():
    content = f"""
<h1>How <code>rzc</code> Works</h1>
<p class="lead">Two-stage self-hosted compiler written in C17 and Razum.</p>
<p>{gh_link("compiler/rzc", "compiler/rzc/", tree=True)}</p>

<h2>Compilation Pipeline</h2>
<ol>
  <li><strong>Module loading:</strong> Resolves local files and embedded stdlib sources using an FNV-1a deduplication table and a sorted top-folder prefix index in <code>load_program.c</code>.</li>
  <li><strong>Lexing and parsing:</strong> Executed by the self-hosted Razum frontend (<code>native_frontend.o</code>), with a Stage-0 C17 frontend used for bootstrapping and <code>rzc.wasm</code>.</li>
  <li><strong>Demand-driven checking:</strong> Type-checks user code and only checks library functions reachable from user code. Runs nil-safety, reference lifetime, and automatic RAII ownership passes.</li>
  <li><strong>Lowering:</strong> Lowers multi-return bindings, <code>defer</code>, <code>for ... range</code>, <code>f"..."</code> format strings, <code>os.Args</code>, and <code>go</code> spawns.</li>
  <li><strong>Warnings and DCE:</strong> Prunes dead locals, unreachable code, self-assignments, unused private functions, unused globals, and unused library modules.</li>
  <li><strong>Code generation and encoding:</strong> Emits machine code through <code>rasm</code> or direct target emitters.</li>
</ol>

<h2>Source Reference</h2>
{table_html(
    ["Stage", "Role", "Source Files"],
    [
        ["Driver &amp; CLI", "Argument parsing, target dispatch, batch mode", f'{gh_link("compiler/rzc/driver/parse_options.c")} {gh_link("compiler/rzc/driver/compile_source.c")}'],
        ["Module Loader", "FNV-1a dedup, embedded prefix index, os/* aliases", gh_link("compiler/rzc/driver/load_program.c")],
        ["Self-Hosted Frontend", "12,800+ LOC of pure Razum: lexer, parser (generics/closures/<code>?</code>), formatter, v4 migrator, doc tool, IPA solver, linear-scan regalloc, IR &amp; x64 peepholes, formal interval/DBM/relational verifier, nil/ownership/race/escape safety solvers, DCE/CSE/DSE/inlining analysis, struct packer, and type/const-fold rules (byte-identical Stage 2 == Stage 3)", gh_link("compiler/rzc/frontend", "compiler/rzc/frontend/", tree=True)],
        ["Checker &amp; Safety", "Type checking, ownership, nil safety, lifetimes", f'{gh_link("compiler/rzc/checking/check_program.c")} {gh_link("compiler/rzc/checking/check_ownership.c")} {gh_link("compiler/rzc/checking/check_nil_safety.c")}'],
        ["Lowering", "Multi-return, go threads, defer, range loops", f'{gh_link("compiler/rzc/checking/lower_multi_return.c")} {gh_link("compiler/rzc/checking/lower_go.c")}'],
        ["Warnings &amp; DCE", "Dead-local pruning, unused imports/funcs/globals, fixpoint DCE", f'{gh_link("compiler/rzc/checking/prune_unused_locals.c")} {gh_link("compiler/rzc/checking/check_warnings.c")} {gh_link("compiler/rzc/analysis/mark_used_functions.c")}'],
        ["Formatter &amp; Migrator", "<code>rzc --fmt</code> and <code>rzc --migrate-v4</code>", f'{gh_link("compiler/rzc/format/format_source.c")} {gh_link("compiler/rzc/migrate/migrate_v4_source.c")}'],
        ["Diagnostics", "Source snippets, warnings, Levenshtein suggestions", f'{gh_link("compiler/rzc/common/compile_error.c")} {gh_link("compiler/rzc/common/suggest.c")}'],
        ["Wasm Port", "Freestanding libc and browser entry for <code>rzc.wasm</code>", gh_link("compiler/rzc/platform/wasm", "compiler/rzc/platform/wasm/", tree=True)],
    ],
)}
"""
    write_page("docs/internals/rzc/index.html", wiki_page("rzc Compiler", "/docs/internals/rzc/", [("Docs", "/docs/"), ("rzc Compiler", None)], content))


def build_internals_rz():
    content = f"""
<h1>How <code>rz</code> Works</h1>
<p class="lead">Zero-dependency project builder, package manager, formatter, and cross-compile orchestrator written in Razum.</p>
<p>{gh_link("compiler/rz", "compiler/rz/", tree=True)}</p>

<h2>Key Subsystems</h2>
<ul>
  <li><strong>TOML manifest parser:</strong> Parses <code>razum.toml</code> projects, profiles, target definitions, and Git dependencies with UTF-8 validation.</li>
  <li><strong>Incremental receipts:</strong> Records exact input files reported by <code>rzc</code> so unchanged targets skip compilation as <code>Fresh</code>.</li>
  <li><strong>Parallel wave DAG scheduler:</strong> Groups targets into dependency waves and compiles them across up to 1,024 worker processes (defaulting to host CPU core count), using <code>--project-batch-v1</code> when jobs exceed workers.</li>
  <li><strong>64-bit platform bitmasks:</strong> Supports single targets, comma lists, and target groups (<code>all</code>, <code>64bit</code>, <code>linux-all</code>, <code>linux32</code>, <code>windows-all</code>, <code>android-all</code>).</li>
  <li><strong>Terminal UI:</strong> Cached TTY and <code>NO_COLOR</code> detection via <code>SYS_IOCTL</code> (<code>TCGETS</code>) on Linux and <code>GetConsoleMode</code> on Windows, rendering aligned status lines and a live progress bar on interactive terminals.</li>
</ul>

<h2>Source Reference</h2>
{table_html(
    ["Module", "Responsibility", "Source Files"],
    [
        ["Driver &amp; CLI", "Command dispatch, help, <code>rz targets</code>, multi-platform loop", f'{gh_link("compiler/rz/driver.rz")} {gh_link("compiler/rz/cli/options.rz")}'],
        ["Terminal UI", "TTY detection, ANSI styling, live progress bar", f'{gh_link("compiler/rz/base/ui.rz")} {gh_link("compiler/rz/system/linux/rz_system/tty.rz")}'],
        ["TOML Parser", "Manifest document lexer and parser", gh_link("compiler/rz/toml", "compiler/rz/toml/", tree=True)],
        ["Targets &amp; Bitmasks", "Platform definitions, groups, and output naming", f'{gh_link("compiler/rz/base/targets.rz")} {gh_link("compiler/rz/manifest/target.rz")}'],
        ["Build Scheduler", "Dependency waves, parallel process pool, batch emission", f'{gh_link("compiler/rz/targets/schedule.rz")} {gh_link("compiler/rz/targets/jobs.rz")} {gh_link("compiler/rz/targets/build.rz")}'],
        ["Project Tools", "<code>rz init</code>, <code>rz fmt</code>, <code>rz test</code>, <code>rz verify</code>, <code>rz bindgen</code>, <code>rz --convert-tov4</code>", f'{gh_link("compiler/rz/cli/init.rz")} {gh_link("compiler/rz/cli/fmt.rz")} {gh_link("compiler/rz/cli/bindgen.rz")} {gh_link("compiler/rz/bindgen", "compiler/rz/bindgen/", tree=True)}'],
        ["Packages", "Local path &amp; Git dependency fetch, <code>rz add/remove/deps/update</code>, cache, and SHA-256 <code>razum.lock</code>", gh_link("compiler/rz/packages", "compiler/rz/packages/", tree=True)],
    ],
)}

<h2>Example <code>razum.toml</code></h2>
{code_block('''[project]
name = "service"
platforms = ["linux-x64", "linux-arm64", "windows-x64"]

[[target]]
name = "service"
kind = "exe"
source = "src/main.rz"

[profile.release]
optimize = true''', "toml")}
"""
    write_page("docs/internals/rz/index.html", wiki_page("rz Build Driver", "/docs/internals/rz/", [("Docs", "/docs/"), ("rz Build Driver", None)], content))


def build_internals_rasm():
    targets = table_html(
        ["Family", "Targets", "Output Formats", "Source"],
        [
            ["Linux 64-bit (10)", "<code>linux-x64</code>, <code>linux-arm64</code>, <code>linux-riscv64</code>, <code>linux-loong64</code>, <code>linux-s390x</code>, <code>linux-ppc64</code>, <code>linux-ppc64le</code>, <code>linux-mips64</code>, <code>linux-mips64le</code>, <code>linux-sparc64</code>", "Static ELF64 exe, <code>.o</code> object, pure-PIC <code>.so</code> (zero <code>DT_TEXTREL</code>)", f'{gh_link("compiler/rasm", "rasm/", tree=True)} {gh_link("compiler/rzc/codegen/elf64", "elf64/", tree=True)}'],
            ["Linux 32-bit (18)", "<code>linux-i486</code>, <code>linux-i586</code>, <code>linux-i686</code>, <code>linux-armv4l</code>, <code>linux-armv5l</code>, <code>linux-armv6l</code>, <code>linux-armv7l</code>, <code>linux-armv7hf</code> (VFP/NEON), <code>linux-mips</code>, <code>linux-mipsel</code>, <code>linux-powerpc</code>, <code>linux-powerpc-440fp</code>, <code>linux-m68k</code>, <code>linux-sh4</code>, <code>linux-sparc</code>, <code>linux-arc700</code>, <code>linux-riscv32</code>, <code>linux-loong32</code>", "Static ELF32 exe, <code>.o</code> object, pure-PIC <code>.so</code>", gh_link("compiler/rasm/linux32", "rasm/linux32/", tree=True)],
            ["Apple Platforms (13)", "<code>darwin-arm64</code>, <code>darwin-x64</code>, <code>ios-arm64</code>, <code>ios-sim-arm64</code>, <code>ios-sim-x64</code>, <code>tvos-arm64</code>, <code>tvos-sim-arm64</code>, <code>tvos-sim-x64</code>, <code>watchos-arm64</code>, <code>watchos-sim-arm64</code>, <code>watchos-sim-x64</code>, <code>visionos-arm64</code>, <code>visionos-sim-arm64</code>", "Signed Mach-O 64-bit exe, <code>.dylib</code>, Xcode-compatible <code>.xcframework</code>", gh_link("compiler/rzc/codegen/darwin", "codegen/darwin/", tree=True)],
            ["BSD (7)", "<code>freebsd-x64</code>, <code>freebsd-arm64</code>, <code>freebsd-riscv64</code>, <code>openbsd-x64</code>, <code>openbsd-arm64</code>, <code>netbsd-x64</code>, <code>netbsd-arm64</code>", "Dynamic ELF64 exe linked against native <code>libc.so</code>", gh_link("compiler/rzc/codegen/bsd", "codegen/bsd/", tree=True)],
            ["UEFI Firmware (2)", "<code>uefi-x64</code>, <code>uefi-arm64</code>", "Bootable PE32+ EFI applications (<code>IMAGE_SUBSYSTEM_EFI_APPLICATION</code>)", gh_link("compiler/rzc/codegen/uefi", "codegen/uefi/", tree=True)],
            ["Windows (3)", "<code>windows-x64</code>, <code>windows-386</code>, <code>windows-arm64</code>", "PE32 / PE32+ console &amp; GUI <code>.exe</code>, <code>.dll</code> + <code>.def</code> + C <code>.h</code>", f'{gh_link("compiler/rzc/codegen/winarm64", "winarm64/", tree=True)} {gh_link("compiler/rzc/codegen/win32_full", "win32_full/", tree=True)}'],
            ["Android (4)", "<code>android-arm64</code>, <code>android-x64</code>, <code>android-armv7</code>, <code>android-x86</code>", "Bionic PIE exe + pure-PIC JNI <code>.so</code> with <code>DT_SONAME</code>", gh_link("compiler/rzc/codegen/android", "codegen/android/", tree=True)],
            ["WebAssembly (3)", "<code>wasip1-wasm</code>, <code>wasip2-wasm</code> (Component Model + <code>wasi:sockets</code>), <code>wasm64</code> (Memory64)", "WebAssembly 1.0 / Preview 2 / 64-bit <code>.wasm</code>", f'{gh_link("compiler/rzc/codegen/wasm", "codegen/wasm/", tree=True)} {gh_link("compiler/rzc/codegen/wasm_next", "codegen/wasm_next/", tree=True)}'],
        ],
    )
    content = f"""
<h1><code>rasm</code> and Target Architectures</h1>
<p class="lead">Self-hosted assembler, instruction encoder, and binary linker emitting executable, object, and shared library formats for all 60 targets without external linkers.</p>
<p>{gh_link("compiler/rasm", "compiler/rasm/", tree=True)} {gh_link("compiler/rzc/codegen", "compiler/rzc/codegen/", tree=True)}</p>

<h2>Supported Target Matrix (60 Targets)</h2>
{targets}

<h2>CLI Target Listing</h2>
{code_block('''rz targets
rzc --targets''', "bash")}
"""
    write_page("docs/internals/rasm/index.html", wiki_page("rasm & Target Arches", "/docs/internals/rasm/", [("Docs", "/docs/"), ("rasm & Target Arches", None)], content))


def build_internals_optimizer():
    content = f"""
<h1>Optimizer and Benchmarks</h1>
<p class="lead">Compiler optimization passes and benchmark results on Linux x86-64 (AMD Zen 3).</p>

<h2>Optimization Passes</h2>
{table_html(
    ["Pass", "Mechanism", "Source"],
    [
        ["Self-hosted IPA, DSE, LICM &amp; CSE", "Whole-program O(V+E) fixed-point IPA solver in Razum (<code>ipa_summary.rz</code>) drives priority cross-module inlining, multi-level cross-module escape analysis, dead-store elimination, loop-invariant hoisting, and alias-aware CSE (+0.05 ms compile overhead, 3.0x+ runtime speedup).", f'{gh_link("compiler/rzc/frontend/optimizer/ipa_summary.rz")} {gh_link("compiler/rzc/analysis/opt_dse.c")} {gh_link("compiler/rzc/analysis/opt_licm.c")} {gh_link("compiler/rzc/analysis/opt_cse.c")}'],
        ["Cross-arch IR peephole &amp; ARM64 NEON", "Self-hosted IR peephole optimizer (<code>peephole_ir.rz</code>) performs store-to-load forwarding, push/pop folding, and dead-jump cleanup across ARM64, RISC-V64, ARMv7hf, i386, Windows ARM64/386, macOS/iOS, BSD, and UEFI, alongside 128-bit ARM64 NEON memory/pixel vectorization and shift strength reductions across LoongArch64, s390x, PPC64, MIPS64, SPARC64, and WebAssembly.", f'{gh_link("compiler/rzc/frontend/optimizer/peephole_ir.rz")} {gh_link("compiler/rasm/arm64/write_copy_bytes.rz")} {gh_link("scripts/verify_cross_arch_opt.py")}'],
        ["Self-hosted linear-scan regalloc", "Loop-depth-weighted spill-cost-density linear-scan register allocator written in pure Razum (<code>regalloc.rz</code>) keeps hot inner-loop variables in callee-saved registers across messy control flow.", f'{gh_link("compiler/rzc/frontend/optimizer/regalloc.rz")} {gh_link("compiler/rzc/codegen/live_intervals.c")} {gh_link("compiler/rzc/codegen/assign_registers.c")}'],
        ["Verified bounds-check elision", "Uses the built-in DBM/interval prover during <code>-O</code> to eliminate runtime array bounds checks when <code>0 &lt;= i &lt; len</code> is mathematically proved via guards, loops, or verified <code>ensures</code> contracts.", gh_link("compiler/rzc/verify/verify_elide.c")],
        ["x86-64 peephole optimizer", "Removes 64-bit self-moves (preserving 32-bit zero-extension), dead fallthrough jumps, round-trip moves, forwarding hops, <code>cmp r, 0</code> to <code>test r, r</code>, and <code>mov r, 0</code> to <code>xor r32, r32</code> when flags are provably dead.", gh_link("compiler/rzc/codegen/peephole_x64.c")],
        ["Zen 3 SIMD &amp; hardware crypto", "Under <code>-march=znver3</code>, emits inline <code>vsqrtsd</code>, AVX2/FMA inner loops, pairwise double-loop pipelining, VAES/VPCLMULQDQ AES-GCM, and SHA-NI blocks.", f'{gh_link("compiler/rzc/codegen/emit_pairwise_double_loop.c")} {gh_link("libraries/crypt", "libraries/crypt/", tree=True)}'],
        ["Branchless conditional moves", "Lowers eligible conditional updates in tight scalar loops to <code>cmov</code>.", gh_link("compiler/rzc/codegen/emit_statement.c")],
        ["Fixpoint global &amp; local DCE", "Eliminates dead locals, uncalled functions, unused globals, and unused library modules.", f'{gh_link("compiler/rzc/analysis/mark_used_functions.c")} {gh_link("compiler/rzc/checking/prune_unused_locals.c")}'],
        ["Escape-analyzed stack promotion", "Automatically promotes non-escaping local <code>make([]T, N)</code>, <code>new(T)</code>, and slice literals onto the stack frame under <code>-O</code>, eliminating heap allocation and release calls even inside hot loops (4.3x speedup).", gh_link("compiler/rzc/analysis/escape_alloc.c")],
        ["Automatic internal struct packing", "Alignment-sorts internal non-FFI struct layouts (<code>8B -&gt; 4B -&gt; 2B -&gt; 1B</code>) recursively under <code>-O</code> while preserving positional literals and pinning FFI/<code>sizeof</code>/<code>asm</code> structs (up to 50% smaller records, beating GCC <code>-O3</code> on nested record scans).", gh_link("compiler/rzc/analysis/pack_structs.c")],
        ["Lock-free straight-line allocator", "Single-threaded Linux x86-64 binaries automatically link a zero-lock, zero-push fast-path allocator that skips zeroing fresh kernel <code>mmap</code> pages and uses <code>rep stosq</code> on reuse (6 ms vs 27 ms in C/glibc on 1M live allocations).", f'{gh_link("compiler/rzc/codegen/single_thread_alloc.c")} {gh_link("libraries/program/assembly/linux/allocate.asm")}'],
        ["Multi-parameter tail-call optimization", "Converts 1-to-4-parameter scalar/float/pointer tail recursion into O(1)-stack loops under <code>-O</code>.", gh_link("compiler/rzc/codegen/tail_recursion.c")],
        ["Constant-time crypto -O audit", "All secret-path crypto primitives (ML-KEM-768 implicit rejection, X25519, Ed25519, P-256, RSA modexp, AES-GCM GHASH, digest compare) are branchless and verified under <code>-O</code> in CI for zero secret jumps and zero <code>div</code>/<code>idiv</code>.", gh_link("scripts/verify_constant_time.py")],
        ["Symbol-indexed lazy stdlib loader", "Build-time symbol indexing and demand-driven parsing load only referenced stdlib files, cutting cold <code>-O</code> compiles to 1.27 ms for <code>hello</code> and 5.85 ms for <code>http + json</code> (6.4x faster).", f'{gh_link("compiler/rzc/driver/lazy_embedded.c")} {gh_link("compiler/rzc/driver/load_program.c")}'],
    ],
)}

<h2>Benchmark Measurements (Linux x86-64, Zen 3)</h2>
<p>Median wall-clock durations across warm runs. This is the single place benchmarks are tracked; standard library reference pages stay strictly focused on API specifications.</p>
{table_html(
    ["Benchmark", "Razum 0.4", "Rust", "C (GCC 16)", "Go 1.27", "Razum Binary"],
    [
        ["SHA-256 (64 MiB)", "31.49 ms", "n/a", "n/a", "31.72 ms", "16.6 KB"],
        ["AES-GCM (32 MiB)", "6.75 ms", "n/a", "n/a", "6.71 ms", "12.0 KB"],
        ["File I/O (64 MiB)", "25.55 ms", "28.10 ms", "27.90 ms", "36.40 ms", "5.4 KB"],
        ["Sieve (10M)", "9.71 ms", "11.19 ms", "12.13 ms", "16.80 ms", "1.7 KB"],
        ["Channel (500k)", "23.37 ms", "27.04 ms", "n/a", "21.50 ms", "9.1 KB"],
        ["MatMul (512x512)", "20.63 ms", "19.68 ms", "16.06 ms", "44.20 ms", "2.4 KB"],
        ["N-Body (2M)", "69.40 ms", "65.62 ms", "104.52 ms", "118.70 ms", "3.7 KB"],
        ["Sort (2M ints)", "28.79 ms", "28.76 ms", "34.10 ms", "59.40 ms", "5.5 KB"],
    ],
)}
"""
    write_page("docs/internals/optimizer/index.html", wiki_page("Optimizer & Benchmarks", "/docs/internals/optimizer/", [("Docs", "/docs/"), ("Optimizer & Benchmarks", None)], content))
