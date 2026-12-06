import assert from "node:assert/strict";
import fs from "node:fs";
import { renderBenchmarks } from "../../website/public/js/benchmarks.js";
import { compilerBenchmarks, libraryBenchmarks, projectBenchmarks } from "../../website/public/js/benchmark_data.js";

const fixture = `## Library performance

| Workload | Windows before → after | WSL before → after |
|---|---:|---:|
| \`array\`, integer sorts | 10 → 10 | 5 → 5 |
| \`filesystem\`, 32 MiB | **50 → 20** | **40 → 10** |
| \`linux\`, environment \`A \\| B\` | Linux only | 12 → 11 |
| \`net.tcp\`, loopback | new → 130 | new → 120 |

## Masked double loops

| Build | Median elapsed time | Executable bytes |
|---|---:|---:|
| Portable \`-O\` with SSE2 | 100 ms | 2,608 |
| \`-march=znver3\` with AVX2 | 50 ms | 2,488 |
| C | 80 ms | 38,747 |
| C++ | 90 ms | 38,747 |
| Rust | 100 ms | 1,230,291 |

## Inlining and loop invariants

| Workload | Before \`-O\` | After \`-O\` | Before Zen 3 | After Zen 3 | C | C++ | Rust |
|---|---:|---:|---:|---:|---:|---:|---:|
| Mandelbrot | 200 | 200 | 200 | 200 | 200 | 200 | 200 |
| Quicksort | 300 | 300 | 300 | 310 | 400 | 375 | 270 |
| Missing peers | 1 | 2 | 3 | 4 | | | |

## Compiler optimization on Zen 3

| Workload | Old \`-O\` | New \`-O\` | New Zen 3 | C | C++ | Rust |
|---|---:|---:|---:|---:|---:|---:|
| Sieve | 240 | 220 | 200 | 180 | 170 | 130 |
`;

const libraryGrid = { innerHTML: "" };
const workload = { selectedIndex: 0, addEventListener(type, listener) { this[type] = listener; } };
const view = {
    isConnected: true,
    markup: "",
    get innerHTML() { return this.markup; },
    set innerHTML(value) { this.markup = value; this.firstElementChild = {}; },
    querySelector(selector) { return selector === "#benchmark-workload" ? workload : libraryGrid; },
};
globalThis.window = { scrollTo() {} };
let source = fixture;
globalThis.fetch = async (url, options) => {
    assert.equal(url, "/api/benchmarks");
    assert.equal(options.cache, "no-store");
    return { ok: source !== null, text: async () => source };
};

await renderBenchmarks(view);
const [charts, fullReport] = view.innerHTML.split('<details class="benchmark-details" id="benchmark-report">');
assert.match(charts, /<h1>Benchmarks<\/h1>/);
assert.match(charts, /<h3>Mandelbrot<\/h3><code>Zen 3<\/code>[\s\S]+?width:50\.000%[\s\S]+?50 ms[\s\S]+?80 ms/);
assert.match(charts, /<h3>Quicksort<\/h3>[\s\S]+?310 ms[\s\S]+?270 ms/);
assert.match(charts, /<h3>Sieve<\/h3><code>-O<\/code>[\s\S]+?220 ms/);
assert.doesNotMatch(charts, /200 ms|Missing peers/);
assert.match(charts, /<option selected>filesystem, 32 MiB<\/option>/);
assert.match(charts, /<option>linux, environment A \| B<\/option>/);
assert.match(charts, /20 ms[\s\S]+?<h3>WSL<\/h3>[\s\S]+?width:80\.000%[\s\S]+?40 ms/);
assert.match(charts, /href="#\/benchmarks#library-performance"/);
assert.match(fullReport, /<table>/);
assert.match(fullReport, /python benchmarks\/run_libraries\.py/);
workload.selectedIndex = 2;
workload.change();
assert.match(libraryGrid.innerHTML, /<h3>WSL<\/h3>[\s\S]+?12 ms[\s\S]+?11 ms/);
assert.doesNotMatch(libraryGrid.innerHTML, /<h3>Windows<\/h3>|NaN/);
workload.selectedIndex = 3;
workload.change();
assert.match(libraryGrid.innerHTML, /Current[\s\S]+?130 ms[\s\S]+?Current[\s\S]+?120 ms/);
assert.doesNotMatch(libraryGrid.innerHTML, /Before|NaN/);

source = fixture.replace("50 → 20", "50 → 15.100");
const disclosure = { open: false };
let scrolled = false;
globalThis.document = { getElementById(id) {
    assert.equal(id, "masked-double-loops");
    return { closest: () => disclosure, scrollIntoView() { scrolled = disclosure.open; } };
} };
await renderBenchmarks(view, "masked-double-loops");
assert.ok(scrolled, "report anchors open the details before scrolling");
assert.match(view.innerHTML, /15\.100 ms/, "measurement edits appear on the next visit");

source = fixture.replace("12 → 11", "60 → 11") + `
## Current compiler benchmarks

| Workload | Before Zen 3 | After Zen 3 | C | C++ | Rust |
|---|---:|---:|---:|---:|---:|
| Mandelbrot | 51 | 49 | 86 | 95 | 110 |
| Quicksort | 310 | 290 | 405 | 380 | 275 |
| Sieve | 200 | 195 | 170 | 170 | |
`;
await renderBenchmarks(view);
const [currentCharts] = view.innerHTML.split("<details");
assert.match(currentCharts, /<h3>Mandelbrot<\/h3>[\s\S]+?49 ms[\s\S]+?110 ms/);
assert.match(currentCharts, /<h3>Quicksort<\/h3>[\s\S]+?290 ms[\s\S]+?275 ms/);
assert.match(currentCharts, /<h3>Sieve<\/h3><code>-O<\/code>[\s\S]+?220 ms/);
assert.match(currentCharts, /<option selected>linux, environment A \| B<\/option>/);

source = fs.readFileSync(new URL("../../KNOWLEDGE.md", import.meta.url), "utf8");
await renderBenchmarks(view);
const checkedWorkloads = libraryBenchmarks(source);
const checkedText = checkedWorkloads.findIndex(({ name }) => name === "Checked text, early search");
assert.notEqual(checkedText, -1);
workload.selectedIndex = checkedText;
workload.change();
for (const [, value] of checkedWorkloads[checkedText].platforms[0].bars) {
    assert.ok(libraryGrid.innerHTML.includes(`${value} ms`));
}
assert.ok(projectBenchmarks(source).some(({ name }) => name === "64-target cold build regression on Arch Linux"));
const toml = projectBenchmarks(source).find(({ name }) => name === "1,000 TOML parses on Arch Linux · 64 targets");
assert.ok(toml && toml.bars.every(([, value]) => view.innerHTML.includes(`${value} ms`)));
const driver = projectBenchmarks(source).find(({ name }) => name === "4,096-target compiler-args on Arch Linux");
assert.ok(driver && driver.bars.every(([, value]) => view.innerHTML.includes(`${value} ms`)));
assert.match(view.innerHTML, /benchmark-compiler-grid/);
const lexer = compilerBenchmarks(source).find(({ name }) => name === "Tokenize bundled libraries");
const lexerChart = view.innerHTML.split("<h3>Tokenize bundled libraries</h3>")[1]?.split("</article>")[0];
assert.ok(lexer && lexer.bars.every(([, value]) => lexerChart?.includes(`${value} ms`)));
const parser = compilerBenchmarks(source).find(({ name }) => name === "Parse and check Learn server");
const parserChart = view.innerHTML.split("<h3>Parse and check Learn server</h3>")[1]?.split("</article>")[0];
assert.ok(parser && parser.bars.every(([, value]) => parserChart?.includes(`${value} ms`)));
assert.match(view.innerHTML, /benchmark-library-grid/);
assert.match(view.innerHTML, /href="#\/benchmarks#project-charts"/);
const warm = source.match(/^\| Project warm build \| (\d+\.\d+ ms) \| (\d+\.\d+ ms) \| (\d+\.\d+ ms) \|/m);
const warmChart = view.innerHTML.split("<h3>Project warm build</h3>")[1]?.split("</article>")[0];
assert.ok(warm && warmChart?.includes(warm[1]) && warmChart.includes(warm[2]));
assert.ok(warmChart.includes(warm[3]));
const parallelReport = source.split("## Parallel project compilation\n")[1];
for (const workload of ["Cold build", "No-op rebuild", "One-file rebuild"]) {
    const row = parallelReport?.split("\n").find((line) => line.startsWith(`| ${workload} |`));
    const timings = row?.match(/\d+\.\d+ ms/g) ?? [];
    const chart = view.innerHTML.split(`<h3>64-target ${workload.toLowerCase()} on Arch Linux</h3>`)[1]?.split("</article>")[0];
    assert.equal(timings.length, 3);
    assert.ok(timings.every((timing) => chart?.includes(timing)));
}
assert.match(view.innerHTML, /<h3>Mandelbrot<\/h3><code>Zen 3 · Arch Linux<\/code>/);
assert.match(view.innerHTML, /Discord transport regression/);

source = "## Library performance\nRecorded measurements are pending.\n";
await renderBenchmarks(view);
assert.doesNotMatch(view.innerHTML, /benchmark-compiler-grid|benchmark-library-grid|NaN/);
assert.match(view.innerHTML, /Recorded measurements are pending/);
source = null;
await renderBenchmarks(view);
assert.match(view.innerHTML, /Benchmark results could not be loaded/);

source = fixture;
const pending = renderBenchmarks(view);
view.innerHTML = "<h1>Playground</h1>";
await pending;
assert.equal(view.innerHTML, "<h1>Playground</h1>");
console.log("website benchmarks: comparison charts, workload change, refresh, links and error state ok");
