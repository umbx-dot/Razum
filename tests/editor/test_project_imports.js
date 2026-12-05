const assert = require("assert");
const fs = require("fs");
const os = require("os");
const path = require("path");
const { execFileSync } = require("child_process");
const vscode = require("vscode");
const extension = require("../../editors/vscode/extension.js");

const suffix = process.platform === "win32" ? ".exe" : "";
const compiler = path.resolve(process.env.RZC || `build/rzc${suffix}`);
const driver = path.join(path.dirname(compiler), `rz${suffix}`);

async function until(condition) {
    const deadline = Date.now() + 6500;
    while (!condition()) {
        assert(Date.now() < deadline, "editor did not refresh package diagnostics");
        await new Promise((resolve) => setTimeout(resolve, 50));
    }
}

async function main() {
    const temp = fs.mkdtempSync(path.join(os.tmpdir(), "razum editor imports "));
    const context = { extensionPath: temp, subscriptions: [] };
    const env = { ...process.env, RZ_CACHE: path.join(temp, "seed cache"), RZC: compiler };
    try {
        const packageDir = path.join(temp, "package");
        fs.mkdirSync(packageDir);
        const git = (...args) => execFileSync("git", args, { cwd: packageDir, stdio: "pipe" });
        git("init", "--template=", "-b", "main");
        fs.writeFileSync(path.join(packageDir, "addon.rz"), "int value() { return 42; }\n");
        git("add", "addon.rz");
        git("-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid", "commit", "-qm", "Package");
        git("tag", "v0.1.0");

        const project = path.join(temp, "project");
        const nested = path.join(project, "src");
        fs.mkdirSync(nested, { recursive: true });
        const fileName = path.join(nested, "main.rz");
        const code = "import addon;\nint main() { return value(); }\n";
        fs.writeFileSync(fileName, code);
        const manifestFile = path.join(project, "razum.toml");
        const lockFile = path.join(project, "razum.lock");
        const base = 'manifest_version = 1\n[project]\nname = "editor"\n' +
            '[[target]]\nname = "sample"\nkind = "exe"\nsource = "src/main.rz"\n';
        const url = require("url").pathToFileURL(packageDir).href;
        const manifest = `${base}[dependencies.addon]\ngit = "${url}"\ntag = "v0.1.0"\n`;
        fs.writeFileSync(manifestFile, manifest);
        const rz = (...args) => execFileSync(driver, args, { cwd: project, env, stdio: "pipe" }).toString();
        rz("fetch");
        const lock = fs.readFileSync(lockFile);
        env.RZ_CACHE = process.env.RZ_CACHE = path.join(temp, "fresh cache");
        const bin = path.join(temp, "bin");
        fs.mkdirSync(bin);
        fs.copyFileSync(driver, path.join(bin, `rz${suffix}`));

        const uri = { scheme: "file", fsPath: fileName, toString: () => fileName };
        const document = { fileName, uri, languageId: "razum", version: 1,
            getText: () => code, getWordRangeAtPosition: () => undefined };
        let problems;
        let metadataChanged;
        const noop = () => ({ dispose() {} });
        vscode.Uri.file = (fsPath) => ({ fsPath });
        vscode.RelativePattern = class { constructor(base, pattern) { this.base = base; this.pattern = pattern; } };
        vscode.workspace.getConfiguration = () => ({ get: () => compiler });
        vscode.workspace.textDocuments = [document];
        vscode.workspace.onDidOpenTextDocument = vscode.workspace.onDidChangeTextDocument =
            vscode.workspace.onDidCloseTextDocument = vscode.workspace.registerTextDocumentContentProvider = noop;
        vscode.workspace.createFileSystemWatcher = ({ base }) => {
            assert.strictEqual(base.fsPath, project);
            return { onDidCreate: noop, onDidChange(fn) { metadataChanged = fn; }, onDidDelete: noop, dispose() {} };
        };
        vscode.languages.createDiagnosticCollection = () => ({ set(_uri, next) { problems = next; }, dispose() {} });
        vscode.languages.registerHoverProvider = vscode.languages.registerDefinitionProvider = noop;
        vscode.window.visibleTextEditors = [{ document }];
        vscode.window.onDidChangeVisibleTextEditors = noop;
        vscode.commands.registerCommand = noop;

        extension.activate(context);
        const unknown = () => problems?.some(({ message }) => message.includes("unknown library or module 'addon'"));
        const clean = () => problems?.length === 0;
        await until(unknown);
        rz("build");
        assert.deepStrictEqual(fs.readFileSync(lockFile), lock);
        await until(clean);

        fs.writeFileSync(manifestFile, base);
        fs.unlinkSync(lockFile);
        metadataChanged();
        await until(unknown);

        fs.writeFileSync(manifestFile, manifest);
        fs.writeFileSync(lockFile, lock);
        metadataChanged();
        await until(clean);
        console.log("ok   editor sees cached packages after a build with an unchanged lockfile and refreshes after metadata edits");
    } finally {
        for (const subscription of context.subscriptions) { subscription.dispose(); }
        fs.rmSync(temp, { recursive: true, force: true });
    }
}

main().catch((error) => { console.error(error); process.exitCode = 1; });
