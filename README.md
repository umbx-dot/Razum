# Razum

Razum is a C-like programming language for Windows x86-64 and Linux (x86-64, ARM64, RISC-V64, and 15 32-bit Linux targets).

[Download](https://github.com/umbx-dot/Razum/releases/latest) · [Install](docs/install.md) · [Learn](docs/tutorial.md) · [Documentation](docs/README.md)

## Run a program

Save this as `hello.rz`.

```c
import stdio

local main() {
    print("Hello, world!")
}
```

```sh
rzc hello.rz --run
```

Use `rzc` for one source file and `rz` for projects with a `razum.toml` manifest. The compiler includes Rasm for assembling and writing native executables and libraries.

## Build from source

Run `./build.sh` on Linux or `.\build.ps1` on Windows. The tools are built under `build/`.

[Development guide](docs/development.md) · [Project format](docs/projects.md) · [MIT license](LICENSE)
