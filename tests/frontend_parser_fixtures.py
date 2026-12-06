def parser_fixtures(directory):
    cases = {
        "precedence": 'local main() { return a || b && c | d ^ e & f == g < h << i + j * k % l ? m : n ? o : p; }',
        "associativity": 'int main() { return a - b - c + x / y / z + (a + b) * (c + d); }',
        "prefix-and-postfix": 'int main() { ++r->field[0]; **p -= *(q + 1); a.b(1)(2)[3].c++; return ~*&value; }',
        "cast-or-call": 'int main() { return (int)a + (Record *)ptr + (item) + (item)(3) + obj.field() + sizeof(fn(int) -> double); }',
        "string-bytes": r'''int main() { print(f"{{start}} {f"nested {v}"} {"a\0b"}"); return 'a'; }''',
        "literal-bits": 'int main() { local a = -0.0; local b = -(-0.0); local c = -9223372036854775808; local d = 18446744073709551615; return 0; }',
        "collections": 'int main() { local values = [1, [2, 3], 4,]; local map = {"x": 1, "a\\0b": [1, 2],}; int data[2][2] = {{1, 2}, {3, 4}}; return 0; }',
        "types": 'struct View { owned byte[] bytes; fn(int arg, int other[]) -> int invoke; } borrow byte[] slice(borrow byte[] data) from data; int main() { int data[][N + 1]; return sizeof(int[8][4]); }',
        "statements": 'int main() { for i, v in rows { if (i) break; else continue; } for (int i = 0; i < 10; i++) { switch(i) { case 1, 2: f(); default: do f(); while (false); } } while (false) f(); unsafe { asm { nop } } return; }',
        "items": 'checked;\nprogram gui\nimport a.b.c\nstruct T { int x }\nenum E { A = -2, B, C = 10, }\nconst int limit = 5\nexport int global = 1\nextern "USER32.DLL" int x(int a[2]);\nchecked int test() { return 0; }\nlocal main() {}',
        "recovery": 'struct Bad { int }\nint first() { return 2 + ; }\nint after() { const int missing; return 0; }\nint valid() { return 17; }\n',
        "empty-items": 'struct Empty {}; enum Empty {}; int valid() { return 2; }',
        "end-block": 'int test() { if (x) { f() }',
        "sized-parameter": 'int test(int x[8]) { return 0; }\nint next() { return 7; }',
        "bad-extern": 'extern "USER32.DLL" int name;\nextern "bad/name" int f();\nextern "" int g();',
        "missing-main-shape": 'export local example() { return 7; }\nlocal sample();\nlocal main() {}',
        "incorrect-borrow": 'borrow byte[] result(borrow byte[] input) from wrong;\nint other(int input) from input;\n',
        "array-dimensions": 'int zero[0];\nint overflow[2147483648];\nint arr[1][];\nint deep[1][1][1][1][1][1][1][1][1];',
        "nested-format-error": 'int test() { print(f"outer {f"inner {one two}"}"); }\nint good() { return 0; }',
        "syntax-boundaries": 'int f() { for i values {} }\nint g() { do f(); }\nint h() { print(x++); }\nint k() { return -18446744073709551615; }',
        "managed-grammar": 'owned int global;\nstruct Bad { borrow int *ptr; }\nint f() { fn(owned int *) cb; }\nint g() { int x = (void)3; }',
        "grow-node-storage": 'int f() { return ' + ' + '.join(str(i) for i in range(500)) + '; }',
    }
    paths = []
    for name, source in cases.items():
        path = directory / f"{name}.rz"
        path.write_text(source, encoding="utf-8")
        paths.append(path)
    return paths
