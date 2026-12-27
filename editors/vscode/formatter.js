const vscode = require("vscode");

function formattingProvider(context, runCompiler) {
    return {
        async provideDocumentFormattingEdits(document) {
            const text = document.getText();
            if (text.length === 0) {
                return [];
            }
            const result = await runCompiler(context, ["--fmt", "--stdin", document.fileName], text);
            if (result.code !== 0 || result.output.trim().length === 0 || result.output === text) {
                return [];
            }
            const lastLine = document.lineAt(document.lineCount - 1);
            const fullRange = new vscode.Range(new vscode.Position(0, 0), lastLine.range.end);
            return [vscode.TextEdit.replace(fullRange, result.output)];
        },
    };
}

module.exports = { formattingProvider };
