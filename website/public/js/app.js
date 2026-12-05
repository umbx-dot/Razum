import { Editor } from "./editor.js";
import { renderMarkdown } from "./markdown.js";
import { runCode, checkCode, serverOnline, parseErrors, normalizeOutput } from "./api.js";
import { store } from "./store.js";
import { loadLessons } from "./lessons.js";
import { renderDocs } from "./docs.js";
import { renderBenchmarks } from "./benchmarks.js";
import { escapeHtml, highlight } from "./highlight.js";

let app = document.getElementById("app");
const PLAYGROUND_START = `import stdio;

int main() {
    print("Hello from the playground!");
    return 0;
}
`;
let course = null;
let courseRequest = null;
let activePage = "home";
let online = true;

function $(selector, root = document) {
    return root.querySelector(selector);
}

function toast(message, kind = "info") {
    const element = document.createElement("div");
    element.className = `toast toast-${kind}`;
    element.textContent = message;
    $("#toasts").appendChild(element);
    requestAnimationFrame(() => element.classList.add("visible"));
    setTimeout(() => {
        element.classList.remove("visible");
        setTimeout(() => element.remove(), 400);
    }, 2600);
}

function confirmAction(message) {
    return window.confirm(message);
}

function applyTheme() {
    const theme = store.state.theme;
    const dark = theme === "dark" || (theme === "auto" && window.matchMedia("(prefers-color-scheme: dark)").matches);
    document.documentElement.dataset.theme = dark ? "dark" : "light";
    $("#theme-toggle").title = `Theme: ${theme}`;
    $("#theme-toggle").setAttribute("aria-label", `Switch theme. Current theme: ${theme}`);
    $("#theme-toggle").textContent = theme === "auto" ? "Auto" : dark ? "Dark" : "Light";
}

function updateProgress() {
    const done = course.lessons.filter((lesson) => store.isDone(lesson.id)).length;
    const total = course.lessons.length;
    $("#progress-fill").style.width = `${(done / total) * 100}%`;
    $("#progress-text").textContent = `${done} / ${total}`;
}

function setActiveNav(name) {
    const titles = { home: "Razum programming language", learn: "Learn · Razum", playground: "Playground · Razum", benchmarks: "Benchmarks · Razum" };
    document.title = titles[name] || "Razum";
    activePage = name;
    $("#course-progress").hidden = name !== "learn" || course === null;
    $("#offline").hidden = online || (name !== "learn" && name !== "playground");
    for (const link of document.querySelectorAll("[data-nav]")) {
        const active = link.dataset.nav === name;
        link.classList.toggle("active", active);
        if (active) {
            link.setAttribute("aria-current", "page");
        } else {
            link.removeAttribute("aria-current");
        }
    }
}

function nextUnfinished() {
    return course.lessons.find((lesson) => !store.isDone(lesson.id)) || course.lessons[course.lessons.length - 1];
}

function statusIcon(lesson) {
    if (store.isDone(lesson.id)) {
        return '<span class="status done" title="Done">✓</span>';
    }
    if (store.isSkipped(lesson.id)) {
        return '<span class="status skipped" title="Skipped">↷</span>';
    }
    return '<span class="status todo"></span>';
}

function show(html, className) {
    app.className = `view ${className}`;
    app.innerHTML = html;
    window.scrollTo({ top: 0 });
}

function renderHome() {
    setActiveNav("home");
    const example = `import stdio;

int main() {
    print("Hello from Razum");
    return 0;
}`;
    show(`
        <header class="language-intro">
            <div class="language-title">
                <h1>Razum</h1>
                <p class="language-subtitle">A systems language for x86-64.</p>
            </div>
            <div class="language-description">
                <p>Write C-like code for native Windows and Linux programs. Razum has fixed-width types, explicit memory management, and a standard library for files, networking, and threads.</p>
                <div class="home-actions">
                    <a class="button primary" href="#/docs/install">Install Razum</a>
                    <a class="text-link" href="#/docs/language">Language reference</a>
                </div>
            </div>
        </header>
        <div class="home-body">
            <section class="home-example" aria-labelledby="first-program">
                <h2 id="first-program">Your first program</h2>
                <div class="example-file">
                    <div class="example-caption"><span>hello.rz</span><a href="#/playground">Open Playground</a></div>
                    <pre class="code-block rz"><code>${highlight(example)}</code></pre>
                </div>
                <pre class="code-block example-command"><code><span aria-hidden="true">$ </span>rzc hello.rz --run
Hello from Razum</code></pre>
            </section>
            <nav class="home-index" aria-labelledby="documentation-index">
                <h2 id="documentation-index">Documentation</h2>
                <dl class="link-index">
                    <div><dt><a href="#/learn">Tutorial</a></dt><dd>Work through examples and checked exercises.</dd></div>
                    <div><dt><a href="#/docs/libraries">Standard library</a></dt><dd>Look up functions, types, and return values.</dd></div>
                    <div><dt><a href="#/docs/projects">Projects and packages</a></dt><dd>Set up <code>razum.toml</code> and build shared libraries.</dd></div>
                    <div><dt><a href="#/docs/cli">Command-line reference</a></dt><dd>Compiler flags and project commands.</dd></div>
                </dl>
            </nav>
        </div>
        <footer class="home-links" aria-label="Project links">
            <a href="https://github.com/umbx-dot/Razum">Source on GitHub</a>
            <a href="https://github.com/umbx-dot/Razum/releases">Releases</a>
            <a href="#/benchmarks">Benchmarks</a>
            <a href="https://github.com/umbx-dot/Razum/blob/main/LICENSE">MIT license</a>
        </footer>`, "home-view landing-view");
}

function renderCourse() {
    setActiveNav("learn");
    const last = course.lessons.find((item) => item.id === store.state.last);
    const resume = last && !store.isDone(last.id) ? last : nextUnfinished();
    const chapters = course.chapters.map((chapter) => {
        const done = chapter.lessons.filter((lesson) => store.isDone(lesson.id)).length;
        return `<a class="chapter-card" href="#/learn/${chapter.lessons[0].id}">
            <div class="chapter-head"><h3>${escapeHtml(chapter.title)}</h3><span>${done} / ${chapter.lessons.length}</span></div>
            <div class="meter"><span style="width:${(done / chapter.lessons.length) * 100}%"></span></div>
            <ol>${chapter.lessons.map((lesson) => `<li>${statusIcon(lesson)}${escapeHtml(lesson.title)}</li>`).join("")}</ol>
        </a>`;
    }).join("");
    show(`
        <header class="course-intro">
            <h1>Learn Razum</h1>
            <p class="lead">Run the example first. Then try changing one thing and check what happens. Every exercise has a hint, and your work is saved in this browser.</p>
            <a class="button primary" href="#/learn/${resume.id}">${last ? `Continue with ${escapeHtml(resume.title)}` : "Start the course"}</a>
        </header>
        <section class="chapters">${chapters}</section>
        <section class="home-footer">
            <button class="button subtle" id="reset-all">Reset all progress</button>
        </section>`, "home-view");
    $("#reset-all").addEventListener("click", () => {
        if (confirmAction("Reset all progress and saved lesson code? Playground snippets are kept.")) {
            store.resetAll();
            updateProgress();
            renderCourse();
            toast("Progress reset");
        }
    });
}

function outputHtml(result) {
    if (result.error) {
        return `<div class="out-status error">${escapeHtml(result.error)}</div>`;
    }
    const compile = result.compile;
    if (compile.exit_code !== 0 || !result.run) {
        const errors = parseErrors(compile.output);
        return `<div class="out-status error">${errors.length} error${errors.length === 1 ? "" : "s"}${compile.timed_out ? " (the compiler took too long)" : ""}</div>
            <ul class="error-list">${errors.map((error) => `<li data-line="${error.line}" data-column="${error.column}">
                ${error.line ? `<span class="where">line ${error.line}</span>` : ""}${escapeHtml(error.message)}</li>`).join("")}</ul>`;
    }
    const run = result.run;
    const notes = [];
    if (run.timed_out) {
        notes.push("stopped after 5 seconds");
    }
    if (run.truncated) {
        notes.push("output cut at 64 KB");
    }
    return `<div class="out-status ${run.exit_code === 0 && !run.timed_out ? "ok" : "warn"}">
            exit code ${run.exit_code} · compiled in ${compile.milliseconds} ms · ran in ${run.milliseconds} ms${notes.length ? ` · ${notes.join(", ")}` : ""}
        </div>
        <pre class="out-text">${escapeHtml(run.output.replace(/\r/g, "")) || '<span class="muted">(no output)</span>'}</pre>`;
}

function errorsFromResult(result) {
    if (!result || result.error || !result.compile || result.compile.exit_code === 0) {
        return [];
    }
    return parseErrors(result.compile.output).filter((error) => error.line > 0 && /main\.rz$/.test(error.file));
}

function createWorkspace(host, options) {
    host.innerHTML = `
        <div class="workspace-bar">
            <span class="file-name">${escapeHtml(options.fileName || "main.rz")}</span>
            <span class="live-status" aria-live="polite"></span>
            <span class="spacer"></span>
            ${options.compilerTarget ? `<select class="compiler-target" aria-label="Compiler target">
                <option value="default">Default</option>
                <option value="portable">Optimize (-O)</option>
                <option value="znver3">Zen 3</option>
            </select>` : ""}
            ${options.extraButtons || ""}
            <button class="button primary" data-action="run" title="Run (Ctrl+Enter)" aria-label="Run (Ctrl+Enter)"><span class="run-icon">▶</span> Run</button>
        </div>
        <div class="editor-host"></div>
        <details class="input-box"${options.input ? " open" : ""}>
            <summary>Program input</summary>
            <textarea spellcheck="false" placeholder="What read_int and read_input read, one value per line"></textarea>
        </details>
        <div class="output" aria-live="polite"><div class="out-status muted">Press Run or Ctrl+Enter.</div></div>`;
    const inputBox = $(".input-box textarea", host);
    inputBox.value = options.input || "";
    inputBox.addEventListener("input", () => options.onInput && options.onInput(inputBox.value));
    const output = $(".output", host);
    const liveStatus = $(".live-status", host);
    const runButton = $('[data-action="run"]', host);
    const compilerTarget = $(".compiler-target", host);
    if (compilerTarget) {
        compilerTarget.value = options.compilerTarget;
        compilerTarget.addEventListener("change", () => options.onTarget(compilerTarget.value));
    }
    let checkTimer = null;
    let checkVersion = 0;
    const workspace = {
        editor: null,
        output,
        get input() {
            return inputBox.value;
        },
        get target() {
            return compilerTarget?.value || "default";
        },
        async run() {
            if (!online) {
                toast("The razum server is not running", "error");
                return null;
            }
            runButton.disabled = true;
            runButton.classList.add("busy");
            output.classList.add("loading");
            let result;
            try {
                result = await runCode(workspace.editor.value, inputBox.value, workspace.target);
            } catch {
                result = { error: "Cannot reach the razum server." };
            }
            runButton.disabled = false;
            runButton.classList.remove("busy");
            output.classList.remove("loading");
            output.innerHTML = outputHtml(result);
            workspace.editor.setDiagnostics(errorsFromResult(result));
            for (const item of output.querySelectorAll(".error-list li")) {
                item.addEventListener("click", () => workspace.editor.revealLine(Number(item.dataset.line), Number(item.dataset.column)));
            }
            output.classList.remove("flash");
            void output.offsetWidth;
            output.classList.add("flash");
            return result;
        },
        scheduleCheck() {
            clearTimeout(checkTimer);
            liveStatus.textContent = "";
            liveStatus.className = "live-status";
            checkTimer = setTimeout(async () => {
                if (!online) {
                    return;
                }
                const version = ++checkVersion;
                const code = workspace.editor.value;
                try {
                    const result = await checkCode(code);
                    if (version !== checkVersion || code !== workspace.editor.value || !result.check) {
                        return;
                    }
                    const errors = parseErrors(result.check.output).filter((error) => error.line > 0 && /main\.rz$/.test(error.file));
                    workspace.editor.setDiagnostics(errors);
                    liveStatus.textContent = errors.length ? `${errors.length} error${errors.length === 1 ? "" : "s"}` : "no errors";
                    liveStatus.className = `live-status ${errors.length ? "bad" : "good"}`;
                } catch {
                    return;
                }
            }, 700);
        },
    };
    workspace.editor = new Editor($(".editor-host", host), {
        value: options.code,
        onRun: () => workspace.run(),
        onSave: () => options.onSave && options.onSave(),
        onChange: (text) => {
            if (options.onCode) {
                options.onCode(text);
            }
            workspace.scheduleCheck();
        },
    });
    runButton.addEventListener("click", () => workspace.run());
    workspace.scheduleCheck();
    return workspace;
}

function sidebarHtml(active) {
    return course.chapters.map((chapter) => `
        <div class="side-chapter">
            <h4>${escapeHtml(chapter.title)}</h4>
            ${chapter.lessons.map((lesson) => `<a class="side-lesson${lesson.id === active.id ? " active" : ""}" href="#/learn/${lesson.id}">
                ${statusIcon(lesson)}<span class="side-number">${lesson.number}</span><span>${escapeHtml(lesson.title)}</span></a>`).join("")}
        </div>`).join("");
}

function testReport(failure) {
    return `<div class="verdict fail">
        <strong>Not yet.</strong> ${failure.message ? escapeHtml(failure.message) : ""}
        ${failure.test ? `
            ${failure.test.input ? `<div class="compare-input"><span>Input</span><pre>${escapeHtml(failure.test.input)}</pre></div>` : ""}
            <div class="compare">
                <div><span>Expected</span><pre>${escapeHtml(failure.test.expected)}</pre></div>
                <div><span>Your program</span><pre>${escapeHtml(failure.got)}</pre></div>
            </div>` : ""}
    </div>`;
}

async function checkTask(lesson, workspace, verdict, button) {
    const code = workspace.editor.value;
    for (const requirement of lesson.requires) {
        if (!requirement.pattern.test(code)) {
            verdict.innerHTML = testReport({ message: requirement.message });
            return;
        }
    }
    button.disabled = true;
    button.classList.add("busy");
    verdict.innerHTML = '<div class="verdict pending">Checking…</div>';
    let failure = null;
    for (const test of lesson.tests) {
        let result;
        try {
            result = await runCode(code, test.input);
        } catch {
            failure = { message: "Cannot reach the razum server." };
            break;
        }
        if (result.error) {
            failure = { message: result.error };
            break;
        }
        if (result.compile.exit_code !== 0 || !result.run) {
            workspace.output.innerHTML = outputHtml(result);
            workspace.editor.setDiagnostics(errorsFromResult(result));
            failure = { message: "The program did not compile. Select an error under the editor to find its line." };
            break;
        }
        const got = normalizeOutput(result.run.output);
        const stopped = result.run.timed_out ? "The program ran for more than 5 seconds." :
            result.run.exit_code !== 0 ? `The program stopped with exit code ${result.run.exit_code}.` : "";
        if (stopped || got !== test.expected) {
            failure = { test, got, message: stopped };
            break;
        }
    }
    button.disabled = false;
    button.classList.remove("busy");
    if (failure) {
        verdict.innerHTML = testReport(failure);
        return;
    }
    store.complete(lesson.id);
    updateProgress();
    $(".side-nav").innerHTML = sidebarHtml(lesson);
    const next = course.lessons[lesson.number];
    verdict.innerHTML = `<div class="verdict pass"><strong>Solved!</strong> ${lesson.tests.length > 1 ? `All ${lesson.tests.length} checks pass.` : "The output is exactly right."}
        ${next ? `<a class="button primary" href="#/learn/${next.id}">Next: ${escapeHtml(next.title)} →</a>` : '<a class="button primary" href="#/">Back to the start</a>'}</div>`;
}

function renderLesson(lesson) {
    setActiveNav("learn");
    store.setLast(lesson.id);
    const previous = course.lessons[lesson.number - 2];
    const next = course.lessons[lesson.number];
    const hasTask = Boolean(lesson.task);
    show(`
        <aside class="side-nav" aria-label="Lessons">${sidebarHtml(lesson)}</aside>
        <article class="lesson">
            <p class="crumb">${escapeHtml(lesson.chapter)} · Lesson ${lesson.number} of ${course.lessons.length}</p>
            <h1>${escapeHtml(lesson.title)}</h1>
            <div class="lesson-body">${renderMarkdown(lesson.body)}</div>
            ${hasTask ? `
            <section class="task-card">
                <h2><span class="task-badge">Task</span></h2>
                <div class="task-text">${renderMarkdown(lesson.task)}</div>
                <div class="task-actions">
                    <button class="button primary" data-action="check">Check my solution</button>
                    ${lesson.hints.length ? '<button class="button" data-action="hint" aria-controls="lesson-hints" aria-expanded="false">Show a hint</button>' : ""}
                    ${lesson.solution ? '<button class="button subtle" data-action="solution">Show solution</button>' : ""}
                </div>
                <div class="hint-box" id="lesson-hints" aria-live="polite" hidden>
                    ${lesson.hints.map((hint) => `<div hidden>${renderMarkdown(hint)}</div>`).join("")}
                </div>
                <div class="solution-box" hidden>
                    <pre class="code-block rz"><code>${highlight(lesson.solution || "")}</code></pre>
                    <button class="button" data-action="use-solution">Put it in the editor</button>
                </div>
                <div class="task-verdict" role="status"></div>
            </section>` : `
            <section class="task-card">
                <div class="task-text"><p>No task here: try anything you like in the editor.</p></div>
                <div class="task-actions"><button class="button primary" data-action="finish">Mark as done</button></div>
            </section>`}
            <nav class="lesson-nav">
                ${previous ? `<a class="button" href="#/learn/${previous.id}">← ${escapeHtml(previous.title)}</a>` : '<span></span>'}
                <span class="spacer"></span>
                <button class="button subtle" data-action="reset">Reset this lesson</button>
                ${next ? `<button class="button subtle" data-action="skip">Skip</button>
                <a class="button" href="#/learn/${next.id}">${escapeHtml(next.title)} →</a>` : ""}
            </nav>
        </article>
        <section class="workspace"></section>`, "lesson-view");
    const workspace = createWorkspace($(".workspace"), {
        code: store.code(lesson.id, lesson.starter || ""),
        input: store.input(lesson.id, lesson.input ? lesson.input + "\n" : ""),
        onCode: (text) => store.setCode(lesson.id, text),
        onInput: (text) => store.setInput(lesson.id, text),
        onSave: () => toast("Saved in this browser"),
    });
    const verdict = $(".task-verdict");
    let hintsShown = 0;
    app.addEventListener("click", (event) => {
        const action = event.target.closest("[data-action]")?.dataset.action;
        if (!action) {
            return;
        }
        if (action === "check") {
            checkTask(lesson, workspace, verdict, event.target.closest("button"));
        } else if (action === "hint") {
            const box = $("#lesson-hints");
            hintsShown = hintsShown === lesson.hints.length ? 0 : hintsShown + 1;
            box.hidden = hintsShown === 0;
            Array.from(box.children).forEach((hint, index) => {
                hint.hidden = index >= hintsShown;
            });
            const button = event.target.closest("button");
            button.setAttribute("aria-expanded", String(!box.hidden));
            button.textContent = box.hidden ? "Show a hint" : hintsShown < lesson.hints.length ? "Show next hint" : "Hide hints";
        } else if (action === "solution") {
            $(".solution-box").hidden = !$(".solution-box").hidden;
        } else if (action === "use-solution") {
            if (confirmAction("Replace your code with the solution?")) {
                workspace.editor.value = lesson.solution;
                store.setCode(lesson.id, lesson.solution);
                workspace.scheduleCheck();
            }
        } else if (action === "reset") {
            if (confirmAction("Reset this lesson? Your code goes back to the start and the lesson is no longer marked done.")) {
                store.resetLesson(lesson.id);
                updateProgress();
                resetView();
                renderLesson(lesson);
                toast("Lesson reset");
            }
        } else if (action === "skip") {
            store.skip(lesson.id);
            location.hash = `#/learn/${next.id}`;
        } else if (action === "finish") {
            store.complete(lesson.id);
            updateProgress();
            $(".side-nav").innerHTML = sidebarHtml(lesson);
            toast(next ? "Lesson marked as done" : "Course complete", "success");
        }
    });
    $(".side-lesson.active")?.scrollIntoView({ block: "nearest" });
}

function renderPlayground() {
    setActiveNav("playground");
    if (store.snippets().length === 0) {
        store.saveSnippet({ id: `s${Date.now()}`, name: "hello.rz", code: PLAYGROUND_START, input: "" });
    }
    const snippets = store.snippets();
    const active = snippets.find((item) => item.id === store.state.snippet) || snippets[0];
    show(`
        <aside class="snippets">
            <div class="snippets-head"><h3>Your programs</h3><button class="button small" data-action="new">+ New</button></div>
            <ul>${snippets.map((item) => `<li class="${item.id === active.id ? "active" : ""}" data-id="${item.id}">
                <span>${escapeHtml(item.name)}</span><button class="icon-button" data-action="delete" data-id="${item.id}" title="Delete">✕</button></li>`).join("")}</ul>
            <p class="muted small">Saved in this browser.</p>
        </aside>
        <section class="workspace playground"></section>`, "playground-view");
    const workspace = createWorkspace($(".workspace"), {
        fileName: active.name,
        code: active.code,
        input: active.input,
        compilerTarget: active.target || "default",
        extraButtons: '<button class="button" data-action="download" title="Download as a .rz file">Download</button>',
        onCode: (text) => store.saveSnippet({ ...active, code: text, input: workspace.input, target: workspace.target }),
        onInput: (text) => store.saveSnippet({ ...active, input: text, code: workspace.editor.value, target: workspace.target }),
        onTarget: (target) => store.saveSnippet({ ...active, target, code: workspace.editor.value, input: workspace.input }),
        onSave: () => toast("Saved in this browser"),
    });
    app.addEventListener("click", (event) => {
        const target = event.target.closest("[data-action], li[data-id]");
        if (!target) {
            return;
        }
        const action = target.dataset.action;
        if (action === "new") {
            const name = (window.prompt("Name of the new program", "program.rz") || "").trim();
            if (name) {
                store.saveSnippet({ id: `s${Date.now()}`, name: name.endsWith(".rz") ? name : `${name}.rz`, code: PLAYGROUND_START, input: "" });
                resetView();
                renderPlayground();
            }
        } else if (action === "delete") {
            event.stopPropagation();
            const item = snippets.find((snippet) => snippet.id === target.dataset.id);
            if (item && confirmAction(`Delete ${item.name}?`)) {
                store.deleteSnippet(item.id);
                resetView();
                renderPlayground();
            }
        } else if (action === "download") {
            const blob = new Blob([workspace.editor.value], { type: "text/plain" });
            const link = document.createElement("a");
            link.href = URL.createObjectURL(blob);
            link.download = active.name;
            link.click();
            URL.revokeObjectURL(link.href);
        } else if (!action && target.dataset.id && target.dataset.id !== active.id) {
            store.selectSnippet(target.dataset.id);
            resetView();
            renderPlayground();
        }
    });
}

async function route() {
    const raw = location.hash.replace(/^#\/?/, "");
    const [path, anchor] = raw.split("#");
    const [page, id, sub] = path.split("/");
    if (page === "learn") {
        if (course === null) {
            const view = app;
            setActiveNav("learn");
            show('<h1>Learn Razum</h1><p role="status">Loading lessons…</p>', "home-view");
            try {
                courseRequest ??= loadLessons();
                course = await courseRequest;
            } catch {
                courseRequest = null;
                if (view.isConnected) {
                    show('<h1>Learn Razum</h1><p role="status">The lessons could not be loaded. Reload to try again.</p>', "home-view");
                }
                return;
            }
            if (!view.isConnected) {
                return;
            }
        }
        updateProgress();
        const lesson = course.lessons.find((item) => item.id === id);
        if (lesson) {
            renderLesson(lesson);
        } else {
            renderCourse();
        }
    } else if (page === "docs") {
        setActiveNav("docs");
        renderDocs(app, id, sub, anchor);
    } else if (page === "benchmarks") {
        setActiveNav("benchmarks");
        renderBenchmarks(app, anchor);
    } else if (page === "playground") {
        renderPlayground();
    } else {
        renderHome();
    }
}

function resetView() {
    const fresh = app.cloneNode(false);
    app.replaceWith(fresh);
    app = fresh;
}

function start() {
    applyTheme();
    window.matchMedia("(prefers-color-scheme: dark)").addEventListener("change", applyTheme);
    $(".skip-link").addEventListener("click", (event) => {
        event.preventDefault();
        app.focus({ preventScroll: true });
        app.scrollIntoView({ block: "start" });
    });
    $("#theme-toggle").addEventListener("click", () => {
        const order = ["auto", "light", "dark"];
        store.setTheme(order[(order.indexOf(store.state.theme) + 1) % order.length]);
        applyTheme();
    });
    serverOnline().then((available) => {
        online = available;
        $("#offline").hidden = online || (activePage !== "learn" && activePage !== "playground");
    });
    window.addEventListener("hashchange", () => {
        resetView();
        route();
    });
    route();
}

start();
