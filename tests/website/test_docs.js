import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { pathToFileURL } from "node:url";

const root = process.cwd();
const files = {
    install: "install.md",
    language: "language.md",
    libraries: "libraries.md",
    cli: "command-line.md",
    projects: "projects.md",
    cmake: "cmake.md",
    platforms: "platforms.md",
    optimizer: "optimizer.md",
    codegen: "codegen.md",
    discord: "discord.md",
};
const texts = Object.fromEntries(Object.entries(files).map(([id, file]) =>
    [id, fs.readFileSync(path.join(root, "docs", file), "utf8")]));
const byPath = Object.fromEntries(Object.entries(files).map(([id, file]) => [`docs/${file}`, texts[id]]));

globalThis.fetch = async (url) => ({
    ok: url in byPath,
    status: url in byPath ? 200 : 404,
    text: async () => byPath[url],
});
globalThis.document = { getElementById: () => null, title: "" };
globalThis.window = { scrollTo() {} };
globalThis.requestAnimationFrame = (fn) => fn();
globalThis.location = { replace() {} };

const { renderDocs } = await import(pathToFileURL(path.join(root, "website", "public", "js", "docs.js")).href);
const { renderMarkdown, slugify, tableApi } = await import(pathToFileURL(path.join(root, "website", "public", "js", "markdown.js")).href);
const { parseLessons } = await import(pathToFileURL(path.join(root, "website", "public", "js", "lessons.js")).href);
const { highlight } = await import(pathToFileURL(path.join(root, "website", "public", "js", "highlight.js")).href);
assert.match(highlight("local main() {}"), /class="tok-type">local<\/span> .*class="tok-function">main<\/span>/);
const borrowedHighlight = highlight("borrow int[] tail(borrow Buffer *input) from input {");
assert.match(borrowedHighlight, /class="tok-type">borrow<\/span> .*class="tok-keyword">from<\/span>/);
assert.doesNotMatch(highlight("local from = 1"), /class="tok-keyword">from<\/span>/);
const valueLoop = highlight('for index, score in scores { print(f"Score: {score + 1}") }');
assert.match(valueLoop, /class="tok-keyword">in<\/span>/);
assert.match(valueLoop, /class="tok-string">f"Score: <\/span>.*class="tok-number">1<\/span>/);
const lessonText = fs.readFileSync(path.join(root, "website", "public", "lessons.txt"), "utf8");
const lessons = parseLessons(lessonText);
assert.ok(lessons.findIndex(({ id }) => id === "maps") < lessons.findIndex(({ id }) => id === "pointers"));
for (const lesson of lessons.filter((lesson) => lesson.task)) {
    assert.ok(lesson.hints.length && lesson.tests.length, `${lesson.id} has a hint and a checked exercise`);
}
const decisions = lessons.find((lesson) => lesson.id === "decisions");
assert.equal(decisions.hints.length, 2);
assert.match(decisions.hints[0], /negative/);
assert.match(decisions.hints[1], /else if/);
const decisionHtml = renderMarkdown(decisions.body).replace(/<\/?span[^>]*>/g, "");
assert.match(decisionHtml, /<tr><td><code>x &amp;&amp; y<\/code>, <code>x \|\| y<\/code>, <code>!x<\/code><\/td><td>and, or, not<\/td><\/tr>/);

function container() {
    const nodes = {
        input: { value: "", addEventListener(type, fn) { listeners[type] = fn; } },
        list: { innerHTML: "", querySelector() { return null; } },
    };
    const listeners = {};
    return {
        isConnected: true,
        className: "",
        innerHTML: "",
        offsetWidth: 0,
        classList: { remove() {}, add() {} },
        nodes,
        listeners,
        querySelector(selector) {
            if (selector === ".docs-search input") {
                return nodes.input;
            }
            if (selector === ".docs-side-list") {
                return nodes.list;
            }
            return null;
        },
    };
}

async function render(source, section, anchor) {
    const view = container();
    await renderDocs(view, source, section, anchor);
    return view;
}

function topics(text, withApi) {
    const sections = [];
    let fence = false;
    for (const line of text.split("\n")) {
        if (line.startsWith("```")) {
            fence = !fence;
        } else if (!fence && line.startsWith("## ")) {
            const title = line.slice(3).trim();
            sections.push({ title, slug: slugify(title), anchors: [slugify(title)] });
        } else if (!fence && line.startsWith("### ") && sections.length > 0) {
            sections[sections.length - 1].anchors.push(slugify(line.slice(4).trim()));
        } else if (!fence && withApi && sections.length > 0) {
            for (const name of tableApi(line)?.names ?? []) {
                sections[sections.length - 1].anchors.push(`api-${name.toLowerCase()}`);
            }
        }
    }
    return sections;
}

const index = {};
for (const [id, text] of Object.entries(texts)) {
    index[id] = topics(text, id === "libraries");
}
assert.ok(index.language.length >= 23, "language sections");
const libraryFolders = fs.readdirSync(path.join(root, "libraries"), { withFileTypes: true })
    .filter((entry) => entry.isDirectory())
    .map((entry) => entry.name);
const libraryLesson = lessons.find((lesson) => lesson.id === "standard-library");
for (const name of libraryFolders) {
    assert.ok(libraryLesson.body.includes(`(#/docs/libraries/${name})`), `${name} has a Learn guide link`);
}
for (const name of libraryFolders) {
    assert.ok(index.libraries.some((item) => item.slug === name), `missing library page: ${name}`);
}

function valid(href, current) {
    if (href === "#/docs") {
        return true;
    }
    if (!href.startsWith("#/docs")) {
        return true;
    }
    const [route, anchor] = href.slice(2).split("#");
    const [, sourceId, sectionSlug] = route.split("/");
    const source = sourceId || current;
    if (source === "api") {
        return !sectionSlug && (!anchor || /^index-[a-z]$/.test(anchor));
    }
    const sections = index[source];
    if (!sections) {
        return false;
    }
    const section = sections.find((item) => item.slug === sectionSlug);
    if (!sectionSlug) {
        return true;
    }
    return Boolean(section) && (!anchor || section.anchors.includes(anchor));
}

const pages = [[undefined, undefined], ["api", undefined]];
for (const sourceId of Object.keys(texts)) {
    pages.push([sourceId, undefined]);
    for (const section of index[sourceId]) {
        pages.push([sourceId, section.slug]);
    }
}
let checked = 0;
for (const [sourceId, sectionSlug] of pages) {
    const page = await render(sourceId, sectionSlug);
    assert.ok(page.innerHTML.includes("docs-side"), "sidebar");
    assert.ok(page.innerHTML.includes("lesson-body") || page.innerHTML.includes("docs-directory"), "content");
    assert.ok(!page.innerHTML.includes(">undefined<"), "undefined text");
    const ids = Array.from(page.innerHTML.matchAll(/\bid="([^"]+)"/g), (match) => match[1]);
    assert.equal(ids.length, new Set(ids).size, `duplicate id on ${sourceId}/${sectionSlug}`);
    const markup = page.innerHTML + page.nodes.list.innerHTML;
    for (const match of markup.matchAll(/href="(#[^"]*)"/g)) {
        assert.ok(valid(match[1], sourceId), `broken link ${match[1]} on ${sourceId}/${sectionSlug || "overview"}`);
        checked++;
    }
}

const language = await render("language");
assert.ok(language.innerHTML.includes('href="#/learn"'), "tutorial links to the course");
const modules = await render("language", "modules-and-import");
assert.match(modules.innerHTML, /href="#\/docs\/projects">the project manifest/);
const operators = await render("language", "operators");
assert.ok(operators.innerHTML.replace(/<\/?span[^>]*>/g, "").includes("<code>a || b</code>"), "escaped pipes in tables");
const statements = await render("language", "statements");
assert.match(statements.innerHTML, /<td><code><span class="tok-type">int<\/span> x /, "table examples use syntax colors");
assert.match(statements.innerHTML, /<span class="tok-number">5<\/span>/, "table literal uses syntax colors");
const libraries = await render("libraries");
assert.ok(!libraries.innerHTML.includes("]("), "code-labelled links are rendered");
const http = await render("libraries", "http");
assert.match(http.innerHTML, /href="#\/docs\/libraries\/threads">threads<\/a>/, "HTTP links to the threads library");

const crypt = await render("libraries", "crypt");
crypt.nodes.input.value = "hmac";
crypt.listeners.input();
assert.ok(crypt.nodes.list.innerHTML.includes("crypt.hmac"), "search finds an h3");
assert.ok(crypt.nodes.list.innerHTML.includes("#/docs/libraries/crypt#crypthmac"), "search links to the h3 anchor");

for (const [query, section, anchor] of [
    ["aes_gcm_decrypt", "crypt", "api-aes_gcm_decrypt"],
    ["http_listen()", "http", "api-http_listen"],
    ["http_https_get()", "http", "api-http_https_get"],
    ["net_tcp_connect_for", "net", "api-net_tcp_connect_for"],
    ["write_long", "stdio", "api-write_long"],
    ["sqrt", "math", "api-sqrt"],
    ["ulong_to_text", "text", "api-ulong_to_text"],
    ["WSACleanup", "winsock", "api-wsacleanup"],
    ["environment_value", "linux", "api-environment_value"],
]) {
    crypt.nodes.input.value = query;
    crypt.listeners.input();
    const first = crypt.nodes.list.innerHTML.match(/href="([^"]+)"/)?.[1];
    assert.equal(first, `#/docs/libraries/${section}#${anchor}`, `first result for ${query}`);
    const result = await render("libraries", section, anchor);
    assert.ok(result.innerHTML.includes(`id="${anchor}"`), `missing function row for ${query}`);
}

const api = await render("api");
assert.match(api.innerHTML, /href="#\/docs\/libraries\/stdio#api-write_long"/);
assert.match(api.innerHTML, /id="index-w"/);
const install = await render("install", "linux");
assert.match(install.innerHTML, /glibc 2\.35/);
assert.match(install.innerHTML, /installer\/linux\/install\.sh \| sh/);
const cli = await render("cli", "environment-variables");
assert.match(cli.innerHTML, /RZ_CACHE/);
assert.doesNotMatch(cli.innerHTML, /RZ_NASM/);
const optimization = await render("optimizer", "benchmarks");
assert.match(optimization.innerHTML, /<pre class="code-block"><code>python benchmarks/);
assert.match(modules.innerHTML, /href="#\/docs\/projects"/);
const interop = await render("projects", "c-and-c-builds");
assert.match(interop.innerHTML, /href="#\/docs\/cmake"/);

console.log(`website docs: ${pages.length} pages, ${libraryFolders.length} libraries, ${checked} links, search ok`);
