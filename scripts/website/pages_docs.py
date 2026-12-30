from .layout import code_block, esc, gh_link, table_html, wiki_page, write_page
from .stdlib_meta import STDLIB_META


def build_docs_hub(packages):
    rows = []
    for pkg, summary in STDLIB_META:
        syms = packages[pkg]
        rows.append([
            f'<a href="/docs/stdlib/{pkg}/"><code>{pkg}</code></a>',
            f"{len(syms)}",
            esc(summary),
        ])
    content = f"""
<h1>Documentation</h1>
<p class="lead">Language reference, compiler and linker architecture, and per-symbol standard library documentation.</p>

<h2>Guides &amp; Reference</h2>
{table_html(
    ["Page", "Topics"],
    [
        ['<a href="/docs/cookbook/">Cookbook &amp; Recipes</a>', "Copy-pasteable examples for files, strings, error checking, channels, TCP/UDP servers, epoll, HTTP, JSON, and SHA-256"],
        ['<a href="/get-started/">Get Started</a>', "Installation, <code>rz init</code>, building, formatting, cross-compiling, and migrating from 0.3"],
        ['<a href="/docs/language/">Language Reference</a>', "Imports, scalar and composite types, functions, multi-return errors, control flow, ownership, nil safety, <code>go</code> concurrency, warnings, and C FFI"],
        ['<a href="/download/">Download</a>', "Prebuilt releases, CMake bootstrap, VS Code extension, and <code>rzc.wasm</code>"],
        ['<a href="/try/">Try Razum</a>', "Client-side WebAssembly compiler and runner"],
    ],
)}

<h2>Compiler &amp; Toolchain Architecture</h2>
{table_html(
    ["Component", "Summary", "Source"],
    [
        ['<a href="/docs/internals/rzc/">rzc Compiler</a>', "Self-hosted frontend, demand-driven checking, nil/ownership analysis, warnings, DCE", gh_link("compiler/rzc", "compiler/rzc/", tree=True)],
        ['<a href="/docs/internals/rz/">rz Build Driver</a>', "Zero-dependency TOML manifests, incremental receipts, 1,024-worker parallel DAG", gh_link("compiler/rz", "compiler/rz/", tree=True)],
        ['<a href="/docs/internals/rasm/">rasm &amp; Target Arches</a>', "Native ELF64/ELF32, PE32/PE32+, signed Mach-O, UEFI, pure-PIC .so/.dll, WASI p1/p2/wasm64, and all 60 target architectures", gh_link("compiler/rasm", "compiler/rasm/", tree=True)],
        ['<a href="/docs/internals/optimizer/">Optimizer &amp; Benchmarks</a>', "Register allocation, x86-64 peephole passes, Zen 3 SIMD/crypto lowering, benchmark methodology and data", gh_link("compiler/rzc/codegen/peephole_x64.c", "peephole_x64.c")],
    ],
)}

<h2>Standard Library</h2>
{table_html(["Package", "Symbols", "Description"], rows)}
"""
    write_page("docs/index.html", wiki_page("Documentation", "/docs/", [("Docs", None)], content))


def build_language_guide():
    content = f"""
<h1>Language Reference</h1>
<p class="lead">Core syntax, type system, struct value returns, interfaces, tagged unions &amp; exhaustive <code>match</code>, generics, closures, <code>?</code> error propagation, memory model, concurrency, formal verification, and native C FFI in Razum 0.6.</p>

<div class="toc-box">
  <p class="toc-title">Contents</p>
  <ul>
    <li><a href="#imports">Imports</a></li>
    <li><a href="#types">Variables and types</a></li>
    <li><a href="#functions">Functions, struct value returns, multi-return, and <code>?</code></a></li>
    <li><a href="#interfaces">Interfaces and type assertions</a></li>
    <li><a href="#tagged-unions">Tagged unions and exhaustive <code>match</code></a></li>
    <li><a href="#generics">Generics and closures</a></li>
    <li><a href="#control">Control flow</a></li>
    <li><a href="#memory">Ownership and nil safety</a></li>
    <li><a href="#concurrency">Concurrency (go)</a></li>
    <li><a href="#verify">Formal verification (requires / ensures)</a></li>
    <li><a href="#testing">Built-in unit testing (rzc test / rz test)</a></li>
    <li><a href="#warnings">Warnings and dead-code stripping</a></li>
    <li><a href="#ffi">Inline assembly and Dynamic C FFI</a></li>
  </ul>
</div>

<h2 id="imports">Imports</h2>
<p>Every standard library or local module dependency is declared in an explicit <code>import ( ... )</code> block. Both quoted and unquoted forms are accepted. Unused imports are stripped to 0 bytes and emit a warning.</p>
{code_block('''import (
    "stdio"
    "os"
    "net"
)''', "razum")}

<h2 id="types">Variables and types</h2>
<p>Use <code>:=</code> for inferred local variables, <code>var name Type</code> for explicit declarations, and <code>const</code> for compile-time constants.</p>
{table_html(
    ["Type", "Representation", "Notes"],
    [
        ["<code>int</code> / <code>i64</code>", "64-bit signed integer", "Default integer type"],
        ["<code>i8</code>, <code>i16</code>, <code>i32</code>", "8, 16, 32-bit signed integer", "Fixed-width signed integers"],
        ["<code>u8</code> / <code>byte</code>, <code>u16</code>, <code>u32</code>, <code>u64</code>", "8 to 64-bit unsigned integer", "Fixed-width unsigned integers"],
        ["<code>float</code> / <code>f64</code>, <code>f32</code>", "64-bit / 32-bit IEEE-754", "Hardware floating point"],
        ["<code>bool</code>, <code>char</code>, <code>string</code>", "1 B / 1 B / C-string pointer", "Character literals use double quotes (e.g. <code>\"A\"</code>)"],
        ["<code>error</code>", "Nullable string", "<code>nil</code> indicates success"],
        ["<code>*T</code>, <code>?*T</code>", "Pointer / nullable pointer", "<code>?*T</code> requires a nil check before dereference"],
        ["<code>[N]T</code>, <code>[]T</code>", "Fixed array / slice", "Slice is a fat pointer <code>(ptr, len)</code>"],
    ],
)}

<h2 id="functions">Functions, struct value returns, multi-return, and <code>?</code></h2>
<p>Functions and methods can return plain structs and generic structs directly by value across all 60 targets (including WebAssembly), construct structs inline with positional or named fields (<code>Point&#123;x: 3, y: 4&#125;</code>), and return multiple values. Postfix <code>?</code> automatically runs active <code>defer</code> statements in LIFO order before propagating an error.</p>
{code_block('''type Vec2 struct {
    x float
    y float
}

func MakeVec(x float, y float) Vec2 {
    return Vec2{x: x, y: y}
}

func (v Vec2) Add(o Vec2) Vec2 {
    return Vec2{x: v.x + o.x, y: v.y + o.y}
}

func load_count(path string) (int, error) {
    text := os.ReadFile(path)?
    return len(text), nil
}''', "razum")}
<p>Leaving a returned binding unused triggers a compiler warning describing what the compiler stripped or discarded; use <code>_</code> to discard intentionally.</p>

<h2 id="interfaces">Interfaces and type assertions</h2>
<p>Razum interfaces use Go-style structural satisfaction: any struct implementing the required methods satisfies an interface automatically with zero boilerplate. Interfaces support embedding, sub-interface conversion, <code>nil</code> checks, multi-return and struct-returning methods, and checked or unchecked type assertions (<code>x.(T)</code>).</p>
{code_block('''type Shape2D interface {
    Area() i64
}

type NamedShape interface {
    Shape2D
    Label() string
}

type Square struct {
    side i64
    tag string
}

func (s *Square) Area() i64 { return s.side * s.side }
func (s *Square) Label() string { return s.tag }

func inspect(s Shape2D) {
    if s == nil {
        return
    }
    print("area:", s.Area())
    if sq, ok := s.(*Square); ok {
        print("square side:", sq.side)
    }
}''', "razum")}

<h2 id="tagged-unions">Tagged unions and exhaustive <code>match</code></h2>
<p>Enums can attach typed data payloads to variants and accept generic type parameters such as <code>Option[T]</code> or <code>Result[T, E]</code>. The <code>match</code> statement destructures payloads and verifies exhaustiveness at compile time for both tagged unions and plain enums (unless a <code>default:</code> or <code>case _:</code> wildcard arm is present).</p>
{code_block('''type Packet enum {
    Ping
    Code(i64)
    Pair(i64, string)
}

type Option[T] enum {
    None
    Some(T)
}

func describe(p Packet) i64 {
    match p {
    case Ping:
        return 0
    case Code(c):
        return c
    case Packet.Pair(id, _):
        return id
    }
}''', "razum")}

<h2 id="generics">Generics and closures</h2>
<p>Razum supports zero-cost monomorphized generic structs, generic struct methods, generic functions (with both inferred and explicit <code>[T]</code> type arguments), and inline/capturing closures including <code>go func() &#123; ... &#125;()</code>:</p>
{code_block('''type Box[T] struct {
    value T
}

func (b Box[T]) Get() T {
    return b.value
}

func Identity[T](x T) T {
    return x
}

func demo() {
    b := Box[int]{42}
    offset := 8
    add := func(x int) int {
        return x + offset
    }
    print(add(b.Get()), Identity("ok"))
}''', "razum")}

<h2 id="control">Control flow</h2>
<p>Razum uses a single <code>for</code> keyword for C-style, while-style, infinite, and <code>range</code> loops, along with <code>if</code>/<code>else</code>, <code>switch</code>, and <code>defer</code>.</p>
{code_block('''for i := 0; i < 10; i++ {
    fmt.Println(i)
}

for active {
    tick()
}

for i, arg := range os.Args {
    fmt.Println(i, arg)
}

defer conn.Close()''', "razum")}

<h2 id="memory">Ownership and nil safety</h2>
<ul>
  <li><strong>Automatic RAII ownership:</strong> Heap allocations and owning records are released deterministically at scope exit without a garbage collector or manual borrow annotations.</li>
  <li><strong>Aliasing vs cloning:</strong> <code>b := a</code> creates a non-owning alias valid inside scope; call <code>clone(a)</code> when an independent copy must escape.</li>
  <li><strong>Nil safety:</strong> Dereferencing nullable pointers without checking against <code>nil</code> is rejected at compile time.</li>
</ul>

<h2 id="concurrency">Concurrency (<code>go</code>, <code>go scope</code>, and <code>go thread</code>)</h2>
<p>Prefix any function call, method call, or inline closure with <code>go</code> to launch a lightweight M:N coroutine scheduled across all CPU cores by Razum's zero-GC work-stealing runtime (with demand-paged virtual stacks, an integrated <code>epoll</code>/<code>WSAPoll</code> netpoller for <code>net.Listen</code>/<code>Accept</code>/<code>Read</code>/<code>Write</code>, an O(log N) timer heap for <code>time.Sleep</code>, and cooperative parking on <code>Channel</code> and <code>WaitGroup</code>). Use <code>go scope &#123; ... &#125;</code> for structured concurrency that automatically joins every spawned task on scope exit (including early <code>return</code>, <code>break</code>, or <code>continue</code>) without importing <code>threads</code>. Use <code>go thread</code> when you explicitly want a dedicated 1:1 OS thread. Programs that do not use <code>go</code> pay 0 bytes of runtime overhead.</p>
<ul>
  <li><strong>Static escape safety:</strong> Detached <code>go</code> rejects passing references to stack locals, fixed arrays, local sub-slices, stack structs, or capturing owned strings/slices that may be freed before the coroutine finishes.</li>
  <li><strong>Zero-lifetime scoped borrowing:</strong> Inside <code>go scope &#123; ... &#125;</code>, outer locals and owned values can be borrowed with zero copies. The compiler statically enforces aliasing XOR mutability across child coroutines (including transitive helper calls and loop-spawned tasks) and the parent thread.</li>
  <li><strong>Whole-program global race checking:</strong> Unsynchronized plain writes or read-write races on shared non-const user globals across <code>go</code>-reachable functions are rejected at compile time; use <code>atomic_*</code> operations or <code>Mutex</code>.</li>
</ul>
{code_block('''import (
    "fmt"
)

func compute(in *int, out *int) {
    *out = *in * 2
}

func main() {
    base := 21
    a := 0
    b := 0
    go scope {
        go compute(&base, &a)
        go compute(&base, &b)
    }
    fmt.Println(a + b)
}''', "razum")}

<h2 id="verify">Formal verification (<code>requires</code>, <code>ensures</code>, and <code>rzc verify</code>)</h2>
<p>Annotate functions with contextual <code>requires</code> preconditions and <code>ensures</code> postconditions (where <code>result</code> refers to the return value), then run <code>rzc verify file.rz</code> (or <code>rz verify --json</code> for structured AI-agent output). You can also verify automatically before compiling with <code>rzc file.rz --verify</code>, <code>rz build --verify</code> (or <code>--no-verify</code> to override), or by setting <code>verify = true</code> under <code>[project]</code>, <code>[profile.release]</code>, or <code>[[target]]</code> in <code>razum.toml</code>. Razum's built-in interval + Difference Bound Matrix (DBM) prover requires zero external solvers and checks contracts, division by zero, array/slice bounds, and integer overflow across all paths, reporting concrete counterexamples whenever a property is disproved. Normal builds type-check contracts and strip them to 0 bytes with zero runtime overhead.</p>
{code_block('''func clamp(x int, lo int, hi int) int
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
}''', "razum")}

<h2 id="testing">Built-in unit testing (<code>rzc test</code>, <code>rz test</code>, and <code>razum.toml</code>)</h2>
<p>Write <code>func test_*()</code> functions directly inside your source files alongside normal code (or in dedicated <code>*_test.rz</code> files). Normal builds automatically strip unused <code>test_*</code> functions to 0 bytes with zero warnings. Run tests standalone with <code>rzc test file.rz</code> or <code>rz test</code>, gate builds with <code>rzc file.rz --test</code> or <code>rz build --test</code> (override with <code>--no-test</code>), or set <code>test = true</code> in <code>razum.toml</code> under <code>[project]</code>, <code>[profile.*]</code>, or <code>[[target]]</code>.</p>
{code_block('''import (
    "testing"
)

func add(a int, b int) int {
    return a + b
}

func test_add() {
    testing.EqualInt(add(2, 3), 5, "2 + 3")
    testing.Assert(add(-1, 1) == 0, "inverse")
}''', "razum")}

<h2 id="warnings">Warnings and dead-code stripping</h2>
<ul>
  <li>Unused multi-return bindings: keeps the call for remaining values, strips or discards unused bindings, and warns.</li>
  <li>Unused local variables, private functions, private globals, and unused imports: stripped to 0 bytes with a warning.</li>
  <li>Unreachable statements after <code>return</code>, <code>break</code>, or <code>continue</code>: stripped with a warning.</li>
  <li>Self-assignments (<code>x = x</code>): stripped with a warning. Non-float self-comparisons (<code>x == x</code>): flagged with a warning.</li>
</ul>

<h2 id="ffi">Inline assembly and C FFI</h2>
<p>Use <code>extern</code> to import C/OS functions, <code>export func</code> to export C-ABI functions into <code>.o</code>, <code>.so</code>, <code>.dll</code>, or <code>.wasm</code> outputs (with generated C headers), and <code>asm &#123; ... &#125;</code> for inline assembly.</p>
"""
    write_page("docs/language/index.html", wiki_page("Language Reference", "/docs/language/", [("Docs", "/docs/"), ("Language Reference", None)], content))
