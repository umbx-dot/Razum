# Razum source layout

| Path | Purpose |
|---|---|
| `compiler/rzc/` | Compiler entry point, frontend, checker, optimizer, and lowering |
| `compiler/rz/` | Project manifests, packages, target scheduling, and build state |
| `compiler/rasm/` | x86-64 instruction encoding and executable, object, and library formats |
| `libraries/` | Standard library, including the native archive and HTTPS helpers |
| `installer/` | Windows and Linux installers |
| `editors/vscode/` | VS Code syntax highlighting, diagnostics, and run commands |
| `docs/`, `website/` | Reference, Learn, and Playground |

## Compile a source file

`rzc` loads the source and imports, then tokenizes and parses them. The Razum frontend is under `compiler/rzc/frontend/`. Its parser builds indexed syntax nodes, which the C checker reads through an adapter.

The checker resolves names, types, and lifetimes. After lowering and any requested optimization, Rasm encodes the instructions and writes the native file.

## Build a project

`rz` reads `razum.toml` and the lockfile. It resolves packages, selects targets and profiles, and invokes `rzc` for inputs that changed. It writes outputs and their build records together after a successful compile.

## Build the compiler

The build starts with a checksummed Rasm object in `compiler/rzc/bootstrap/`. That produces a recovery compiler, which builds the current Razum frontend and assembler. The finished compiler builds the project driver.

Alpine builds the same sources against musl. Its package includes the compiler, the native helpers for the same C library, and an `alpine-x64` VS Code extension. The Linux download script selects the package before verifying its checksum. [Linux installation](docs/install.md#linux)

## Verify changes

The public repository builds and checks the installers. The private development repository holds examples, the full Windows and Linux suites, and benchmark sources. [Development guide](docs/development.md#verify-a-change)
