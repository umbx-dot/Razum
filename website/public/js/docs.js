import { renderMarkdown, slugify, tableApi } from "./markdown.js";
import { escapeHtml } from "./highlight.js";

const SOURCES = [
    { id: "install", title: "Install Razum", group: "Start here", file: "install.md",
        blurb: "Install the released compiler, verify it, or build from source." },
    { id: "tutorial", title: "First programs", group: "Start here", file: "tutorial.md",
        blurb: "Write and run a program from your terminal." },
    { id: "language", title: "Language reference", group: "Reference", file: "language.md",
        blurb: "Types, expressions, control flow, functions, storage, and modules." },
    { id: "libraries", title: "Standard library", group: "Reference", file: "libraries.md",
        blurb: "Imports, signatures, return values, and examples for the bundled libraries." },
    { id: "cli", title: "Command-line reference", group: "Reference", file: "command-line.md",
        blurb: "Compiler options, project commands, environment variables, and exit status." },
    { id: "projects", title: "Projects and packages", group: "Build and link", file: "projects.md",
        blurb: "Manifest targets, build profiles, locked dependencies, and the native ABI." },
    { id: "cmake", title: "CMake integration", group: "Build and link", file: "cmake.md",
        blurb: "Call Razum from native projects and build Razum targets with CMake." },
    { id: "gui", title: "Windows and graphics", group: "Reference", file: "gui.md",
        blurb: "Create a window, draw and handle input." },
    { id: "platforms", title: "Platforms", group: "Build and link", file: "platforms.md",
        blurb: "Windows and Linux output formats, runtime behavior, and platform-specific libraries." },
    { id: "optimizer", title: "Optimization", group: "Compiler", file: "optimizer.md",
        blurb: "Portable and Zen 3 optimization modes and reproducible benchmarks." },
    { id: "codegen", title: "Code generation", group: "Compiler", file: "codegen.md",
        blurb: "Assembly output, stack frames, calling conventions, and native artifact layout." },
    { id: "assembly", title: "Assembly reference", group: "Compiler", file: "assembly.md",
        blurb: "Rasm operands, labels, sections, and macros." },
    { id: "development", title: "Build from source", group: "Compiler", file: "development.md",
        blurb: "Build tools and run the website from a checkout." },
    { id: "discord", title: "Discord bots", group: "Examples", file: "discord.md",
        blurb: "Slash commands, Gateway events, uploads, and signed interactions." },
];

const GROUPS = [...new Set(SOURCES.map((source) => source.group))];
const REPOSITORY = "https://github.com/umbx-dot/Razum";

let loading = null;
let renderVersion = 0;
const TITLE = "Razum";

function stripMarkdown(text) {
    return text
        .replace(/```[\s\S]*?```/g, " ")
        .replace(/`([^`]*)`/g, "$1")
        .replace(/\[([^\]]+)\]\([^)]*\)/g, "$1")
        .replace(/^\s{0,3}#{1,6}\s+/gm, "")
        .replace(/^\s*>\s?/gm, "")
        .replace(/^\s*[-*+]\s+/gm, "")
        .replace(/^\s*\d+\.\s+/gm, "")
        .replace(/[*|]/g, " ")
        .replace(/\s+/g, " ")
        .trim();
}

function parseSource(text, source) {
    const lines = text.replace(/\r/g, "").split("\n");
    const intro = [];
    const sections = [];
    let section = null;
    let sub = null;
    let fence = false;
    for (const line of lines) {
        if (line.startsWith("```")) {
            fence = !fence;
        }
        if (!fence && line.startsWith("# ")) {
            continue;
        }
        if (!fence && line.startsWith("## ")) {
            const title = line.slice(3).trim();
            section = { title, slug: slugify(title), body: [], subs: [], api: new Map() };
            sections.push(section);
            sub = null;
            continue;
        }
        if (!fence && line.startsWith("### ") && section) {
            const title = line.slice(4).trim();
            sub = { title, slug: slugify(title), body: [] };
            section.subs.push(sub);
        }
        if (section) {
            section.body.push(line);
            if (sub) {
                sub.body.push(line);
            }
            if (!fence && source.id === "libraries") {
                const api = tableApi(line);
                for (const name of api?.names ?? []) {
                    if (!section.api.has(name)) {
                        section.api.set(name, `api-${name.toLowerCase()}`);
                    }
                }
            }
        } else {
            intro.push(line);
        }
    }
    source.intro = intro
        .filter((line) => !/^(Contents|Built in):/.test(line))
        .join("\n")
        .trim();
    source.anchors = new Map();
    for (const item of sections) {
        item.plain = stripMarkdown(item.body.join("\n"));
        for (const child of item.subs) {
            child.plain = stripMarkdown(child.body.join("\n"));
        }
        for (const child of item.subs) {
            source.anchors.set(child.slug, { section: item.slug, anchor: child.slug });
        }
    }
    for (const item of sections) {
        source.anchors.set(item.slug, { section: item.slug, anchor: null });
    }
    source.sections = sections;
    return source;
}

async function load() {
    if (!loading) {
        loading = Promise.all(SOURCES.map(async (source) => {
            const response = await fetch(`docs/${source.file}`, { cache: "no-store" });
            if (!response.ok) {
                throw new Error(`Cannot load ${source.file} (the server answered ${response.status}).`);
            }
            return parseSource(await response.text(), { ...source });
        })).then((sources) => {
            const index = [];
            for (const source of sources) {
                for (const section of source.sections) {
                    index.push({ source, section, anchor: null, title: section.title, text: section.plain });
                    for (const sub of section.subs) {
                        index.push({ source, section, anchor: sub.slug, title: sub.title, text: sub.plain });
                    }
                    for (const [name, anchor] of section.api) {
                        index.push({ source, section, anchor, title: name, text: section.title, api: true });
                    }
                }
            }
            return { sources, byId: new Map(sources.map((source) => [source.id, source])), index };
        }).catch((error) => {
            loading = null;
            throw error;
        });
    }
    return loading;
}

function sectionHref(source, section, anchor) {
    return `#/docs/${source.id}/${section.slug}${anchor ? `#${anchor}` : ""}`;
}

function targetHref(source, target) {
    return `#/docs/${source.id}/${target.section}${target.anchor ? `#${target.anchor}` : ""}`;
}

function linkResolver(source, docs) {
    return (url) => {
        if (url.startsWith("#")) {
            const target = source.anchors.get(url.slice(1));
            return target ? targetHref(source, target) : null;
        }
        if (/^(https?:|mailto:)/.test(url)) {
            return url;
        }
        const [file, anchor] = url.split("#");
        if (file === "tutorial.md" && !anchor) {
            return "#/learn";
        }
        const targetSource = docs.sources.find((item) => item.file === file);
        if (!targetSource) {
            if (file === "benchmarks.md") {
                return "#/benchmarks";
            }
            if (file === "linux-gui-notices.md") {
                return `/docs/${url}`;
            }
            if (/^\.\.\/(?:[\w.-]+\/)*[\w.-]+$/.test(file) && !file.slice(3).split("/").includes("..")) {
                const path = file.slice(3);
                const leaf = path.split("/").at(-1);
                const kind = leaf.includes(".") || leaf === "LICENSE" ? "blob" : "tree";
                return `${REPOSITORY}/${kind}/main/${path}${anchor ? `#${anchor}` : ""}`;
            }
            return null;
        }
        if (!anchor) {
            return `#/docs/${targetSource.id}`;
        }
        const target = targetSource.anchors.get(anchor);
        return target ? targetHref(targetSource, target) : `#/docs/${targetSource.id}`;
    };
}

function sideNav(docs, activeSource, activeSection) {
    const pages = GROUPS.map((group) => {
        const links = docs.sources.filter((source) => source.group === group).map((source) => {
            const active = source.id === activeSource;
            const current = active && !activeSection;
            const href = `#/docs/${source.id}`;
            const overview = `<a class="side-lesson${current ? ' active" aria-current="page' : ""}" href="${href}">${escapeHtml(source.title)}</a>`;
            if (!active) {
                return overview;
            }
            const topics = source.sections.map((section) => {
                const selected = section.slug === activeSection;
                return `<a class="side-lesson${selected ? ' active" aria-current="page' : ""}" href="${href}/${section.slug}">${escapeHtml(section.title)}</a>`;
            }).join("");
            return overview + `<div class="docs-topics">${topics}</div>`;
        }).join("");
        return `<section class="side-chapter"><h2>${group}</h2>${links}</section>`;
    }).join("");
    return `<a class="side-lesson${!activeSource ? ' active" aria-current="page' : ""}" href="#/docs">Documentation home</a>
        <a class="side-lesson${activeSource === "api" ? ' active" aria-current="page' : ""}" href="#/docs/api">Function index</a>${pages}`;
}

function searchResults(docs, query) {
    const normalized = query.toLowerCase().replace(/(\w)\(\)$/, "$1");
    const words = normalized.split(/\s+/);
    const matches = [];
    for (const item of docs.index) {
        const title = item.title.toLowerCase();
        const text = `${title} ${item.text.toLowerCase()}`;
        if (words.every((word) => text.includes(word))) {
            let rank = 3;
            if (title === normalized) {
                rank = 0;
            } else if (title.startsWith(normalized)) {
                rank = 1;
            } else if (title.includes(words[0])) {
                rank = 2;
            }
            matches.push({ item, rank });
        }
    }
    matches.sort((a, b) => a.rank - b.rank);
    if (matches.length === 0) {
        return '<p class="muted small docs-no-match">No matches.</p>';
    }
    return matches.slice(0, 30).map(({ item }) => {
        const group = item.anchor ? item.section.title : item.source.group;
        return `<a class="side-lesson docs-result" href="${sectionHref(item.source, item.section, item.anchor)}">
            <span>${escapeHtml(item.title)}</span><small>${escapeHtml(group)}</small></a>`;
    }).join("");
}

function setView(container, html, className) {
    container.className = `view ${className}`;
    container.innerHTML = html;
}

function mount(container, docs, html, sourceId, sectionSlug, anchor, title) {
    if (!container.isConnected) {
        return;
    }
    setView(container, `
        <aside class="side-nav docs-side" aria-label="Documentation navigation">
            <div class="docs-search">
                <input type="search" placeholder="Search the docs" aria-label="Search the documentation" autocomplete="off" spellcheck="false">
            </div>
            <details class="docs-navigation" open>
                <summary>Browse topics</summary>
                <div class="docs-side-list"></div>
            </details>
        </aside>
        <article class="lesson docs-article">${html}</article>`, "docs-view");
    document.title = `${title} · ${TITLE}`;
    const input = container.querySelector(".docs-search input");
    const list = container.querySelector(".docs-side-list");
    const navigation = container.querySelector(".docs-navigation");
    if (navigation && window.matchMedia("(max-width: 860px)").matches) {
        navigation.open = false;
    }
    const showTopics = () => {
        list.innerHTML = sideNav(docs, sourceId, sectionSlug);
        const current = list.querySelector("[aria-current]");
        if (current) {
            const active = current.getBoundingClientRect();
            const bounds = list.getBoundingClientRect();
            if (active.bottom > bounds.bottom) {
                list.scrollTop += active.top - bounds.top - 32;
            }
        }
    };
    showTopics();
    input.addEventListener("input", () => {
        const query = input.value.trim();
        if (query) {
            if (navigation) {
                navigation.open = true;
            }
            list.innerHTML = searchResults(docs, query);
            list.scrollTop = 0;
        } else {
            showTopics();
        }
    });
    input.addEventListener("keydown", (event) => {
        if (event.key === "Enter") {
            const first = list.querySelector("a");
            if (first) {
                location.hash = first.getAttribute("href");
            }
        } else if (event.key === "Escape") {
            input.value = "";
            showTopics();
            input.blur();
        }
    });
    window.scrollTo({ top: 0 });
    if (anchor) {
        requestAnimationFrame(() => {
            if (!container.isConnected) {
                return;
            }
            const target = document.getElementById(anchor);
            if (target) {
                target.closest("tr")?.classList.add("docs-current-row");
                target.scrollIntoView({ block: "start" });
            }
        });
    }
}

function overview(docs) {
    const groups = GROUPS.map((group) => {
        const links = docs.sources.filter((source) => source.group === group).map((source) =>
            `<div><dt><a href="#/docs/${source.id}">${escapeHtml(source.title)}</a></dt><dd>${escapeHtml(source.blurb)}</dd></div>`
        ).join("");
        return `<section><h2>${group}</h2><dl class="link-index">${links}</dl></section>`;
    }).join("");
    return `
        <h1>Documentation</h1>
        <div class="docs-directory">${groups}</div>`;
}

function sourcePage(docs, source) {
    const resolver = linkResolver(source, docs);
    const topics = source.sections.map((section) =>
        `<li><a href="#/docs/${source.id}/${section.slug}">${escapeHtml(section.title)}</a></li>`
    ).join("");
    return `
        <p class="crumb"><a href="#/docs">Documentation</a></p>
        <h1>${escapeHtml(source.title)}</h1>
        <div class="lesson-body">${renderMarkdown(source.intro, { link: resolver })}</div>
        <h2 class="docs-contents-title">Contents</h2>
        <ul class="docs-topic-list">${topics}</ul>`;
}

function apiPage(docs) {
    const entries = docs.index.filter((entry) => entry.api).sort((a, b) => a.title.localeCompare(b.title, "en"));
    const groups = new Map();
    for (const entry of entries) {
        const letter = entry.title[0].toUpperCase();
        if (!groups.has(letter)) {
            groups.set(letter, []);
        }
        groups.get(letter).push(entry);
    }
    const sections = Array.from(groups, ([letter, items]) => `
        <section class="api-section">
            <h2 id="index-${letter.toLowerCase()}">${letter}</h2>
            <ul>${items.map((entry) => `<li>
                <a href="${sectionHref(entry.source, entry.section, entry.anchor)}"><code>${escapeHtml(entry.title)}</code></a>
                <span>${escapeHtml(entry.section.title)}</span>
            </li>`).join("")}</ul>
        </section>`).join("");
    const letters = Array.from(groups.keys(), (letter) =>
        `<a href="#/docs/api#index-${letter.toLowerCase()}">${letter}</a>`).join("");
    return `<p class="crumb"><a href="#/docs">Documentation</a></p>
        <h1>Function index</h1>
        <p class="lead">Find a function by name or browse the <a class="text-link" href="#/docs/libraries">library reference</a> by import.</p>
        <nav class="docs-toc" aria-label="Index letters">${letters}</nav>
        <div class="lesson-body api-list">${sections}</div>`;
}

function sectionPage(docs, source, section) {
    const resolver = linkResolver(source, docs);
    const index = source.sections.indexOf(section);
    const previous = source.sections[index - 1];
    const next = source.sections[index + 1];
    const toc = section.subs.length ? `<nav class="docs-toc" aria-label="On this page">
        <span>On this page</span>
        ${section.subs.map((sub) => `<a href="${sectionHref(source, section, sub.slug)}">${escapeHtml(sub.title)}</a>`).join("")}
    </nav>` : "";
    const before = previous
        ? `<a class="button" href="#/docs/${source.id}/${previous.slug}">${escapeHtml(previous.title)}</a>`
        : `<a class="button" href="#/docs/${source.id}">Overview</a>`;
    const after = next
        ? `<a class="button" href="#/docs/${source.id}/${next.slug}">${escapeHtml(next.title)}</a>`
        : "";
    return `
        <p class="crumb"><a href="#/docs">Documentation</a> · <a href="#/docs/${source.id}">${escapeHtml(source.title)}</a></p>
        <h1>${escapeHtml(section.title)}</h1>
        ${toc}
        <div class="lesson-body">${renderMarkdown(section.body.join("\n"), { link: resolver, tableAnchors: source.id === "libraries" })}</div>
        <nav class="lesson-nav" aria-label="Adjacent topics">${before}<span class="spacer"></span>${after}</nav>`;
}

export async function renderDocs(container, sourceId, sectionSlug, anchor) {
    const version = ++renderVersion;
    setView(container, '<article class="lesson docs-article"><p class="muted">Loading documentation…</p></article>', "docs-view");
    let docs;
    try {
        docs = await load();
    } catch (error) {
        if (version === renderVersion && container.isConnected) {
            setView(container, `<article class="lesson docs-article">
                <h1>The documentation is not available</h1>
                <div class="note">${escapeHtml(error.message)} Start <code>./website/start.sh</code> on Linux or <code>.\\website\\start.ps1</code> on Windows, then reload.</div>
            </article>`, "docs-view");
            document.title = `Documentation · ${TITLE}`;
        }
        return;
    }
    if (version !== renderVersion || !container.isConnected) {
        return;
    }
    if (!sourceId) {
        mount(container, docs, overview(docs), null, null, null, "Documentation");
        return;
    }
    if (sourceId === "api") {
        mount(container, docs, apiPage(docs), "api", null, anchor, "Function index");
        return;
    }
    const source = docs.byId.get(sourceId);
    if (!source) {
        location.replace("#/docs");
        return;
    }
    if (!sectionSlug) {
        mount(container, docs, sourcePage(docs, source), source.id, null, null, source.title);
        return;
    }
    const section = source.sections.find((item) => item.slug === sectionSlug);
    if (!section) {
        location.replace(`#/docs/${source.id}`);
        return;
    }
    mount(container, docs, sectionPage(docs, source, section), source.id, section.slug, anchor, `${section.title} · ${source.title}`);
}
