import re


def split_top_level(text: str, sep: str = ","):
    parts = []
    buf = []
    depth = 0
    for ch in text:
        if ch in "([{":
            depth += 1
        elif ch in ")]}":
            depth = max(0, depth - 1)
        if ch == sep and depth == 0:
            item = "".join(buf).strip()
            if item:
                parts.append(item)
            buf = []
        else:
            buf.append(ch)
    last = "".join(buf).strip()
    if last:
        parts.append(last)
    return parts


def parse_params(param_str: str):
    out = []
    for raw in split_top_level(param_str, ","):
        tokens = raw.split()
        if len(tokens) >= 2:
            out.append((tokens[0], " ".join(tokens[1:])))
        elif len(tokens) == 1:
            out.append(("_", tokens[0]))
    return out


def parse_returns(ret_str: str):
    ret_str = ret_str.strip()
    if not ret_str:
        return []
    if ret_str.startswith("(") and ret_str.endswith(")"):
        return split_top_level(ret_str[1:-1], ",")
    return [ret_str]


def extract_block(lines, start_idx: int, max_lines: int = 80) -> str:
    out = []
    depth = 0
    started = False
    for idx in range(start_idx, min(len(lines), start_idx + max_lines)):
        ln = lines[idx]
        out.append(ln)
        for ch in ln:
            if ch == "{":
                depth += 1
                started = True
            elif ch == "}":
                depth -= 1
        if started and depth <= 0:
            break
        if not started and idx > start_idx:
            break
    return "\n".join(out)


def display_name(pkg: str, raw_name: str, receiver: str = None) -> str:
    prefix = pkg + "__"
    if raw_name.startswith(prefix):
        return pkg + "." + raw_name[len(prefix):]
    if receiver:
        rparts = receiver.strip().split()
        rtype = rparts[-1].lstrip("*") if rparts else receiver
        return f"{rtype}.{raw_name}"
    return raw_name


def slugify(name: str) -> str:
    s = re.sub(r"[^a-zA-Z0-9._-]+", "-", name).strip("-")
    return s or "symbol"


def inject_builtins(pkg: str, symbols: list):
    if pkg == "stdio":
        builtins = [
            ("fmt.Println", "func fmt.Println(args ...any)", [("args", "...any (string, int, float, bool, char)")], "Built-in variadic print with trailing newline. Available via import \"stdio\" (or alias \"fmt\")."),
            ("fmt.Print", "func fmt.Print(args ...any)", [("args", "...any (string, int, float, bool, char)")], "Built-in variadic print without trailing newline. Available via import \"stdio\" (or alias \"fmt\")."),
            ("stdio.Println", "func stdio.Println(args ...any)", [("args", "...any (string, int, float, bool, char)")], "Built-in variadic print with trailing newline. Alias of fmt.Println."),
            ("stdio.Print", "func stdio.Print(args ...any)", [("args", "...any (string, int, float, bool, char)")], "Built-in variadic print without trailing newline. Alias of fmt.Print."),
        ]
        for fn_name, sig, params, desc_src in builtins:
            symbols.insert(0, {
                "pkg": "stdio",
                "kind": "func",
                "name": fn_name,
                "raw_name": fn_name,
                "receiver": None,
                "params": params,
                "returns": [],
                "signature": sig,
                "source": desc_src,
                "is_compiler_builtin": True,
                "files": [("libraries/stdio/output/print_chars.rz", 1)],
                "subpkg": "stdio",
            })
    elif pkg == "os":
        symbols.insert(0, {
            "pkg": "os",
            "kind": "const",
            "name": "os.Args",
            "raw_name": "os.Args",
            "const_type": "[]string",
            "const_value": "command-line argument slice captured at startup",
            "signature": "var os.Args []string",
            "source": "Captured automatically by the compiler when referenced in main(). Supports len(os.Args), os.Args[i], and for i, arg := range os.Args.",
            "is_compiler_builtin": True,
            "files": [("libraries/os/args.rz", 1)],
            "subpkg": "os",
        })


def assign_slugs(pkg: str, symbols: list):
    used_slugs = set()
    for sym in symbols:
        base = slugify(sym["name"])
        slug = base
        if slug.lower() in used_slugs:
            slug = f"{base}-{sym['kind']}"
        n = 2
        while slug.lower() in used_slugs:
            slug = f"{base}-{n}"
            n += 1
        used_slugs.add(slug.lower())
        sym["slug"] = slug
        sym["url"] = f"/docs/stdlib/{pkg}/{slug}/"
