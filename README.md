# razum

razum is a small, C-like programming language whose compiler, `rzc`, turns `.rz` files into native x86-64 programs for Windows (`.exe`) or Linux (static ELF). The standard x86-64 build uses Rasm, Razum’s built-in encoder for executables, objects and shared libraries. Use `-S` to inspect the generated assembly. [Code generation](docs/codegen.md)

```c
import stdio;

long square(int value) {
    return (long)value * value;
}

int main() {
    for (int i = 1; i <= 3; i++) {
        print(square(i));
    }
    char grade = "A";
    bool passed = square(3) > 5;
    if (passed) {
        print(grade);
    }
    return 0;
}
```

```powershell
.\build\rzc.exe examples\hello.rz --run
```

Razum 0.3.2 adds inferred function results, value loops, formatted output, list and map literals, whole-line input, and simpler checked memory. [Install Razum](docs/install.md)

A hello world is a 1,328-byte `.exe` on Windows and a 728-byte executable on Linux. `rzc` is written in C17. Its standard libraries are written in razum itself, with `asm { }` blocks where they need the machine directly, and are embedded into `rzc.exe`.

On Windows, `rzc --dll` can build a DLL with exported functions, shared data, and a `DllMain` lifecycle hook. It also generates a C and C++ header and an export definition for use by an import-library tool. [DLL guide](docs/language.md#making-a-dll)

The `net` library provides TCP and UDP sockets, name resolution, ICMP and raw IP on Windows and Linux. Linux also supports raw Ethernet frames. [Networking guide](docs/libraries.md#net)

`http` supports verified HTTPS GET requests on Windows and Linux. For Linux source builds, install `libcurl4-openssl-dev` on Debian or Ubuntu, or `libcurl-devel` on Fedora, to enable the client. Linux client programs use the system `libcurl.so.4` and trust store. [HTTPS client guide](docs/libraries.md#https-client)

## Documentation

| Document | Contents |
|---|---|
| [Install Razum](docs/install.md) | Release installers, checksums, verification and source builds |
| [Command-line reference](docs/command-line.md) | Compiler options, project commands, environment variables and exit status |
| [docs/projects.md](docs/projects.md) | `razum.toml`, `rz build`, locked Git packages, profiles and mixed-language builds |
| [docs/tutorial.md](docs/tutorial.md) | Learn razum from zero: 20 lessons with examples, tasks and solutions, from the first program to a window with buttons |
| [docs/language.md](docs/language.md) | The whole language with examples: types, literals, conversions, operators, `if`/`while`/`for`, functions, strings, modules, `asm { }` blocks, errors |
| [docs/libraries.md](docs/libraries.md) | Every library function (`stdio`, `text`, `math`, `filesystem`, `windows`, `gui`), the assembly routines, and how to add a library |
| [docs/gui.md](docs/gui.md) | The immediate-mode GUI model, window modes, client title bars, overlays and the renderer roadmap |
| [docs/cmake.md](docs/cmake.md) | Mixed C/C++/razum projects with CMake: `find_package(Razum)`, `add_razum_library`, `add_razum_executable` |
| [docs/platforms.md](docs/platforms.md) | Windows and Linux: what works where, how the source is split, the Linux runtime |
| [docs/optimizer.md](docs/optimizer.md) | What `rzc -O` does and what it measures |
| [docs/codegen.md](docs/codegen.md) | What each construct becomes in assembly, the stack frame, how library code is linked |
| [ARCHITECTURE.md](ARCHITECTURE.md) | Every source file of the compiler and how the stages connect |
| [KNOWLEDGE.md](KNOWLEDGE.md) | Measurements, gotchas and known limits |

## Build from source

| | Linux (x86-64) | Windows 10/11 (x64) |
|---|---|---|
| Tools | A C17 compiler (GCC or Clang), CMake 3.20+, Ninja or Make | GCC from MSYS2 UCRT64 or MSVC, CMake 3.20+, Ninja |
| Install them | `sudo apt install build-essential cmake ninja-build` (Debian, Ubuntu), `sudo dnf install gcc cmake ninja-build` (Fedora), `sudo pacman -S gcc cmake ninja` (Arch) | `pacman -S mingw-w64-ucrt-x86_64-{gcc,cmake,ninja}` in MSYS2 |
| Build | `./build.sh` | `.\build.ps1` |
| Build and test | `./build.sh --test` | `.\build.ps1 -Test` |
| Install | `./build.sh --installer`, then `./build/razum-setup.sh` (see below), or `./build.sh --install` for the command-line tools | `.\build.ps1 -Install` (the installer below) |
| Then | `rzc examples/hello.rz --run` | `rzc examples\hello.rz --run` |

Both scripts build into `build/` or the directory in `RZ_BUILD`. On x86-64, a fresh checkout uses a checked-in, checksummed encoder object to build a seed under `.bootstrap`. The seed builds the current encoder, lexer, and parser from Razum source without NASM. The resulting compiler builds the project driver. Full test suites still use NASM for legacy comparisons and Git Bash on Windows. [Bootstrap details](docs/codegen.md#built-in-x86-64-backend)

`rzc` defaults to the host target. Pass `--target windows` or `--target linux` to cross-compile. [Platform support](docs/platforms.md) · [Cross-compilation](docs/codegen.md#cross-compilation)

Build a multi-target project with `rz build --manifest examples/project_build/razum.toml --profile release`. The project driver is written in Razum and built with `rzc` on Windows and Linux. The manifest chooses compiler settings and targets. Use `rz add OWNER/REPO` to install a source package and `rz update ALIAS` to upgrade it. `razum.lock` pins each package to its Git commit. [Project guide](docs/projects.md) · [Discord bot package](docs/discord.md)

Use `import archive;` to create ZIP, TAR, TAR.GZ and 7z archives, read RAR files and compress or decompress GZIP. [Archive library](docs/libraries.md#archive)

## Install (Linux)

```sh
curl -fsSL https://raw.githubusercontent.com/umbx-dot/Razum/main/installer/linux/install.sh | sh
```

To build the installer from a checkout:

```sh
./build.sh --installer
./build/razum-setup.sh
```

`razum-setup.sh` is one self-extracting shell script (about 850 KB) that installs razum for the current user, without root:

| Step | What it does |
|---|---|
| Files | `rzc` and `rz` into `~/.local/share/razum/bin`, linked in `~/.local/bin` |
| PATH | If `~/.local/bin` is not on `PATH`, adds one `export PATH=...` line to `~/.profile` |
| CMake | `RazumConfig.cmake` into `~/.local/share/razum/cmake`, where `find_package(Razum)` finds it |
| VS Code | With a Linux `code` command on `PATH`, asks to install the razum extension bundled with Linux `rzc` and `rz`. The installer skips the Windows `code` command seen from WSL. |
| Uninstall | `razum-setup.sh --uninstall` removes exactly what the installation recorded in `~/.local/share/razum/installed` |

Options: `--quiet` (yes to everything), `--prefix FOLDER` (instead of `~/.local`), `--no-vscode`. Building the extension into it needs `zip` and `python3`; without them the installer is built without the extension.

## Install (Windows)

Download [razum-setup.exe](https://github.com/umbx-dot/Razum/releases/latest/download/razum-setup.exe) and open it to choose the setup options. To build it from a checkout:

```powershell
cmake --build build --target razum-setup
```

This builds `build\installer\razum-setup.exe` with `rzc.exe`, `rz.exe`, the VS Code extension and the `.rz` icon. It runs on Windows 10 or 11 without administrator rights.

| Step | What it does |
|---|---|
| Asks to install | Into `%LOCALAPPDATA%\Programs\razum`. The `bin` directory holds `rzc.exe` and `rz.exe`. |
| PATH | Adds `bin\` to your user PATH, so `rzc` works in any new terminal |
| CMake | Puts `RazumConfig.cmake` into `cmake\` and registers it, so `find_package(Razum)` works in any CMake project |
| `.rz` files | Registers the file type `razum.source`: the orange "rz" icon in File Explorer, double-click opens VS Code (Notepad without VS Code). An existing Windows default-app choice takes precedence |
| VS Code | Select the extension checkbox if Visual Studio Code is installed |
| Uninstall | Adds razum to Settings > Apps > Installed apps; uninstalling removes everything above |

Nothing outside your user account changes.

From a terminal, without dialogs:

| Command | Does |
|---|---|
| `razum-setup.exe --quiet` | installs, answering yes to everything, and prints the result; exit code 0 or 1 |
| `razum-setup.exe --quiet --no-vscode` | the same without the VS Code extension |
| `razum-setup.exe --uninstall --quiet` | removes razum |

`razum-setup.exe` is a windowed program, so PowerShell and cmd do not wait for it on their own: run it as `.\razum-setup.exe --quiet | Out-Host` in PowerShell (Git Bash waits by itself).

## Quick start

Build the compiler (Windows, GCC from MSYS2 or MSVC, CMake, Ninja), from Git Bash or PowerShell:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
```

```powershell
cmake --build build
```

Compile and run a program:

```powershell
.\build\rzc.exe examples\tour.rz --run
```

## Command line

```
rzc <file.rz> [-o <file.exe>] [-S] [--asm] [--run] [--check] [--stdin]
```

| Option | Effect |
|---|---|
| `-o <path>` | Set the artifact path. The default uses the source name and the target suffix. |
| `--target <linux|windows>` | Select the x86-64 target. The default is the host. |
| `-S` | Write only the `.asm` file (next to the executable path, or at `-o` itself when it ends in `.asm`) |
| `-O` | Optimize calls, expressions, and loops for portable x86-64 ([docs/optimizer.md](docs/optimizer.md)) |
| `-march=znver3` | Enable optimization and allow Zen 3 instructions |
| `-I <folder>` | Also look for imported modules in this folder, after the importing file's folder and the main file's folder (repeatable) |
| `--gui`, `--console` | Make a window program without a console window, or a console program; wins over `program gui;` in the source |
| `--asm` | Build the executable and keep the `.asm` file next to it |
| `--run` | Run a host-target program after building and exit with its exit code |
| `--check` | Only report errors; write nothing. The editor extension uses this |
| `--dll` | Build a DLL from the functions marked `export`; also writes `<name>.def` and `<name>.h` for C and C++ |
| `--shared` | Build a Windows DLL or Linux `.so` and a C ABI header |
| `--object` | Build Windows `.obj` or Linux `.o` for a native linker and write a C ABI header |
| `--stdin` | Read the source text from standard input. `<file.rz>` still names it, for messages and for finding imported modules |

Rasm reports unsupported assembly forms as build errors. `-S` can still emit a NASM-compatible listing for inspection or external tools.

Exit codes: 0 success, 1 the source has an error (printed as `file:line:column: error: message`), 2 a usage or build problem. With `--run`, the program's own exit code.

An x86-64 source build includes Rasm. It writes Windows PE and COFF and Linux ELF directly. See the [bootstrap and build instructions](docs/codegen.md#built-in-x86-64-backend).

## The language in one screen

| Feature | Example |
|---|---|
| Types | `bool` `char` `byte` `sbyte` `short` `ushort` `int` `uint` `long` `ulong` `float` `double` `string`, and `void` for functions |
| Variables | `int a;` (starts at 0), `double rate = 1.5;`, `char c = "x";`, globals outside functions |
| Inferred locals | `local count = 0;`, `localconst title = "Results";` ([type inference](docs/language.md#inferred-local-declarations)) |
| Checked memory | `owned int *value = new int;`, `borrow int *view = &*value;`, and automatic cleanup ([ownership and borrowing](docs/language.md#owned-values-and-borrows)) |
| Arrays | `int values[10];`, `int primes[] = {2, 3, 5};`, `char name[16] = "razum";`, `grid[2][3]`, `values.length` |
| Structs | `struct Point { int x; int y; }`, `Point p = {3, 4};`, `p.x += 1;`, arrays of structs, structs in structs |
| Constants and enums | `const int SIZE = 16;` (folded into instructions, usable as array sizes and cases), `enum Color { RED, GREEN }`, `Color.RED`, `switch` on enums |
| Function values | `fn(long, long) -> long op = add;`, `op(2, 3)`, callbacks for Windows and C (`EnumWindows`, `CreateThread`, `qsort`) |
| Unicode | Text is UTF-8 everywhere: console output and input, file names, command-line arguments; `to_utf16` for Windows `W` functions |
| Pointers | `int *p = &x;`, `*p = 5;`, `Node *n = new Node;`, `long *a = new long[n];`, `free(a);`, `null`, `sizeof(T)` |
| Functions | `int add(int a, int b) { return a + b; }`, any number of parameters, recursion |
| Entry point | `int main() { ... }` or `int main(string args[])` for the command line; the return value is the process exit code |
| Control flow | `if` / `else if` / `else`, `while`, `do { } while ( );`, `for (init; condition; step)`, `switch` / `case` / `default`, `break`, `continue`, `return` |
| Assignment | `=`, `+=`, `-=`, `*=`, `/=`, `%=`, `a++`, `a--`, `++a`, `--a` |
| Operators | `+ - * / %`, `== != < <= > >=` (give `bool`), `&& \|\| !` (short-circuit), `& \| ^ ~ << >>`, `c ? a : b`, unary `-` |
| Conversions | Widening is automatic (`int` to `long` or `double`); everything else needs a cast: `(int)x`, `(byte)n`, `(float)d` |
| Modules | `import stdio;`, `import math.integer;`, or your own `geometry.rz` / `geometry/` folder |
| Assembly | `asm { mov rax, qword [rsp + .x] }` inside any function |
| Libraries | `stdio` (`print`, `printf`, input, errors, colours), `text` (search, copy, split, case, numbers), `json` (UTF-8 parsing and writing), `time` (monotonic and UTC clocks, UTC formatting), `math` (integer, real, trigonometry, random), `filesystem` (files, paths, folders), `windows` (Windows API), `gui` (windows with buttons, switches, sliders, text fields, panels; light and dark themes), `threads` (OS threads, Go-style channels and `select`, mutexes, wait groups, atomics), `http` (HTTP/1.1 and HTTPS server on I/O completion ports: routes, static files, keep-alive, pipelining, timeouts; TLS 1.3 through SChannel), `process` (run programs with input, time, output and memory limits), `crypt` (MD5/SHA hashes, HMAC, PBKDF2, AES-GCM/CBC/CTR, secure random, tokens, UUIDs, base64/32/16/85, xor, CRC-32, Adler-32) |
| DLLs | `export long add(long a, long b) { ... }` and `rzc lib.rz --dll`: a DLL with a `.def` and a C header |
| CMake | `find_package(Razum)`, `add_razum_library(fastmath fastmath.rz)`, `target_link_libraries(app PRIVATE fastmath)` |
| Windows API | `import windows;` or `extern "user32" int MessageBoxA(long window, string text, string caption, uint type);` for any DLL function |
| Comments | `// line` and `/* block */` |

## Benchmarks

`python benchmarks/run.py -- -O` compares Razum and GCC on six workloads. Add `--compare c --compare cpp --compare rust --cpu znver3` before `--` to include G++ and Rust and target Zen 3 in those compilers. The runner checks outputs and reports median execution times. [Benchmark options](docs/optimizer.md#benchmarks) · [Measurements](KNOWLEDGE.md#compiler-optimization-on-zen-3)

`python benchmarks/run_libraries.py` on Windows and `python3 benchmarks/run_libraries.py` on Linux run representative workloads for every bundled library supported on the host. Use `--rzc PATH` for a nondefault build and `--baseline PATH` to compare a saved compiler from the same platform. Add `--only text` for a focused run or `--zen3` to build both versions for Zen 3. [Library measurements](KNOWLEDGE.md#library-performance)

## Razum website

`website/` is the local site for the Razum language. **Docs** includes installation, command-line and build guides, a [language reference](docs/language.md), and a searchable function index for the [bundled libraries](docs/libraries.md). **Playground** compiles and runs your programs. Choose Default, Optimize (`-O`), or Zen 3 (`-march=znver3`) per saved program. Zen 3 requires a compatible CPU on the machine running the server. **Benchmarks** charts Razum against C, C++ and Rust, and compares library timings on Windows, WSL and native Arch Linux. Expand the full report for target flags and reproduction commands. **Learn** has 33 lessons with checked exercises, step-by-step hints, saved progress, and a guide to all 18 bundled libraries.

```powershell
.\website\start.ps1
```

```bash
./website/start.sh
```

From a source checkout, both launchers first rebuild the `rzc` target with CMake in `build/` or `RZ_BUILD`. They use the resulting compiler for the server and for every Learn or Playground request. Pass `--rzc PATH` on Linux or `-Rzc PATH` in PowerShell to select an installed or alternate compiler. A standalone copy without the source tree uses `rzc` on PATH by default.

The site opens at `http://localhost:8765`. Pass `-Port 9000` (PowerShell) or `--port 9000` (Linux) to change the port. Stop the server with Ctrl+C in the terminal that started it before launching another copy. The server listens on this computer only and checks the origin of Run and Check requests. Each program runs with a 5-second time limit, a 64 KiB output limit, and a 512 MiB memory limit. Docs loads the current reference from `docs/`, and Benchmarks reads the selected measurements from `KNOWLEDGE.md` each time the tab opens. A standalone copy needs that file beside the `docs/` directory to show the results. Use `python website/check_lessons.py 8765` to check the lessons against a running server, `bash tests/test_website.sh` to check the reference and benchmark pages, and `bash tests/test_website_server.sh` to build the server and check its endpoints.

## Editor support (VS Code)

Install the VSIX for your platform. Each package includes `rzc` and `rz`, so Run, project builds, diagnostics and navigation work with the bundled tools. Use **Razum: Run File** or F5 for the active `.rz` file. **Razum: Build Project** finds the nearest `razum.toml` above the active file. Both commands keep their output in a terminal.

The extension highlights Razum and inline Rasm, supports hover and Go to Definition, and includes snippets for inferred functions and `local main()`. Set `razum.compilerPath` to use a different compiler.

Build both tools before packaging the extension. On Linux, run:

```bash
./build.sh --installer
code --install-extension build/razum-0.2.7.vsix --force
```

On Windows, run:

```powershell
$vsix = & .\editors\vscode\package.ps1
code --install-extension $vsix --force
```

You can also select **Extensions → Install from VSIX** in VS Code.

## Examples

| File | Shows |
|---|---|
| [examples/hello.rz](examples/hello.rz) | The smallest program that prints |
| [examples/tour.rz](examples/tour.rz) | Globals, functions, `for`/`while`/`if`, `int` and `double`, conversions |
| [examples/line_count.rz](examples/line_count.rz) | A command-line tool: reads the file named in `args[1]` and counts lines and characters |
| [examples/mixed_project/](examples/mixed_project) | CMake project: C++ program using a razum DLL and a C DLL, and a razum program using both |
| [examples/windows_tour.rz](examples/windows_tour.rz) | `import windows;`: a message box, the local time, console colours, a folder listing |
| [examples/http_hello.rz](examples/http_hello.rz) | `import http;`: a web server with routes, a query parameter, a POST echo and a static folder; `http_hello.exe 0.0.0.0` serves the LAN |
| [examples/worker_pool.rz](examples/worker_pool.rz) | `import threads;`: one worker thread per core, fed and collected through channels |
| [examples/gui_demo.rz](examples/gui_demo.rz) | `import gui;`: a window with a text field, buttons, switches, checkboxes, sliders and a progress bar, in light or dark mode |
| [examples/gui_overlay.rz](examples/gui_overlay.rz) | `import gui;`: a transparent always-on-top overlay toggled by a global hotkey |
| [examples/gui_overlay_cs2.rz](examples/gui_overlay_cs2.rz) | `import gui;`: an interactive practice overlay with tabs, sliders, switches and a Page Up toggle |
| [examples/asm_tour.rz](examples/asm_tour.rz) | `asm { }` blocks: `popcnt`, `bswap`, `bsr`, loops with labels, `rdtsc`, `cpuid`, a `kernel32.dll` call |
| [tests/programs/all_types.rz](tests/programs/all_types.rz) | Every type, wrap-around, signed and unsigned mixing, conversions |
| [tests/programs/pointers.rz](tests/programs/pointers.rz) | Linked list, binary tree, `new long[n]`, `swap(&x, &y)`, `&value` for Windows out-parameters |
| [tests/programs/arrays_and_structs.rz](tests/programs/arrays_and_structs.rz) | Arrays, `.length`, text in `char` arrays, 2D arrays, structs, nested structs, arrays of structs, copies, parameters, globals |
| [tests/modules/](tests/modules) | A program split into a file module, a folder module and an assembly unit |

## Tests

```powershell
bash tests/run_all.sh
```

It builds `rzc` (into `build/`, or `$RZ_BUILD`) and runs the suites below; the program tests run a second time with `-O`. A test whose source starts with `// platform: windows` (or `linux`) runs only there and is reported as `skip` elsewhere. On Linux the Windows-only suites are left out ([docs/platforms.md](docs/platforms.md#tests-per-platform)).

| Suite | Checks |
|---|---|
| `tests/test_programs.sh` | Each `tests/programs/*.rz` and `tests/modules/app.rz` is compiled, run (with `NAME.input` as standard input if present), and its output compared with the `.expected` file; `// exit: N` on the first line sets the expected exit code |
| `tests/test_cli.sh` | The command line: an existing `name.asm` survives a build, `--asm` keeps assembly, `--run` passes exit codes on, local modules come first |
| `tests/test_errors.sh` | Each `tests/errors/*.rz` must fail with the exact `line:column: error: message` written on its first line |
| `tests/test_codegen.sh` | Each `tests/shapes/*.rz` must produce the instructions listed in its `// asm:` lines and none of its `// absent:` lines |
| `tests/test_module_checks.sh` | Every library and module file passes `rzc --check` on its own (fails if fewer than 100 files are found) |
| `tests/test_editor.sh` | The VS Code extension's hover, Go to Definition and diagnostics (needs Node.js, skipped without it) |
| `tests/test_parallel_print.sh` | 8 threads print 40,000 lines without mixing them |
| `tests/test_https.sh` | HTTPS with curl: TLS 1.3 and 1.2, 260 KB responses, 100 KB uploads, keep-alive, refusing plain HTTP, a clean stop |
| `tests/test_gui.sh` | Linux GUI opens and draws via native Wayland and X11 when the corresponding local display is available. The offscreen program test also covers drawing and input on headless systems. |
| `tests/test_unicode.sh`, `test_dll.sh`, `test_cmake.sh` | Windows only: Unicode console and arguments, a razum DLL called from razum and C, a mixed C/C++/razum CMake project |
| `tests/installer/test_path_list.c` | Windows only: the installer's PATH editing: matching, adding, removing, overflow |

## Supported platforms

| Platform | Status |
|---|---|
| Windows 10 and 11, x64 | Everything. Verified on Windows 11 build 26200 with GCC 16.2 (MSYS2 UCRT64) and MSVC 14.51. Programs run on any x86-64 Windows machine; they use only SSE2 and x87 instructions. Programs that import `crypt` need Windows 10 or later (CNG algorithm pseudo-handles) |
| Linux, x86-64 | The language, `-O`, `stdio`, `text`, `math`, `array`, `program`, `json`, `time`, `filesystem`, `threads`, `process`, `http` (with HTTPS), `crypt`, and `gui` (native Wayland and X11). Verified on Fedora 45 (WSL 2 and WSLg) with GCC 16.2 and NASM 3.02. Programs are static ELF files. GUI programs connect to the local display server. `winsock` is Windows-only ([docs/platforms.md](docs/platforms.md)) |
| Linux, ARM64 (Raspberry Pi) | `rzc` builds, but programs are x86-64; an AArch64 code generator is planned |
| macOS | Not supported |

## Dependencies

| Needed for | Tool |
|---|---|
| Building `rzc` | A C17 compiler (GCC or MSVC), CMake 3.20+, Ninja |
| Using `rzc` | Rasm is included in the compiler |
| Tests | Bash (Git Bash on Windows), curl for the HTTPS test, awk; Node.js for the editor test (skipped without it) |
| Editor extension | VS Code 1.80+; packaging uses Windows PowerShell 5.1 (`package.ps1`) or, on Linux, `zip` and `python3` (`package.sh`) |
| Installer | Windows uses a resource compiler (`windres` or `rc`) and PowerShell. Linux uses `bash`, `tar` and `gzip`. |

## Licence

Razum uses the [MIT License](LICENSE). The file icon, Linux GUI data and ACK preview assets carry their own notices. [Icon notice](installer/rz-icon-LICENSE.txt) · [Linux GUI notices](docs/linux-gui-notices.md) · [ACK preview notices](examples/gui_ack_preview/README.md)

## Layout

| Path | Contents |
|---|---|
| `build.sh`, `build.ps1` | Build (and optionally test and install) on Linux and Windows |
| `.github/workflows/ci.yml` | Build and test on Linux and Windows for every push |
| `src/` | The compiler, in C, one folder per stage; `src/platform/windows/` and `src/platform/linux/` hold the only system calls |
| `libraries/` | The standard libraries (`stdio`, `array`, `text`, `math`, `filesystem`, `windows`, `gui`, `threads`, `http`, `winsock`, `crypt`) in Razum and Rasm assembly, embedded into `rzc` at build time |
| `cmake/` | The build step that embeds `libraries/` |
| `editors/vscode/` | The VS Code extension and its packaging script |
| `installer/` | `razum-setup.exe` in C, its icon and the icon's generator; `rz.ico` is VS Code's `cpp.ico` (MIT, Microsoft) with the logo replaced, see `installer/rz-icon-LICENSE.txt` |
| `tests/` | Test suites and their cases |
| `examples/` | Example programs |
| `docs/` | Language, library and code generation reference |
