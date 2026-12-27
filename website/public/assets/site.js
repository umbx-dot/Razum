(function () {
  const RZ_KW = new Set([
    "import", "func", "type", "struct", "enum", "const", "var",
    "if", "else", "for", "switch", "case", "default", "break",
    "continue", "return", "defer", "go", "range", "in", "new",
    "free", "sizeof", "export", "extern", "asm", "program",
    "true", "false", "nil", "panic", "len", "clone", "make"
  ]);

  const RZ_TYPES = new Set([
    "int", "float", "string", "bool", "byte", "char", "error", "void",
    "i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64", "f32", "f64"
  ]);

  const RZ_PKGS = new Set([
    "os", "fmt", "net", "http", "threads", "crypt", "json", "math",
    "text", "time", "array", "archive", "process", "gui", "android",
    "stdio", "program"
  ]);

  const SH_CMDS = new Set([
    "git", "cd", "cmake", "rz", "rzc", "bash", "python3", "npx", "code",
    "curl", "tar", "mkdir", "chmod", "export", "ls", "file", "readelf",
    "wine", "node", "vercel"
  ]);

  function esc(s) {
    return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
  }

  function highlightRazum(src) {
    let out = "";
    let i = 0;
    const n = src.length;
    while (i < n) {
      const ch = src[i];
      if (ch === "/" && src[i + 1] === "/") {
        let j = i;
        while (j < n && src[j] !== "\n") j++;
        out += '<span class="tok-comment">' + esc(src.slice(i, j)) + "</span>";
        i = j;
        continue;
      }
      if ((ch === "f" || ch === "r") && src[i + 1] === '"') {
        let j = i + 2;
        while (j < n && src[j] !== '"') {
          if (src[j] === "\\" && ch === "f") j++;
          j++;
        }
        if (j < n) j++;
        out += '<span class="tok-str">' + esc(src.slice(i, j)) + "</span>";
        i = j;
        continue;
      }
      if (ch === '"') {
        let j = i + 1;
        while (j < n && src[j] !== '"') {
          if (src[j] === "\\") j++;
          j++;
        }
        if (j < n) j++;
        out += '<span class="tok-str">' + esc(src.slice(i, j)) + "</span>";
        i = j;
        continue;
      }
      if (ch >= "0" && ch <= "9") {
        let j = i;
        while (j < n && /[0-9a-fA-FxXbB_.]/.test(src[j])) j++;
        out += '<span class="tok-num">' + esc(src.slice(i, j)) + "</span>";
        i = j;
        continue;
      }
      if (/[a-zA-Z_]/.test(ch)) {
        let j = i + 1;
        while (j < n && /[a-zA-Z0-9_]/.test(src[j])) j++;
        const word = src.slice(i, j);
        let k = j;
        while (k < n && src[k] === " ") k++;
        if (RZ_KW.has(word)) {
          out += '<span class="tok-kw">' + esc(word) + "</span>";
        } else if (RZ_TYPES.has(word)) {
          out += '<span class="tok-type">' + esc(word) + "</span>";
        } else if (RZ_PKGS.has(word) && src[j] === ".") {
          out += '<span class="tok-pkg">' + esc(word) + "</span>";
        } else if (src[k] === "(") {
          out += '<span class="tok-fn">' + esc(word) + "</span>";
        } else if (/^[A-Z][a-zA-Z0-9_]*$/.test(word)) {
          out += '<span class="tok-type">' + esc(word) + "</span>";
        } else {
          out += esc(word);
        }
        i = j;
        continue;
      }
      out += esc(ch);
      i++;
    }
    return out;
  }

  function highlightShell(src) {
    return src.split("\n").map(function (line) {
      let out = "";
      let i = 0;
      const n = line.length;
      let firstWord = true;
      while (i < n) {
        const ch = line[i];
        if (ch === "#") {
          out += '<span class="tok-comment">' + esc(line.slice(i)) + "</span>";
          break;
        }
        if (ch === '"' || ch === "'") {
          let j = i + 1;
          while (j < n && line[j] !== ch) {
            if (line[j] === "\\" && ch === '"') j++;
            j++;
          }
          if (j < n) j++;
          out += '<span class="tok-str">' + esc(line.slice(i, j)) + "</span>";
          i = j;
          firstWord = false;
          continue;
        }
        if (ch === "$") {
          let j = i + 1;
          while (j < n && /[a-zA-Z0-9_:{}.]/.test(line[j])) j++;
          out += '<span class="tok-num">' + esc(line.slice(i, j)) + "</span>";
          i = j;
          firstWord = false;
          continue;
        }
        if (/\s/.test(ch)) {
          out += ch;
          i++;
          continue;
        }
        let j = i;
        while (j < n && !/\s/.test(line[j]) && line[j] !== '"' && line[j] !== "'") j++;
        const tok = line.slice(i, j);
        if (tok === "&&" || tok === "||" || tok === "|") {
          out += '<span class="tok-kw">' + esc(tok) + "</span>";
          firstWord = true;
        } else if (firstWord && (SH_CMDS.has(tok) || tok.startsWith("./") || tok.startsWith(".\\"))) {
          out += '<span class="tok-cmd">' + esc(tok) + "</span>";
          firstWord = false;
        } else if (tok.startsWith("-")) {
          out += '<span class="tok-flag">' + esc(tok) + "</span>";
          firstWord = false;
        } else {
          out += esc(tok);
          firstWord = false;
        }
        i = j;
      }
      return out;
    }).join("\n");
  }

  function highlightToml(src) {
    return src.split("\n").map(function (line) {
      const trimmed = line.trim();
      if (trimmed.startsWith("#")) {
        return '<span class="tok-comment">' + esc(line) + "</span>";
      }
      if (trimmed.startsWith("[")) {
        return '<span class="tok-kw">' + esc(line) + "</span>";
      }
      const eq = line.indexOf("=");
      if (eq > 0) {
        const k = line.slice(0, eq);
        const v = line.slice(eq + 1);
        const hv = v.replace(/"[^"]*"/g, function (m) {
          return '<span class="tok-str">' + esc(m) + "</span>";
        }).replace(/\b(true|false)\b/g, '<span class="tok-num">$1</span>');
        return '<span class="tok-type">' + esc(k) + "</span>=" + hv;
      }
      return esc(line);
    }).join("\n");
  }

  window.highlightRazum = highlightRazum;

  function applyTheme(theme) {
    document.documentElement.setAttribute("data-theme", theme);
    try { localStorage.setItem("razum-theme", theme); } catch (_) {}
    const btn = document.getElementById("theme-toggle");
    if (btn) btn.textContent = theme === "dark" ? "Light" : "Dark";
  }

  const saved = (function () {
    try { return localStorage.getItem("razum-theme"); } catch (_) { return null; }
  })();
  applyTheme(saved || "light");

  let searchData = null;
  async function loadSearch() {
    if (searchData) return searchData;
    try {
      const r = await fetch("/assets/search-index.json");
      if (r.ok) searchData = await r.json();
    } catch (_) {}
    return searchData || [];
  }

  document.addEventListener("DOMContentLoaded", function () {
    const btn = document.getElementById("theme-toggle");
    if (btn) {
      btn.textContent = document.documentElement.getAttribute("data-theme") === "dark" ? "Light" : "Dark";
      btn.addEventListener("click", function () {
        const cur = document.documentElement.getAttribute("data-theme");
        applyTheme(cur === "dark" ? "light" : "dark");
      });
    }

    document.querySelectorAll("pre code").forEach(function (el) {
      const cls = el.className || "";
      const txt = el.textContent || "";
      if (cls.indexOf("lang-razum") >= 0) {
        el.innerHTML = highlightRazum(txt);
      } else if (cls.indexOf("lang-bash") >= 0 || cls.indexOf("lang-sh") >= 0 || cls.indexOf("lang-powershell") >= 0) {
        el.innerHTML = highlightShell(txt);
      } else if (cls.indexOf("lang-toml") >= 0) {
        el.innerHTML = highlightToml(txt);
      }
    });

    document.querySelectorAll("pre").forEach(function (pre) {
      if (pre.classList.contains("editor-hl") || pre.classList.contains("out-pre")) return;
      if (pre.parentElement && (pre.parentElement.classList.contains("code-box") || pre.parentElement.classList.contains("sig-box"))) return;
      const wrap = document.createElement("div");
      wrap.className = "code-wrap";
      pre.parentNode.insertBefore(wrap, pre);
      wrap.appendChild(pre);
      const copy = document.createElement("button");
      copy.type = "button";
      copy.className = "copy-btn";
      copy.textContent = "Copy";
      copy.addEventListener("click", function () {
        if (navigator.clipboard) {
          navigator.clipboard.writeText(pre.textContent || "").then(function () {
            copy.textContent = "Copied";
            setTimeout(function () { copy.textContent = "Copy"; }, 1200);
          });
        }
      });
      wrap.appendChild(copy);
    });

    const input = document.getElementById("wiki-search");
    const box = document.getElementById("wiki-search-results");
    if (input && box) {
      input.addEventListener("input", async function () {
        const q = input.value.trim().toLowerCase();
        if (!q) {
          box.hidden = true;
          box.innerHTML = "";
          return;
        }
        const words = q.split(/\s+/).filter(Boolean);
        const items = await loadSearch();
        const matches = [];
        for (let i = 0; i < items.length; i++) {
          const it = items[i];
          const n = it.n.toLowerCase();
          const p = it.p.toLowerCase();
          const d = (it.d || "").toLowerCase();
          const hay = n + " " + p + "." + n + " " + d;
          let ok = true;
          for (let w = 0; w < words.length; w++) {
            if (hay.indexOf(words[w]) < 0) { ok = false; break; }
          }
          if (!ok) continue;
          const prim = it.r === 1 || it.p === "cookbook" || it.p === "package";
          const dot = n.lastIndexOf(".");
          const shortName = dot >= 0 ? n.slice(dot + 1) : n;
          let score = 7;
          if (prim && n === q) score = 0;
          else if (prim && shortName === q) score = 1;
          else if (prim && (n.startsWith(q) || shortName.startsWith(q))) score = 2;
          else if (prim && (n.indexOf(q) >= 0 || it.p === "cookbook")) score = 3;
          else if (prim) score = 4;
          else if (n === q) score = 5;
          else if (n.startsWith(q)) score = 6;
          matches.push({ item: it, score: score });
        }
        matches.sort(function (a, b) {
          return a.score - b.score || (b.item.r || 0) - (a.item.r || 0) || (b.item.d ? 1 : 0) - (a.item.d ? 1 : 0) || a.item.n.length - b.item.n.length;
        });
        const top = matches.slice(0, 14);
        if (top.length === 0) {
          box.innerHTML = '<div style="padding:8px 10px;font-size:0.82rem;color:var(--text-dim);">No matching symbols or recipes</div>';
        } else {
          box.innerHTML = top.map(function (m) {
            const desc = m.item.d ? '<span class="search-desc">' + esc(m.item.d.slice(0, 72)) + "</span>" : "";
            return '<a href="' + m.item.u + '"><span class="search-main"><span>' + esc(m.item.n) + "</span>" + desc + '</span><span class="search-pkg">' + esc(m.item.p) + "</span></a>";
          }).join("");
        }
        box.hidden = false;
      });
      document.addEventListener("click", function (e) {
        if (!input.contains(e.target) && !box.contains(e.target)) {
          box.hidden = true;
        }
      });
    }
  });
})();
