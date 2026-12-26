# Razum

Razum is a fast, zero-GC compiled programming language with Go-like syntax, automatic memory safety, and sub-10 ms compile times. It ships with its own assembler/linker (Rasm) and cross-compiles out of the box to 30 targets: Windows (`x64`/`386`/`ARM64`), Linux (`x64`/`ARM64`/`RISC-V64`/`Loong64`/`s390x`), 17 32-bit Linux architectures (including `riscv32` and `loong32`), 4 Android ABIs, and `wasip1-wasm`.

[Live Docs](https://razum-beta.vercel.app) · [Download](https://github.com/umbx-dot/Razum/releases/latest) · [Install](docs/install.md) · [Learn](docs/tutorial.md) · [Documentation](docs/README.md)

## Quick start

Save this as `hello.rz`:

```razum
import (
    "fmt"
    "os"
)

func check(e error) {
    if e != nil {
        panic(e)
    }
}

func greet(name) {
    fmt.Println("Hello, " + name + "!")
}

func main() {
    if len(os.Args) > 1 {
        greet(os.Args[1])
    } else {
        greet("world")
    }
}
```

```sh
rzc hello.rz --run
```

Concurrency and networking feel just like Go, while compiling in milliseconds to tiny standalone binaries with zero garbage collector:

```razum
import (
    "fmt"
    "net"
    "os"
    "time"
)

func check(e error) {
    if e != nil {
        panic(e)
    }
}

func ping(target string) {
    conn, err := net.Dial("udp", target)
    check(err)
    defer conn.Close()
    _, _ = conn.Write(nil)
}

func main() {
    if len(os.Args) < 2 {
        fmt.Println("usage: ping <host:port>")
        os.Exit(1)
    }
    go ping(os.Args[1])
    time.Sleep(50)
}
```

Use `rzc` for single files and `rz` for projects (`rz init` scaffolds a `razum.toml` project; `rz build --platform all` cross-compiles all 30 targets in parallel). Format code with `rz fmt`, list architectures with `rz targets`, and migrate `0.3` projects with `rz --convert-tov4`.

## Build from source

Run `./build.sh` on Linux or `.\build.ps1` on Windows. The tools are built under `build/`.

[Development guide](docs/development.md) · [Project format](docs/projects.md) · [Language reference](docs/language.md) · [MIT license](LICENSE)
