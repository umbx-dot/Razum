const assert = require("node:assert/strict");
const fs = require("node:fs");
const os = require("node:os");
const path = require("node:path");
const { execFileSync } = require("node:child_process");
const vscode = require("vscode");
const { buildProject, runFile } = require("../../editors/vscode/extension");

const windows = process.platform === "win32";
const suffix = windows ? ".exe" : "";

function runTerminal(options) {
    const env = { ...process.env, ...options.env, PATH: "" };
    const args = options.shellArgs.filter((arg) => arg !== "-NoExit");
    const shell = windows ? path.join(process.env.SystemRoot, "System32", "WindowsPowerShell", "v1.0", "powershell.exe") : options.shellPath;
    return execFileSync(shell, args, { cwd: options.cwd, env, input: "", encoding: "utf8", timeout: 10000 });
}

async function main() {
    const root = fs.mkdtempSync(path.join(os.tmpdir(), "razum bundled tools "));
    try {
        const extensionPath = path.join(root, "extension's copy");
        const bin = path.join(extensionPath, "bin");
        fs.mkdirSync(bin, { recursive: true });
        const compiler = path.resolve(process.env.RZC);
        const packagedCompiler = path.join(bin, `rzc${suffix}`);
        fs.copyFileSync(compiler, packagedCompiler);
        fs.copyFileSync(path.join(path.dirname(compiler), `rz${suffix}`), path.join(bin, `rz${suffix}`));

        const source = path.join(root, "project's main.rz");
        fs.writeFileSync(source, 'import stdio\nlocal main() { print("tool from VSIX") }\n');
        const document = { uri: { scheme: "file" }, fileName: source, languageId: "razum", save: async () => true };
        vscode.window.activeTextEditor = { document };
        vscode.workspace.isTrusted = true;
        vscode.workspace.getConfiguration = () => ({ get: () => "" });
        vscode.workspace.getWorkspaceFolder = () => undefined;
        vscode.workspace.saveAll = async () => true;
        const terminals = [];
        vscode.window.createTerminal = (options) => ({ show: () => terminals.push(options) });
        const context = { extensionPath };

        await runFile(context, { forDocument: async () => ({ args: [] }) });
        assert.match(runTerminal(terminals[0]), /tool from VSIX\r?\n[\s\S]*Exit code: 0/);
        const target = '[project]\nname = "editor-tools"\n[[target]]\nname = "hello"\nkind = "exe"\n';
        fs.writeFileSync(path.join(root, "razum.toml"), `manifest_version = 1\n${target}source = "${path.basename(source)}"\n`);
        await buildProject(context);
        assert.equal(terminals[1].env.RZC, packagedCompiler);
        assert.match(runTerminal(terminals[1]), /Compiling hello[\s\S]*Exit code: 0/);
        const platform = windows ? "windows-x64" : "linux-x64";
        const executable = path.join(root, "build", platform, "dev", `hello${suffix}`);
        assert.equal(execFileSync(executable, { encoding: "utf8" }).trim(), "tool from VSIX");
        console.log("ok   Run File and Build Project use both bundled tools with an empty PATH");
    } finally {
        fs.rmSync(root, { force: true, recursive: true });
    }
}

main().catch((error) => { console.error(error); process.exitCode = 1; });
