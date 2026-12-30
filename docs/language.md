# Razum 0.4 Language Reference

Razum is a statically typed, zero-GC compiled systems language with Go-like syntax, automatic memory ownership, compile-time nil safety, and direct native code generation across 19 targets.

## A first program

```razum
import (
    "fmt"
)

func main() {
    fmt.Println("Hello, world!")
}
```

Compile and run with `rzc hello.rz --run`. Every Razum executable starts in `func main()` (or `func main() int`, or `func main(args []string)`). Command-line arguments are also available anywhere via `os.Args` after importing `"os"`.

## Source files and comments

Source files use UTF-8 and end in `.rz`. Statements end automatically at newlines (semicolons are optional, as in Go). Line comments start with `//` and block comments use `/* ... */`.

## Modules and imports

All imports MUST use parentheses `import ( ... )`, even for a single import. Both quoted and unquoted paths are accepted (`/` and `.` separators are equivalent inside quoted paths):

```razum
import (
    "fmt"
    "net"
    "os"
    "time"
)
```

```razum
import (
    stdio
    net.packet
)
```

Explicit imports are always enforced — standard library functions are never silently pulled in without an `import ( ... )` block. Unused functions and globals inside imported libraries are skipped during checking and eliminated by dead-code elimination (importing an unused library adds 0 bytes to the output binary).

Built-in libraries: `archive`, `array`, `crypt`, `filesystem`, `fmt`, `gui`, `http`, `json`, `linux` (Linux targets), `math`, `net`, `os`, `process`, `stdio`, `text`, `threads`, `time`, `windows` (Windows target), `winsock` (Windows target).

Local modules are resolved relative to the importing file, then the main file's directory, then any `-I DIRECTORY` flags. A folder acts as a module: importing `"mylib"` loads `mylib.rz` or all `.rz` files in `mylib/` (filtering `linux/` and `windows/` subfolders automatically by target OS).

## Names and keywords

Reserved keywords (23):

```text
asm  break  case  const  continue  default  defer  else  enum  export
extern  false  for  func  go  if  import  nil  return  struct  switch  true  var
```

Predeclared type identifiers (not reserved as keywords):

- Everyday types: `int` (signed 64-bit), `float` (IEEE-754 64-bit), `bool`, `string`, `error`, `byte` (`u8`), `char`, `void`
- Exact-width types: `i8`, `i16`, `i32`, `i64`, `u8`, `u16`, `u32`, `u64`, `f32`, `f64`

Because `error` is a predeclared identifier rather than a keyword (matching Go), it works as a type (`func check(e error)`) while remaining valid as a struct field or module name (`result.error`, `parsing.error`).

## Literals

- **Integers:** `42`, `0xff`, `0x10_000`. Untyped integer literals adapt to the target integer type; inferred locals default to `int` (64-bit, narrowed internally by the optimizer when proven safe).
- **Floating point:** `3.14`, `1e-9` (default `float` / `f64`).
- **Strings:** `"hello\n"`, raw strings `` `raw text` ``, hex escapes `\x1b`, and interpolated strings `f"count = {n}"`.
- **Characters:** `"a"`, `"\n"`, `"\0"` (single-byte string literals automatically coerce to `char` when assigned to `char` or compared with `char`).
- **Booleans & nil:** `true`, `false`, `nil`.
- **Arrays & structs:** `[1, 2, 3]`, `Point{3.0, 4.0}`, `[Point{1, 2}, Point{3, 4}]`, and maps `{"a": 1, "b": 2}`.

## Variables and constants

```razum
x := 10
var count int = 0
var buf [1024]byte
const MaxSize = 4096
const Pi float = 3.141592653589793
```

- `:=` declares and infers a local variable.
- `var name Type` zero-initializes the variable if no initializer is given.
- `const` defines a compile-time constant (top-level or local). Top-level `var` and `const` also support omitted types (`const Max = 64`).

## Errors, `nil`, and `panic`

`error` is a built-in zero-cost nullable error type (`nil` means no error; any non-nil string is the error message). It supports:

```razum
func check(e error) {
    if e != nil {
        panic(e)
    }
}

func divide(a, b int) (int, error) {
    if b == 0 {
        return 0, "division by zero"
    }
    return a / b, nil
}
```

- Compare with `e == nil` and `e != nil`.
- Convert or inspect with `e.Error()` or `error("message")`.
- Call `panic(e)` (or `panic("reason")`) to print `panic: <message>` to stderr and exit with status `2` on all 19 targets. When `panic` is not called, zero bytes are linked.
- `nil` can be passed directly to unsized slice parameters (`[]byte`, `[]char`, etc.) as an empty `(ptr=0, len=0)` slice, e.g. `_, _ = conn.Write(nil)`.

## Automatic memory management and compile-time nil safety

Razum has **no garbage collector**, **no `owned`/`borrow` keywords**, and **no `unsafe { ... }` blocks**.

- Heap strings (from `input()`, `f"..."`, `+`, `clone()`) and slices (`make([]T, n)`) are automatically tracked and freed deterministically at scope exit.
- Passing strings or slices to functions borrows them at zero cost.
- Assigning `b := a` on a heap string/slice keeps `b` as a zero-cost non-owning alias within `a`'s scope (rejecting escape past `a`'s lifetime at compile time); use `clone(a)` when an independent heap copy is needed.
- **Nullable pointers (`?*T`):** A pointer written `*T` is non-nullable by default. Write `?*T` for a pointer that may be `nil`; the compiler requires a flow-sensitive guard (`if p != nil`, `if p == nil { return }`, `p != nil && p.x > 0`, or `p != nil ? p.x : 0`) before dereferencing, indexing, field access, or passing to a `*T` parameter.

## Control flow

### `if` and `else`

No parentheses are required around conditions. An optional init statement may precede the condition:

```razum
if n, err := conn.Read(buf); err != nil {
    panic(err)
} else if n == 0 {
    return
}
```

### `for`

`for` is the sole loop keyword:

```razum
for i := 0; i < 10; i++ { }
for running { }
for { break }
for i := range 10 { }
for i := range(10, 0, -2) { }
for item := range items { }
for i, item := range items { }
for ch := range text { }
for i, arg := range os.Args { }
```

### `switch`

```razum
switch status {
case 200, 201:
    fmt.Println("ok")
case 404:
    fmt.Println("not found")
default:
    fmt.Println("other")
}
```

Cases do not fall through implicitly.

### `defer`

`defer` runs a cleanup statement or block in LIFO order before every `return`, `break`, `continue`, or scope exit:

```razum
conn, err := net.Dial("tcp", "127.0.0.1:8080")
check(err)
defer conn.Close()
```

## Concurrency with `go`

The `go` statement spawns a detached native OS thread (zero goroutine scheduler overhead; thread runtime is only linked when `go` is used):

```razum
go worker(target, 4)

go conn.WriteString("ping")

port := ln.Port()
go func() {
    c, err := ln.Accept()
    if err != nil {
        return
    }
    defer c.Close()
    _, _ = c.WriteString(f"hello from {port}")
}()

for i := range 4 {
    go func(id int) {
        fmt.Println("worker", id)
    }(i)
}
```

- Supports named functions, struct methods, package functions, and inline `go func(...) { ... }(...)` blocks.
- Inline `go func()` blocks automatically capture outer local variables by value into a heap argument packet that is freed *before* the worker body runs (preventing leaks even in infinite worker loops).

## Functions, methods, and multi-return

- **Type-inferred functions:** Omit parameter and/or return types (`func add(a, b) { return a + b }`); the compiler specializes concrete native versions at each call site with zero runtime overhead.
- **Explicit types & grouped parameters:** `func add(a, b int) int { return a + b }`.
- **Multiple return values:** `func swap(a, b int) (int, int) { return b, a }`. Bind with `x, y := swap(1, 2)`, `x, y = swap(x, y)`, or discard with `_` (`conn, _ := net.Dial(...)`, `_, _ = conn.Write(nil)`).
- **Struct methods:** `func (p *Point) scale(k float)` or `func (p Point) norm2() float`. Calling `p.scale(2.0)` automatically takes `&p` when the receiver is `*Point` and auto-dereferences pointers on value receivers.
- **Qualified package calls:** Standard packages expose clean Go-style entry points such as `fmt.Println(...)`, `os.Exit(1)`, `os.Args`, `os.Getenv("KEY")`, `net.Dial("udp", "1.1.1.1:80")`, `net.Listen("tcp", ":8080")`, `http.Get(url)`, `http.HandleFunc("/", h)`, `http.ListenAndServe(":8080", nil)`, and `time.Sleep(100)`.

## Structs, enums, arrays, and slices

```razum
type Point struct {
    x, y float
}

type Color enum {
    Red
    Green
    Blue = 10
}
```

- Fixed arrays `[N]T` carry compile-time length `.length` (and `len(arr)`).
- Slices `[]T` carry runtime `.length` and bounds-checked indexing (`-O` eliminates bounds checks when proven in range).
- Allocate dynamic slices with `make([]T, n)` and raw pointers with `new(T)` / `new(T, n)` / `free(p)`.
- `sizeof(T)` returns the byte size of type `T` at compile time.

## Conversions

Use Go-style type conversions: `i32(x)`, `int(y)`, `float(n)`, `(*byte)(ptr)`, `string(ptr)`.

## `extern`, `export`, and native interop

- `export func add(a, b int) int` exports a C-ABI symbol for `--object`, `--shared`, or `--dll` builds (generating a matching `.h` header automatically).
- `extern "kernel32" func ExitProcess(code u32)` imports a Windows DLL function.

## `asm` blocks

Inline assembly uses Rasm syntax inside `asm { ... }` blocks inside any function, referencing locals/parameters by `.name` (see [assembly.md](assembly.md)).

## Diagnostics and `--symbols`

- Line 1 of every error is `file:line:column: error: message` (with Levenshtein "did you mean '...'?" suggestions for locals, globals, functions, package functions, struct fields, enum members, types, and imports, plus missing-import and `0.3 -> 0.4` hints).
- On interactive terminals (or `RZ_DIAGNOSTICS=rich`), `rzc` prints a colored source snippet with line-number gutter and `^~~~` caret underline. On pipes (such as editor integrations), output remains clean single-line diagnostics.
- `rzc --symbols FILE.rz` prints tab-separated symbol tables (`kind`, `name`, `detail`, `file`, `line`, `column`, `scopeStart`, `scopeEnd`) for hover and go-to-definition.
- `rzc lsp` starts the built-in JSON-RPC Language Server for VS Code and Antigravity.

## Struct Value Returns & Named Literals

Functions and methods can return plain and generic structs directly by value across all 60 targets (including WebAssembly), construct structs inline with positional or named fields (`Point{x: 3, y: 4}`), and combine struct returns with multi-return `(Point, error)` and `?` + `defer`:

```razum
type Point struct {
    x i64
    y i64
}

func MakePoint(x i64, y i64) Point {
    return Point{x: x, y: y}
}

func (p Point) Add(q Point) Point {
    return Point{x: p.x + q.x, y: p.y + q.y}
}
```

## Interfaces & Type Assertions

Razum interfaces use Go-style implicit structural satisfaction. Any struct implementing the required methods satisfies the interface with no explicit `implements` declaration. Interfaces support embedding, sub-interface conversion, `nil` comparisons (`s == nil` / `s != nil`), multi-return and struct-returning methods, and checked or unchecked type assertions (`v, ok := s.(*Circle)` and `v := s.(*Circle)`):

```razum
type Shape2D interface {
    Area() i64
}

type NamedShape interface {
    Shape2D
    Label() string
}
```

## Tagged Unions & Exhaustive `match`

Enums can attach typed payload fields to variants and accept generic type parameters (`Option[T]`, `Result[T, E]`). The `match` statement destructures variant payloads and enforces compile-time exhaustiveness for both tagged unions and plain enums (unless a `default:` or `case _:` arm is present):

```razum
type Option[T] enum {
    None
    Some(T)
}

type Packet enum {
    Ping
    Code(i64)
    Pair(i64, string)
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
}
```
