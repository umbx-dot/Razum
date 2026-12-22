import { tableCells } from "./markdown.js";

function table(report, heading) {
    const section = report.split(/^## /m).find((part) => part.split("\n", 1)[0].trim() === heading);
    const lines = section?.split("\n") ?? [];
    const start = lines.findIndex((line) => line.startsWith("|"));
    if (start < 0) {
        return [];
    }
    const cells = (line) => tableCells(line.trim()).map((cell) => cell.replace(/\*\*|`/g, "").trim());
    const headings = cells(lines[start]);
    const rows = [];
    for (const line of lines.slice(start + 2)) {
        if (!line.startsWith("|")) {
            break;
        }
        const values = cells(line);
        rows.push(Object.fromEntries(headings.map((label, index) => [label, values[index]])));
    }
    return rows;
}

function milliseconds(cell) {
    return cell?.match(/^(\d+(?:\.\d+)?)(?: ms)?$/)?.[1];
}

function timings(entries) {
    return entries.map(([label, cell]) => [label, milliseconds(cell)]);
}

function complete(entries) {
    return entries.every(([, value]) => value !== undefined && Number.isFinite(Number(value)));
}

function addCompilerRun(workloads, rows, column, target) {
    for (const row of rows) {
        const bars = timings([["Razum", row[column]], ["C", row.C], ["C++", row["C++"]], ["Rust", row.Rust]]);
        if (row.Workload && complete(bars)) {
            workloads.set(row.Workload, { bars, target });
        }
    }
}

function addFrontendRun(workloads, rows, columns) {
    for (const row of rows) {
        const bars = timings(columns.map((column) => [column, row[column]]));
        if (row.Workload && complete(bars)) {
            workloads.set(row.Workload, { bars, target: "Arch Linux", frontend: true });
        }
    }
}

export function compilerBenchmarks(report) {
    const workloads = new Map();
    addCompilerRun(workloads, table(report, "Compiler optimization on Zen 3"), "New -O", "-O");
    addCompilerRun(workloads, table(report, "Inlining and loop invariants"), "After Zen 3", "Zen 3");

    const masked = Object.fromEntries(table(report, "Masked double loops").map((row) => [row.Build, row["Median elapsed time"]]));
    const bars = timings([["Razum", masked["-march=znver3 with AVX2"]], ["C", masked.C], ["C++", masked["C++"]], ["Rust", masked.Rust]]);
    if (complete(bars)) {
        workloads.set("Mandelbrot", { bars, target: "Zen 3" });
    }
    addCompilerRun(workloads, table(report, "Current compiler benchmarks"), "After Zen 3", "Zen 3");

    addCompilerRun(workloads, table(report, "Arch Linux compiler benchmarks"), "Razum", "Zen 3 · Arch Linux");

    for (const row of table(report, "Experimental 32-bit integer loops")) {
        const bars = timings([["Before", row.Before], ["After", row.After]]);
        if (row.Workload && row.Host && complete(bars)) {
            workloads.set(row.Workload, { bars, target: row.Host });
        }
    }

    addFrontendRun(workloads, table(report, "Compiler frontend performance"), ["C lexer", "Razum lexer"]);
    addFrontendRun(workloads, table(report, "Compiler parser performance"), ["C parser", "Razum parser"]);
    addFrontendRun(workloads, table(report, "Type checking"), ["Before", "After"]);

    const order = ["Mandelbrot", "Integer loop", "Quicksort"];
    const names = new Set([...order, ...workloads.keys()]);
    return [...names].filter((name) => workloads.has(name)).map((name) => ({ name, ...workloads.get(name) }));
}

export function libraryBenchmarks(report) {
    const libraries = table(report, "Library performance").flatMap((row) => {
        const platforms = ["Windows", "WSL"].flatMap((name) => {
            const [before, after] = (row[`${name} before → after`] ?? "").split("→").map((cell) => cell.trim());
            const bars = timings(before === "new" ? [["Current", after]] : [["Before", before], ["After", after]]);
            return complete(bars) ? [{ name, bars }] : [];
        });
        const arch = timings([["Current", row["Arch Linux"]]]);
        if (complete(arch)) {
            platforms.push({ name: "Arch Linux", bars: arch });
        }
        return row.Workload && platforms.length ? [{ name: row.Workload, platforms }] : [];
    });
    const checked = table(report, "Checked buffer performance").flatMap((row) => {
        const bars = timings([["Plain", row.Plain], ["-O", row["-O"]]]);
        return row.Workload && complete(bars) ? [{ name: row.Workload, platforms: [{ name: "Arch Linux", bars }] }] : [];
    });
    return [...libraries, ...checked];
}

export function projectBenchmarks(report) {
    const platforms = table(report, "Project build performance").flatMap((row) => {
        const bars = timings([["Windows", row.Windows], ["WSL", row.WSL], ["Arch Linux", row["Arch Linux"]]]).filter(([, value]) => value !== undefined);
        return / (cold|warm) build$/.test(row.Workload) && bars.length ? [{ name: row.Workload, bars }] : [];
    });
    const large = table(report, "Parallel project compilation");
    for (const row of large) {
        const bars = timings([
            ["0.3.0 driver", row["0.3.0 driver"]],
            ["Batched serial", row["Batched serial"]],
            ["Batched parallel", row["Batched parallel"]],
        ]);
        if (row.Workload && complete(bars)) {
            platforms.push({ name: `64-target ${row.Workload.toLowerCase()} on Arch Linux`, bars });
        }
    }
    for (const row of table(report, "64-target compiler regression")) {
        const bars = timings([["v0.3.6", row["v0.3.6"]], ["Development", row.Development]]);
        if (row.Workload && complete(bars)) {
            platforms.push({ name: `64-target ${row.Workload.toLowerCase()} regression on Arch Linux`, bars });
        }
    }
    for (const row of table(report, "TOML reader performance")) {
        const bars = timings([["v0.3.2", row["v0.3.2"]], ["Current", row["Razum reader"]]]);
        if (row["Workload per 1,000 parses"] && complete(bars)) {
            platforms.push({ name: `1,000 TOML parses on Arch Linux · ${row["Workload per 1,000 parses"]}`, bars });
        }
    }
    for (const row of table(report, "Razum project driver performance")) {
        const bars = timings([["Previous driver", row["Previous driver"]], ["Current", row["Razum driver"]]]);
        if (row.Workload && complete(bars)) {
            platforms.push({ name: `${row.Workload} on Arch Linux`, bars });
        }
    }
    return platforms;
}
