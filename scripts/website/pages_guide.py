from .layout import code_block, gh_link, table_html, wiki_page, write_page


def build_get_started():
    content = f"""
<h1>Get Started</h1>
<p class="lead">Install the Razum toolchain, initialize a project, build, format, and cross-compile.</p>

<div class="toc-box">
  <p class="toc-title">Contents</p>
  <ul>
    <li><a href="#install">1. Install</a></li>
    <li><a href="#project">2. Create and build a project</a></li>
    <li><a href="#program">3. Example program</a></li>
    <li><a href="#cross">4. Cross-compiling</a></li>
    <li><a href="#tools">5. Formatting and migration</a></li>
  </ul>
</div>

<h2 id="install">1. Install</h2>
<p>Download a release archive from <a href="/download/">Download</a> or build directly from source:</p>
{code_block('''git clone https://github.com/umbx-dot/Razum.git
cd Razum
./build.sh
cmake --install build --prefix "$HOME/.local/share/razum"''', "bash")}
<p>Add <code>$HOME/.local/share/razum/bin</code> to your <code>PATH</code> and verify:</p>
{code_block('''rz -v
rzc -v
rz targets''', "bash")}

<h2 id="project">2. Create and build a project</h2>
{code_block('''rz init hello
cd hello
rz build
./build/linux-x64/dev/hello''', "bash")}

<h2 id="program">3. Example program</h2>
{code_block('''import (
    "stdio"
    "os"
)

func main() {
    name := "World"
    if len(os.Args) > 1 {
        name = os.Args[1]
    }
    print(f"Hello, {name}!")

    err := os.WriteFile("greeting.txt", f"Hi {name}\\n")
    if err != nil {
        panic(err)
    }
    text, rerr := os.ReadFile("greeting.txt")
    if rerr != nil {
        panic(rerr)
    }
    print("Read back: ", text)
    _ = os.Remove("greeting.txt")
}''', "razum")}
<p>Compile and run a single file directly:</p>
{code_block('''rzc src/main.rz --run -O''', "bash")}

<h2 id="cross">4. Cross-compiling</h2>
<p>All 60 targets are built into <code>rzc</code> with no external cross-compiler or linker needed:</p>
{code_block('''rz build --platform windows-x64
rz build --platform darwin-arm64
rz build --platform ios-arm64
rz build --platform freebsd-arm64
rz build --platform uefi-x64
rz build --platform wasip2-wasm
rz build --platform android-arm64
rz build --platform all''', "bash")}

<h2 id="tools">5. Packages, C FFI Bindgen, Testing &amp; Verification</h2>
{code_block('''rz add ./local_lib                  # add local path dependency
rz add github.com/user/pkg@v1.0.0   # add git dependency with SHA-256 lock
rz deps                             # list resolved dependencies &amp; checksums
rz remove pkg                       # remove dependency cleanly
rz bindgen sqlite3.h --lib sqlite3 -o sqlite3.rz
rz test                             # run inline test_* suites
rz verify                           # run formal contract &amp; bounds prover
rz fmt                              # format all .rz files in place''', "bash")}

<div class="note-box">
  Want to test code without installing? Use <a href="/try/">Try Razum</a> to compile and run Razum locally in your browser via WebAssembly.
</div>
"""
    write_page("get-started/index.html", wiki_page("Get Started", "/get-started/", [("Docs", "/docs/"), ("Get Started", None)], content, active="get-started"))


def build_download():
    platforms = table_html(
        ["Host Platform", "Binaries", "Cross-Compile Support", "Source"],
        [
            ["Linux x86-64", "<code>rzc</code>, <code>rz</code>", "All 60 targets", '<a href="https://github.com/umbx-dot/Razum/releases" target="_blank" rel="noopener">GitHub Releases</a>'],
            ["Linux ARM64", "<code>rzc</code>, <code>rz</code>", "All 60 targets", '<a href="https://github.com/umbx-dot/Razum/releases" target="_blank" rel="noopener">GitHub Releases</a>'],
            ["Linux RISC-V 64", "<code>rzc</code>, <code>rz</code>", "All 60 targets", '<a href="https://github.com/umbx-dot/Razum/releases" target="_blank" rel="noopener">GitHub Releases</a>'],
            ["Windows x64", "<code>rzc.exe</code>, <code>rz.exe</code>", "All 60 targets", '<a href="https://github.com/umbx-dot/Razum/releases" target="_blank" rel="noopener">GitHub Releases</a>'],
        ],
    )
    content = f"""
<h1>Download</h1>
<p class="lead">Install prebuilt binaries, bootstrap from C17 source, or install the editor extension.</p>

<h2>Prebuilt Toolchains</h2>
{platforms}

<h2>Build from Source (Linux / macOS)</h2>
<p>Requires a C17 compiler (GCC or Clang) and CMake. <code>./build.sh</code> builds Stage 0, compiles the self-hosted Razum frontend and <code>rasm</code> encoder, and links Stage 1 and <code>rz</code>.</p>
{code_block('''git clone https://github.com/umbx-dot/Razum.git
cd Razum
./build.sh
cmake --install build --prefix "$HOME/.local/share/razum"''', "bash")}

<h2>Build from Source (Windows PowerShell)</h2>
{code_block('''git clone https://github.com/umbx-dot/Razum.git
cd Razum
.\\build.ps1
cmake --install build --prefix "$env:LOCALAPPDATA\\Razum"''', "powershell")}

<h2>VS Code / Antigravity Extension</h2>
<p>Provides Razum 0.4 syntax highlighting, debounced diagnostics, symbol navigation (<code>rzc --symbols</code>), and document formatting (<code>rzc --fmt --stdin</code>).</p>
{code_block('''code --install-extension build/razum-0.5.0.vsix''', "bash")}
<p>{gh_link("editors/vscode", "editors/vscode/", tree=True)}</p>

<h2>WebAssembly Compiler Build (<code>rzc.wasm</code>)</h2>
<p>The browser runner compiles Razum using <code>/wasm/rzc.wasm</code> (394 KB raw, 119 KB gzipped), built with <code>clang --target=wasm32 -nostdlib</code> and <code>wasm-ld</code>:</p>
{code_block('''bash scripts/build_rzc_wasm.sh''', "bash")}
<p>{gh_link("scripts/build_rzc_wasm.sh")} {gh_link("compiler/rzc/platform/wasm", "compiler/rzc/platform/wasm/", tree=True)}</p>
"""
    write_page("download/index.html", wiki_page("Download", "/download/", [("Docs", "/docs/"), ("Download", None)], content, active="download"))
