# Razum

Razum is an ultra-fast, zero-GC compiled programming language with Go-like syntax, struct value returns, structural interfaces, tagged unions with exhaustive `match`, monomorphized generics, automatic RAII memory safety, static data-race checking, a built-in formal verifier, built-in `rzc lsp`, and sub-10 ms compile times. It ships with its own self-hosted assembler and linker (Rasm) and cross-compiles out of the box to 60 targets with zero external linkers: Linux, Windows, macOS, iOS, watchOS, tvOS, visionOS, Android, FreeBSD, OpenBSD, NetBSD, UEFI, and WebAssembly (`wasip1-wasm`, `wasip2-wasm`, `wasm64`).

[Live Docs](https://razum-beta.vercel.app) · [Try in Browser](https://razum-beta.vercel.app/try/) · [Download](https://github.com/umbx-dot/Razum/releases/latest) · [Install](docs/install.md) · [Learn](docs/tutorial.md) · [Documentation](docs/README.md)

## Why Razum

- **Ultra-fast native binaries & sub-10 ms compiles**: Beats or rivals Rust, GCC 16, and Go 1.27 across compute, I/O, and hardware-accelerated crypto (Sieve 10M in 9.71 ms / 1.7 KB binary, File I/O 64 MiB in 25.55 ms, SHA-256 64 MiB in 31.49 ms), with cross-module AST inlining, constant/copy propagation, Poletto-Sarkar linear-scan register allocation (3.34x speedup on multi-module workloads), and verified bounds-check elision under `-O`.
- **Zero-GC M:N coroutines & `go scope` data-race safety**: `go fn(...)` runs on a work-stealing M:N coroutine scheduler with an integrated epoll/IOCP netpoller (`go thread fn(...)` spawns a dedicated OS thread). `go scope { ... }` enforces compile-time aliasing XOR mutability across siblings, call graphs, and callbacks with zero lifetime annotations.
- **Built-in formal verification (no external solver)**: Write plain-Razum `requires` and `ensures` contracts and run `rzc verify file.rz` (or `rzc --verify` / `rz build --verify` / `verify = true` in `razum.toml`) to mathematically prove contracts, bounds, div-by-zero, and overflow in sub-millisecond time or get concrete counterexamples. Under `-O`, proved bounds automatically elide runtime array checks.
- **Expressive zero-cost type system**: Return structs by value (with named literals like `Point{x: 3, y: 4}`), define structural Go-style `interface` types with embedding & `x.(T)` type assertions, build tagged unions (`type Option[T] enum { None, Some(T) }`) with compile-time exhaustive `match`, plus monomorphized generics, capturing closures, `?` + `defer`, `select`, and generic `collections` (`Vec[T]`, `HashMap[K, V]`, `Set[T]`, `Chan[T]`).
- **60 built-in targets, zero dependencies**: Static ELF64/ELF32, PE32/PE32+, signed Mach-O (macOS/iOS/watchOS/tvOS/visionOS), FreeBSD/OpenBSD/NetBSD, UEFI, pure-PIC `.so`/`.dll`, Android, and WASI WebAssembly (`wasip1`/`wasip2`/`wasm64`) emitted directly by `rzc` + `rasm`.

## Quick start

Save this as `hello.rz`:

```razum
import (
    "fmt"
    "os"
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
    if len(os.Args) > 1 {
        fmt.Println("Hello,", os.Args[1], "->", table[idx])
    } else {
        fmt.Println("Hello, Razum! ->", table[idx])
    }
}
```

```sh
rzc hello.rz --verify -O --run
```

## Concurrency & structured safety

`go` spawns M:N coroutines and `go scope` joins them deterministically while proving data-race freedom at compile time:

```razum
import (
    "fmt"
)

func worker(dst *int, v int) {
    *dst = v * v
}

func main() {
    var out [4]int = {0, 0, 0, 0}
    go scope {
        for i := 0; i < 4; i++ {
            go worker(&out[i], i + 2)
        }
    }
    fmt.Println(out[0], out[1], out[2], out[3])
}
```

Use `rzc` for single files and `rz` for projects (`rz init` scaffolds a `razum.toml` project; `rz build --platform all` cross-compiles all 30 targets in parallel; set `verify = true` in `razum.toml` to verify every build automatically). Format code with `rz fmt`, inspect stdlib APIs with `rz doc <pkg>`, list targets with `rz targets`, and migrate `0.3` projects with `rz --convert-tov4`.

## Build from source

Run `./build.sh` on Linux or `.\build.ps1` on Windows. The tools are built under `build/`.

[Development guide](docs/development.md) · [Project format](docs/projects.md) · [Language reference](docs/language.md) · [MIT license](LICENSE)
