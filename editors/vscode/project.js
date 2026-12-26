const vscode = require("vscode");
const fs = require("fs");
const path = require("path");
const { execFile } = require("child_process");

const EMPTY = { args: [], retry: false };

function driverPath(context) {
    return path.join(context.extensionPath, "bin", process.platform === "win32" ? "rz.exe" : "rz");
}

async function findManifest(file) {
    let directory = path.dirname(file);
    while (true) {
        const candidate = path.join(directory, "razum.toml");
        const info = await fs.promises.stat(candidate).catch(() => null);
        if (info?.isFile()) { return candidate; }
        const parent = path.dirname(directory);
        if (parent === directory) { return undefined; }
        directory = parent;
    }
}

function readImports(driver, manifest) {
    return new Promise((resolve) => {
        execFile(driver, ["compiler-args", "--offline", "--manifest", manifest],
            { cwd: path.dirname(manifest), windowsHide: true, timeout: 5000 }, (error, output, errors) => {
                if (error) {
                    const retry = /missing from cache|has no matching pin|another command may be using package metadata/.test(errors);
                    resolve({ args: [], retry, failed: true });
                    return;
                }
                const args = output === "" ? [] : output.trimEnd().split(/\r?\n/);
                let valid = args.length % 2 === 0;
                for (let index = 0; valid && index < args.length; index += 2) {
                    if (args[index] === "-I") {
                        valid = path.isAbsolute(args[index + 1]);
                    } else if (args[index] === "--target") {
                        valid = /^[a-z0-9-]+$/.test(args[index + 1]);
                    } else {
                        valid = false;
                    }
                }
                resolve(valid ? { args, retry: false } : EMPTY);
            });
    });
}

function createProjectImports(context, onChange) {
    const driver = driverPath(context);
    const projects = new Map();
    return {
        async forDocument(document) {
            if (document.uri.scheme !== "file" || vscode.workspace.isTrusted === false) { return EMPTY; }
            const manifest = await findManifest(document.fileName);
            if (!manifest) { return EMPTY; }
            let project = projects.get(manifest);
            if (!project) {
                const folder = path.dirname(manifest);
                const pattern = new vscode.RelativePattern(vscode.Uri.file(folder), "{razum.toml,razum.lock}");
                const watcher = vscode.workspace.createFileSystemWatcher(pattern);
                project = { watcher };
                const changed = () => {
                    project.pending = undefined;
                    onChange(folder);
                };
                watcher.onDidCreate(changed);
                watcher.onDidChange(changed);
                watcher.onDidDelete(changed);
                projects.set(manifest, project);
            }
            if (!project.pending) {
                const pending = readImports(driver, manifest);
                project.pending = pending;
                pending.then((result) => {
                    if (result.failed && project.pending === pending) { project.pending = undefined; }
                });
            }
            return project.pending;
        },
        dispose() {
            for (const { watcher } of projects.values()) { watcher.dispose(); }
            projects.clear();
        },
    };
}

module.exports = { createProjectImports, driverPath, findManifest };
