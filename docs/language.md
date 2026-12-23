# Razum language reference

Use this reference to look up Razum syntax. Start with the [tutorial](tutorial.md) for a first program or the [standard library](libraries.md) for a function.

## A first program

```c
import stdio

local main() {
    print("Hello from Razum")
}
```

```sh
rzc hello.rz --run
```

Save the program as `hello.rz`. `main` runs first and returns zero if it reaches its closing brace. `print` writes a line to the terminal.

## Source files and comments

- A source file has the extension `.rz` and is UTF-8 or ASCII text.
- Indentation has no meaning. Line breaks can end a complete statement.
- `// comment` runs to the end of the line. `/* comment */` can span lines and does not nest.

The compiler accepts a UTF-8 byte order mark at the beginning of a file. Write identifiers and source punctuation as described under [names and keywords](#names-and-keywords). String and character literals follow their own [encoding rules](#literals).

## Program structure

Place declarations such as imports and functions at the top level. Put statements that run, such as an assignment or a function call, inside a function.

| Item | Example |
|---|---|
| Import | `import stdio;` `import math.integer;` |
| Struct definition | `struct Point { int x; int y; }` |
| Enum definition | `enum Color { RED, GREEN, BLUE }` |
| Constant | `const int SIZE = 16;` |
| Extern function | `extern "user32" int MessageBoxA(long window, string text, string caption, uint type);` |
| Global variable | `int counter;` `double rate = 1.5;` `string name = "razum";` `int primes[] = {2, 3, 5};` |
| Function | `int add(int a, int b) { return a + b; }` |
| Program kind | `program gui;` (a window program, no console window) or `program console;` (the default) |

- An executable starts at `int main()` or `local main()`. Add `string args[]` to receive the [command-line arguments](libraries.md#program). In PowerShell, read the exit code with `$LASTEXITCODE`; in Bash, use `$?`.
- A function or global can be used above the line that defines it, so razum needs no forward declarations. A C-style declaration without a body, `int add(int a, int b);`, is still accepted; it must match the function's definition exactly and is otherwise ignored.
- `program gui;` makes Windows start the program without a console window (PE subsystem 2), for programs that only show windows. `rzc --gui` and `rzc --console` choose the same from the command line and win over the source. A gui program has no console, so `print` output goes nowhere unless it is redirected.
- Statements only appear inside functions; `asm { }` blocks only inside functions.

## Names and keywords

A name starts with a letter or `_` and continues with letters, digits and `_`. Case matters: `count` and `Count` are different.

Reserved words that cannot be names:

| Group | Words |
|---|---|
| Types | `void bool char byte sbyte short ushort int uint long ulong float double string` |
| Statements | `if else while for do switch case default return break continue` |
| Other | `import asm struct enum const extern export fn true false null new sizeof` |
| Built in | `print`, `printf`, `free` |

Any other word is allowed, even assembly words such as `add`, `mov` or `rax`; `rzc` escapes them (see [codegen.md](codegen.md#names-in-the-output)). `print` is built in and cannot be redefined.

## Types

Use `int` for ordinary whole numbers, `long` if the values need more range, `double` for fractional calculations, and `string` for text. Use `char` for one byte of text. For example, a UTF-8 string can use several bytes to encode a single character.

| Type | Size | Values | Default | Literal |
|---|---|---|---|---|
| `bool` | 1 byte | `false`, `true` | `false` | `true` |
| `char` | 1 byte | character codes 0 to 255 | `"\0"` | `"a"` |
| `byte` | 1 byte | 0 to 255 | 0 | `200` |
| `sbyte` | 1 byte | -128 to 127 | 0 | `-5` |
| `short` | 2 bytes | -32768 to 32767 | 0 | `1000` |
| `ushort` | 2 bytes | 0 to 65535 | 0 | `60000` |
| `int` | 4 bytes | -2147483648 to 2147483647 | 0 | `42` |
| `uint` | 4 bytes | 0 to 4294967295 | 0 | `4000000000` |
| `long` | 8 bytes | -9223372036854775808 to 9223372036854775807 | 0 | `5000000000` |
| `ulong` | 8 bytes | 0 to 18446744073709551615 | 0 | `18446744073709551615` |
| `float` | 4 bytes | IEEE 754 single precision, about 7 digits | 0.0 | `1.5` |
| `double` | 8 bytes | IEEE 754 double precision, about 15 digits | 0.0 | `1.5` |
| `string` | 8 bytes | address of zero-terminated text | `""` | `"text"` |
| `T *` | 8 bytes | address of a `T`, or `null` | `null` | `null` |
| `fn(A, B) -> R` | 8 bytes | address of a function taking `A`, `B` and returning `R` | `null` | a function's name |
| `void` | none | only as a function's return type | | |

- Signed integers (`sbyte`, `short`, `int`, `long`) can hold negative values. Unsigned integers (`char`, `byte`, `ushort`, `uint`, `ulong`) start at zero.
- `float` and `double` are the floating-point types. Together with the integer types they are the numeric types.
- `bool` is not a number: `true + 1` is an error. Convert with `(int)flag` to get 0 or 1.
- Integer arithmetic wraps around on overflow: `int big = 2147483647; big++;` makes `big` -2147483648.

## Literals

| Kind | Examples | Type |
|---|---|---|
| Decimal integer | `0` `42` `-7` | `int` if it fits, else `long`, else `ulong` |
| Hexadecimal integer | `0xFF` `0x7fffffff` | the same rule |
| Floating point | `1.5` `.5` `5.` `2e10` `1.5E-3` | `double` |
| Character | `"a"` `"\n"` `"\""`, or in single quotes `'a'` `'\n'` | `char` |
| Boolean | `true` `false` | `bool` |
| String | `"text"` `"line\r\n"` | `string` |

Escapes in characters and strings: `\n` (10), `\t` (9), `\r` (13), `\0` (0), `\\`, `\"`, `\'`.

A text in double quotes that is exactly one byte, such as `"a"` or `"\n"`, is a `char` wherever a `char` is expected: stored in a `char` variable, field, element, constant or global, passed to a `char` parameter, returned from a `char` function, used as a `case` value, as a side of `? :` whose other side is a `char` (`flag ? c : "-"`), or next to an integer in an operation (`c == "a"`, `c >= "a"`, `digit - "0"`, `c == (url_safe ? "-" : "+")`). Everywhere else it stays a `string`. Single quotes (`'a'`) give the same `char` and still work. A longer text where a `char` is expected is an error: `char c = "ab";` and `char c = "é";` (2 bytes in UTF-8) are refused.

An integer literal fits any integer type whose range holds it, so `byte b = 200;` and `ulong u = 1;` need no conversion. A floating literal can be stored in a `float`. A leading `-` belongs to the literal: `-2147483648` is an `int`.

## Variables

```c
int count;              // starts at 0
int limit = 10;
double rate = 2;        // the int 2 becomes 2.0
string title;           // starts as ""
bool done = limit > 5;  // true
```

- A local variable lives from its declaration to the end of its `{ }` block.
- A global variable is declared outside every function and lives for the whole program. Its initial value must be known when compiling: a literal, a [constant](#constants-and-enums) or an expression of them.
- A variable without an initial value starts at its [type's default](#types).
- An inner block may declare a name that already exists outside; inside that block the inner one is used. Declaring the same name twice in one block is an error.

```c
int x = 1;
if (x > 0) {
    int x = 2;      // a new x, only inside this block
    print(x);       // 2
}
print(x);           // 1
```

### Inferred local declarations

Use `local` for a mutable variable and `localconst` for a value that can be set only by its initializer. Both forms require an initializer and can be used inside functions, including in the initializer of a `for` loop.

```c
local count = 0;
while (count < 1000000000) {
    count++;
}

localconst label = "Total";
local badge = "A";
local ratio = 3.125;
```

`count` is an `int` because its value can reach a billion. `label` is a `string`, `badge` is a `char`, and `ratio` is a `double`. Each declaration has one fixed type selected at compile time. `localconst` can also hold the result of a runtime expression.

For integer locals, the compiler considers the initializer, literal assignments, and simple counter updates such as `++`, `+= 4`, or `count = count + 4`. A loop with a literal comparison bound includes the value written by the final step. The compiler chooses among `byte`, `sbyte`, `short`, `ushort`, `int`, `uint` and `long`. A runtime integer initializer contributes the full range of its type. When writes have an unproven range, including writes through a mutable pointer, inference uses `long` for these integers. One-byte text literals infer `char` when their writes remain one byte. A longer text assignment makes the declaration infer `string`.

Use an explicit declaration when an API requires an exact type or when the initializer lacks a type shape, as in `int *next = null;`. A `localconst` rejects reassignment and taking a mutable pointer to the binding. If it holds a pointer, the pointer value stays fixed and can still be used to change the storage it points to.

## Storage and lifetime

| Storage | Lifetime | Example |
|---|---|---|
| Local variable or parameter | While its declaring block or function call is active. | `int value = 3;` inside a function |
| Global variable | Until the program exits. | `int counter;` at file scope |
| String literal | Until the program exits. The bytes are read-only through a `string`. | `"ready"` |
| Heap allocation | From successful `new` until the allocation is passed to `free`. | `int *slot = new int;` |

Taking an address or converting a character array to a string does not extend the underlying storage's lifetime. For example, a function can return a string literal or a pointer into a caller-provided buffer. A pointer or string that refers to a local array becomes invalid when that array goes out of scope.

The compiler rejects a return or store that would let a reference to known local storage escape. This includes addresses of by-value parameter slots, local fields and array elements, and string views of local character arrays. The checker follows aliases through branches and loops, tracks fields separately when local aggregates are copied, and follows references returned through direct Razum calls. Returning a reference into a caller's buffer is valid while the backing storage lives. Returning a reference into the current function's local buffer is an error even when it passes through a helper first.

The checker follows references written through direct Razum calls. This includes helpers that save a parameter globally, copy a reference field from one caller-provided record into another, or write a reference through a known output pointer. It checks the destination's lifetime at the call site. A borrow can be written into a local destination when the backing storage lives at least as long as that destination. Returns and later stores also check references placed in that destination by a call.

Copying a pointer or string copies its address. Both values refer to the same storage. The compiler tracks known allocations across aliases and control flow. It follows calls to Razum helpers that access or free their arguments, including recursive calls and pointers read from known fields. It rejects a use, return, or second release through a tracked pointer that may have been freed. Passing a known stack address or interior pointer to a helper that frees it is also an error.

If you need a value after releasing its storage, copy the value out before calling `free` or a helper that frees it. Describe the lifetime and capacity required by caller-owned buffers at the API boundary.

When a direct function returns a fresh allocation, the compiler traces its result from the call site. A function may also return `null` to report failure. A function that returns an existing argument still returns an alias to that argument.

Each evaluation of an allocation site in a loop starts a new allocation. An alias already known to have been released remains invalid when the loop allocates again.

Lifetime checking covers the origins the compiler can trace. Older live allocations from the same loop site can lose their distinct identity. Foreign and indirect calls and some raw-pointer aliases require explicit lifetime management. Conditional release through a helper is treated as possible at the call site. Unresolved offsets in a known aggregate output may conservatively affect any reference slot in the destination.

### Owned values and borrows

An `owned T *` holds one heap allocation. Initialize it with `new T`, move another owner into it, or call a function that returns `owned T *`. Assignment, passing an owned argument, and returning an owner transfer ownership. Reading through a moved owner is a compiler error.

```c
import stdio

void increment(borrow_mut int *counter) {
    *counter += 1;
}

int main() {
    owned int *counter = new int;
    *counter = 41;
    increment(&*counter);
    {
        borrow int *view = &*counter;
        print(*view);
    }
    return 0;
}
```

Razum releases a live owner when its scope ends, including on `return`, `break`, and `continue`. Replacing a live owner releases its old allocation after evaluating the replacement. A moved value has no allocation left to release. Failure to allocate an owned value stops the program before dereferencing it. Managed pointers address one plain value, such as a number or a record without reference fields.

A `borrow T *` can read its value. A `borrow_mut T *` can read and write it and requires exclusive access. Borrow a live local with `&value` or borrow an owner's value with `&*owner`. A named borrow lasts until its block ends. A borrow made for an argument lasts through the call. Borrowers cannot be returned, reassigned, or stored in fields, arrays or globals. Moving or replacing an owner while a borrow is active is an error.

### Owned arrays and checked slices

Use `owned T[]` for a heap array and initialize it with `new T[count]`. The array stores its length with its data pointer. It starts zero-initialized, moves when assigned or passed to an owned parameter, and frees its allocation when its last owner leaves scope. A function can return an owned array. Counts from zero through 2,147,483,647 are valid. Invalid counts or failed allocations stop execution.

A `borrow T[]` reads elements, and a `borrow_mut T[]` can also write them. Borrow a fixed local array, an owned array, or an existing compatible view. Use `slice(array, start, count)` to borrow a subrange. The start is zero-based, and a zero-length slice can start just after the last element. The compiler checks the range at runtime and rejects conflicting borrows, access to a moved owner, and writes through a shared slice.

```c
checked;
import stdio

void fill(borrow_mut int[] view) {
    for (int i = 0; i < view.length; i++) {
        view[i] = i + 1;
    }
}

int main() {
    owned int[] data = new int[8];
    fill(slice(data, 2, 4));
    borrow int[] middle = slice(data, 2, 4);
    print(middle[0]);
    return 0;
}
```

Name a view before reading `.length` or indexing it. Only a function argument can temporarily reborrow a mutable view. A borrow introduced at the top level of a function ends after its last top-level use. A use inside a compound statement keeps the borrow active for that whole statement. Nested scopes and inline assembly retain lexical borrow lifetimes. A slice binding cannot be reassigned. Array elements must be plain values without reference fields. Managed arrays use internal Razum calling conventions and cannot cross a foreign or exported interface directly.

With `-O`, a loop that starts from a known nonnegative index and tests `i < view.length` can omit the per-element bounds checks. Changing the index or rebinding the array in the loop keeps the checks in place.

### Structs with owned fields

A local struct can hold an owned pointer, an owned array, or another struct with owned fields. Initialize every field when you create the struct. Owning records move as a unit and release their remaining owned fields when the record leaves scope.

```c
struct Buffer {
    owned byte[] bytes
    int used
}

borrow byte[] contents(borrow Buffer *buffer) from buffer {
    return slice(buffer.bytes, 0, buffer.used)
}

checked int first_byte() {
    Buffer buffer = {new byte[16], 1}
    buffer.bytes[0] = 123
    Buffer moved = buffer
    borrow byte[] view = contents(&moved)
    return (int)view[0]
}
```

Move the whole binding to transfer its fields. Use `borrow Buffer *` for reads and `borrow_mut Buffer *` for writes. A borrow of a field protects the entire backing record. The compiler rejects moving the record while a view is active and rejects reading it after a move. An owning record can contain plain values and owned fields. Pass it to other functions by borrow. A Razum function can return an owning record by value, transferring its fields to the caller’s binding. The same move rules apply when forwarding another function’s result.

### Returning a borrowed slice

A function can return a shared slice and identify its backing input with `from`. The source parameter must be a shared borrow of a slice or a record containing the slice's storage. Every return must use that parameter, a slice of it, or a call whose result borrows from it.

```c
borrow int[] tail(borrow int[] input, int start) from input {
    return slice(input, start, input.length - start)
}

checked int first_of_tail() {
    int values[] = {10, 20, 30}
    borrow int[] rest = tail(values, 1)
    return rest[0]
}
```

A named result keeps the input's storage borrowed while the result is in use. You can also pass the result directly to another shared slice parameter, which keeps the borrow active for that call. A local array created inside the function cannot back the result. Shared slice returns can use managed Razum calls and named bindings.

### Checked functions and unsafe blocks

A function that uses managed values gets ownership, move, borrow, and automatic cleanup checks. Write `checked int compute(...)` or `checked;` at the start of a source file to also enforce explicit `unsafe { ... }` blocks around unchecked calls, foreign or indirect calls, raw pointer operations, mutable globals, unchecked string indexing, and inline assembly.

Imported functions keep the rules of their own source files. A checked file can call the checked integer math and numeric I/O functions directly.

```c
checked int interop_example() {
    unsafe {
        int *raw = new int;
        if (raw == null) {
            return 0;
        }
        *raw = 5;
        int value = *raw;
        free(raw);
        return value;
    }
}
```

Inside an unsafe block the author is responsible for raw pointer validity, bounds and lifetimes. Checked ownership and borrow rules still apply to managed bindings. Legacy functions can keep using raw pointers during migration.

## Conversions

### Automatic (widening)

A value converts automatically when the target can hold every value of its type: in assignments, initial values, arguments and `return`.

| From | Converts automatically to |
|---|---|
| `sbyte` | `short`, `int`, `long`, `float`, `double` |
| `byte`, `char` | `byte`, `short`, `ushort`, `int`, `uint`, `long`, `ulong`, `float`, `double` |
| `short` | `int`, `long`, `float`, `double` |
| `ushort` | `int`, `uint`, `long`, `ulong`, `float`, `double` |
| `int` | `long`, `float`, `double` |
| `uint` | `long`, `ulong`, `float`, `double` |
| `long`, `ulong` | `float`, `double` |
| `float` | `double` |

Nothing converts automatically to `char` (except `char` itself), to `bool`, or from `bool` and `string`. Every other conversion needs a cast.

### Casts

`(type)value` converts explicitly between any two numeric types, and between `bool` and the integer types.

| Cast | Result |
|---|---|
| Wider integer to narrower integer | Keeps the low bits: `(byte)260` is 4, `(sbyte)200` is -56, `(short)40000` is -25536 |
| Signed to unsigned of the same size | Same bits: `(uint)-1` is 4294967295, `(ushort)-1` is 65535 |
| Floating to integer | Truncates toward zero: `(int)-2.7` is -2; out-of-range values are undefined |
| Integer to floating | Nearest value: `(double)18446744073709551615` is 1.84467440737096e19 |
| `double` to `float` | Rounds to the nearest float: `(float)(1.0 / 3)` is 0.3333333 |
| Integer to `bool` | `false` for 0, `true` for anything else |
| `bool` to integer | 0 or 1 |
| Integer to `char` | The low 8 bits as a character code: `(char)65` is `"A"` |

```c
long big = 5000000000;
int small = (int)big;       // 705032704: the low 32 bits
double ratio = (double)3 / 4;   // 0.75; without the cast 3 / 4 is 0
```

## Operators

From lowest to highest precedence. Operators on one level group left to right: `a - b - c` is `(a - b) - c`. Parentheses override everything.

| Level | Operators | Operands | Result |
|---|---|---|---|
| 1 | `c ? a : b` | `c` bool or integer; `a`, `b` of one type, or two numbers | `a` if `c` is true, else `b`; only one of them runs |
| 2 | `a \|\| b` | bool or integer | `bool`; `b` runs only if `a` is false |
| 3 | `a && b` | bool or integer | `bool`; `b` runs only if `a` is true |
| 4 | `\|` | two integers, or two bools | bitwise or |
| 5 | `^` | two integers, or two bools | bitwise exclusive or |
| 6 | `&` | two integers, or two bools | bitwise and (both sides always run) |
| 7 | `==` `!=` | two numbers, or two bools | `bool` |
| 8 | `<` `<=` `>` `>=` | two numbers | `bool` |
| 9 | `<<` `>>` | two integers | the left side's type, at least `int` |
| 10 | `+` `-` | two numbers | the operation type (below) |
| 11 | `*` `/` `%` | two numbers; `%` integers only | the operation type |
| 12 | `-x` `!x` `~x` `(type)x` `&x` `*p` | number; bool or integer; integer; see casts; a place; a pointer | `-x`, `~x`: x's type, at least `int`; `!x`: `bool`; see [pointers](#pointers) |

When a conditional chooses between pointers, both branches must point to the same type. Function values must have matching signatures. A raw pointer or function value can be paired with `null`.

```razum
int choose(bool use_first) {
    int first = 7
    int second = 9
    int *selected = use_first ? &first : &second
    return *selected
}
```

An owned pointer can be paired with another owner or a fresh allocation of the same type, in either order. If either branch can move an owner, you cannot read that owner after the choice without first assigning it a new value.

`? :` groups to the right: `a ? b : c ? d : e` is `a ? b : (c ? d : e)`. As in C, `&`, `|` and `^` bind looser than `==`: write `(flags & 4) != 0`.

### The operation type

Arithmetic and comparisons first bring both sides to one type, as in C#:

1. If either side is `double`, the operation is `double`; otherwise if either is `float`, it is `float`.
2. Integers smaller than `int` (`char`, `byte`, `sbyte`, `short`, `ushort`) count as `int`.
3. A plain integer literal takes the other side's type when it fits: in `u + 1` with `ulong u` the operation is `ulong`.
4. Same signedness: the wider type. A signed type wider than the unsigned one: the signed type (`long` + `uint` is `long`).
5. Mixed signedness of at most 32 bits: `long` (`int` + `uint` is `long`, so `-1 < (uint)1` is `true`).
6. `long` with `ulong` is an error: cast one side.

So `byte + byte` is `int`, `"a" + 1` is `int` (98), and `float * int` is `float`.

### Notes

- `<<` shifts left; `>>` shifts right, keeping the sign for signed types (`-64 >> 2` is -16) and filling with zeros for unsigned ones. The shift count is taken modulo 32 for types up to `int`/`uint` and modulo 64 for `long`/`ulong`, as in C#: `1 << 33` on an `int` is 2.
- Integer `/` truncates toward zero and `%` takes the sign of the left side: `-7 / 2` is -3 and `-7 % 3` is -1. A signed minimum divided by -1 wraps to the same minimum, with a remainder of zero. Runtime integer division by zero raises `SIGFPE` on Linux. Windows x86-64 reports exception `0xC0000094`.
- `float` expressions are computed in double precision and rounded to `float` when stored, passed, returned or cast. This is like C on x86-64 with `FLT_EVAL_METHOD` 1.
- Comparisons involving NaN are false, except `!=`, which is true.
- Conditions (`if`, `while`, `for`, `&&`, `||`, `!`) take a `bool` or any integer; an integer is true when it is not 0. For a floating value, compare explicitly: `if (x != 0.0)`.
- Strings and checked text support read-only byte indexing, `.length`, and content comparison with `==` and `!=` (treating an unset `string` as empty). Use the [text library](libraries.md#text) for search, splitting, and case-insensitive comparison.

## Statements

A complete statement can end with a semicolon, a line break, or the closing brace of its block. Use a semicolon between statements on the same line and between clauses in a `for` header. A line break can also end imports, global declarations, and struct fields. Keep the semicolon on forward declarations and the file-wide `checked;` directive.

Expressions can continue onto the next line. If the next line can be parsed as part of the current expression, use a semicolon to separate the statements. Write `return;` when the next token could be parsed as a return value.

| Statement | Example | Notes |
|---|---|---|
| Declaration | `int x = 5;` | see [variables](#variables) |
| Assignment | `x = x * 2;` `values[i] = 0;` `p.x = 5;` | the value must convert automatically to the target's type; a whole array or struct copies from another of the same shape |
| Compound assignment | `x += 2;` `x -= 2;` `x *= 2;` `x /= 2;` `x %= 2;` | numeric variables; the result wraps to x's type, so `byte b = 250; b += 10;` gives 4 |
| Bitwise assignment | `x &= 4;` `x \|= 1;` `x ^= 8;` `x <<= 2;` `x >>= 1;` | integer variables, elements and fields |
| Increment, decrement | `x++;` `values[i]--;` `++p.x;` | any numeric variable, element or field; floating ones change by 1.0 |
| Call | `show(x);` | a result, if any, is discarded |
| Block | `{ int t = x; x = y; y = t; }` | opens a new scope |
| `if`, `while`, `for`, `break`, `continue`, `return` | | see [control flow](#control-flow) |
| `asm { }` | `asm { nop }` | see [asm blocks](#asm-blocks) |

`x++` is a statement on its own, never part of an expression: `y = x++;` is an error. Expressions therefore have no side effects except function calls.

## Control flow

Use `if` to choose between paths, `for` to repeat with an update such as a counter, and `while` to repeat while a condition holds. Use `switch` when one value selects between several cases.

### if / else if / else

```rz
if score >= 90 {
    print("A")
} else if score >= 75 {
    print("B")
} else {
    print("C")
}
```

With a braced block, you can drop the outer parentheses around the condition. Both `if ready { start() }` and `if (ready) { start() }` compile to the same code. Keep the parentheses for a single statement without braces, as in `if (x < 0) x = -x`. An `else` belongs to the nearest unmatched `if`.

### while

`while` checks the condition before each iteration. The same rules for parentheses apply. This loop stops at 1024.

```rz
local n = 1
while n < 1000 {
    n *= 2
}
print(n)
```

### for

Use `range` to count without creating a list.

```rz
for i in range(3) { print(i) }
for n in range(2, 5) { print(n) }
for position, n in range(8, 1, -2) { print(f"{position}: {n}") }
```

| Expression | Values |
|---|---|
| `range(3)` | 0, 1, 2 |
| `range(2, 5)` | 2, 3, 4 |
| `range(8, 1, -2)` | 8, 6, 4, 2 |

The start defaults to 0 and the step to 1. The stop is excluded. A loop with no values in its direction runs zero times. Razum evaluates the bounds once, from left to right. Each must fit in an `int`. The step must be a nonzero integer constant that fits in an `int`.

The loop value is a read-only `int`. The optional zero-based position is a read-only `long`. The compiler uses a wider counter for larger steps so the last update cannot wrap back into the range. A function or variable named `range` takes precedence over this loop syntax.

`for (start; condition; step) body` runs `start` once, then `body` and `step` while `condition` is true. `start` may declare a variable that exists only inside the loop. Each of the three parts may be left out; a missing condition means "forever".

```c
for (int i = 0; i < 5; i++) {
    print(i);           // 0 1 2 3 4
}

for (;;) {
    if (read_int() == 0) break;
}
```


To read every element of an array, checked slice, `string`, or `owned string`, use a value loop. Use two names to include the zero-based index.

```c
int scores[] = {7, 9, 20}
for score in scores {
    print(score)
}
for index, score in scores {
    print(index)
    print(score)
}
```

Razum evaluates the collection once. Each iteration binds a local copy of the element and, when requested, the index. The checked loop holds a shared view of the collection and uses the same bounds proof as a counted loop.

### do / while

The first iteration always runs. Write the test after the body, with or without parentheses. This loop stops at 8.

```rz
local n = 0
do {
    n += 2
} while n < 7
print(n)
```

### switch

Compare an integer or `char` value with constant cases. Only the matching case runs. Parentheses around the value and a final `break` are optional.

```c
switch day {
    case 0, 6:
        print("weekend");
    case 3:
        print("midweek");
        break;
    default:
        print("workday");
}
```

| Rule | Details |
|---|---|
| Value | Any integer type or `char` |
| Cases | `case` with one or more constant values separated by commas: `case 1, 2, 3:`, `case "a", "e":`, `case LIMIT + 1:`. Each must fit the value's type; a value may appear only once. In a switch on an [enum](#constants-and-enums), every case must be one of its members: `case Color.RED:` |
| `default` | Runs when no case matches; at most one, anywhere in the list. Without it, nothing runs |
| `break` | Leaves the switch at once |
| `continue` | Inside a loop, goes on with the loop's next round |
| Scope | Variables declared in a case belong to that case |

A function whose `switch` has a `default` and returns in every case counts as returning.

### break and continue

`break;` leaves the innermost loop or switch. `continue;` skips to the next round; in a `for` loop the step still runs.

```c
for (int i = 0; i < 10; i++) {
    if (i % 2 == 0) continue;   // skip even numbers
    if (i > 7) break;           // stop after 7
    print(i);                   // 1 3 5 7
}
```

### return

`return value;` leaves a function with a result; `return;` leaves a `void` function. A non-`void` function must end in `return` on every path; `rzc` checks this. An `if` with an `else` where both sides return counts as returning; a loop never does.

## Functions

Give a function a name, a return type, and any parameters it needs. Calling it runs the body and gives the caller the value from `return`. Declare the return type as `void` for a function that only performs an action.

```c
long factorial(int n) {
    if (n <= 1) {
        return 1;
    }
    return n * factorial(n - 1);
}

void greet(string name, int times) {
    for (int i = 0; i < times; i++) {
        write_string("hello, ");
        print(name);
    }
}
```

- Form: `return_type name(type parameter, ...) { statements }`. `void` means no result.
- Any number of parameters. Each argument must convert automatically to its parameter's type: `factorial(5)` passes an `int`, `average(3, 4)` may pass ints to `double` parameters.
- Parameters are local variables: assigning to one does not change the caller's variable.
- Functions may call themselves (recursion) and each other in any order.
- An array or struct parameter refers to the caller's array or struct; nothing is copied, and changes are visible to the caller (see [arrays](#arrays) and [structs](#structs)).
- Functions can return owned arrays, owning records and [borrowed slices](#returning-a-borrowed-slice). Pass owning records through a checked borrow when supplying an argument.
- Two functions cannot share a name, and a function cannot have a global's name.
- `int main()` is the entry point. When it returns, the program ends with that exit code. Write `int main(string args[])` to receive the command line: `args[0]` is the program as it was started, `args[1]` the first argument, and `args.length` their count. Words are separated by spaces; double quotes keep spaces inside one argument (`"two words"`) and are removed.

### Inferred return types

Write `local` in place of a named function's return type. The compiler infers a scalar, enum or owned result from its return expressions. A function without a return value has type `void`. When numeric branches return different widths, the compiler chooses a type that accepts both. A value-returning function needs a return on every path.

```c
local square(int number) {
    return number * number
}

local main() {
    return square(3) == 9 ? 0 : 1
}
```

With `local main()` or `local main(string args[])`, the result is always `int`. Reaching the end of the function or writing a bare `return` exits with status 0. Use an explicit `return` value to report another status. Linux shells report the low eight bits of that value.

Return types on exported and forward declarations must be explicit. A recursive dependency between inferred function returns also needs an explicit type to break the cycle. Use explicit signatures for raw pointers, callbacks and borrowed results.

## Strings

A `string` is the address of zero-terminated text. String literals live in the program's data, and a string variable holds one 8-byte address. Text is UTF-8: `"Grüße, 世界"` works in literals, on the console, in file names and in command-line arguments; `s[i]` reads one byte, and the [text](libraries.md#text) library counts characters and converts to UTF-16 for Windows.

```c
string greeting = "hello";
string copy = greeting;     // the same text, not a copy of the bytes
print(copy);
write_string("no newline");
```

You can store strings in variables, pass them to and return them from functions, compare them with `==` and `!=`, read their byte count with `s.length`, loop over their bytes with `for c in s`, print them, and read single bytes with `s[i]`, which gives a `char`; the text of a string cannot be changed through it.

An `owned string` (returned by `input()` and formatted string values `f"..."`) holds heap-allocated, NUL-terminated text with an O(1) `.length` and bounds-checked indexing. It frees automatically when its scope ends, passes directly to any `string` or `borrow char[]` parameter without copying, and cannot escape its lifetime as a borrowed `string`. Unnamed `owned` temporaries passed to `string`, `borrow` parameters, `==`/`!=`, maps, or `print` are freed automatically after the statement or loop iteration finishes.

```c
import stdio

local greet(string name) {
    print(f"Hello, {name}!")
}

local main() {
    local name = input("Name? ")
    greet(name)
    greet(input("Nickname? "))
    if name == "Ada" {
        local msg = f"{name} ({name.length} bytes)"
        print(msg)
    }
}
```

The `text` library ([libraries.md](libraries.md#text)) adds `compare`, `find`, `contains`, `copy`, `concat`, `substring`, `trim`, `split_part`, `to_upper`, `int_to_text`, `parse_int` and more. For fixed stack buffers, use a `char` array:

```c
import text

char line[64] = "total: ";
char digits[24];
int_to_text(digits, 42);
concat(line, digits);
print(line);                // total: 42
print(line[0]);             // t
```

A string field or element of an array or struct that was never set has no text: `print` and the `text` functions treat it as empty, but `s[i]` on it stops the program.

### Formatted text

In `print(f"Score: {score}")`, each pair of braces contains a checked Razum expression. Razum prints the values in order without allocating a temporary string. Write double braces for literal braces. Use `printf` with the same syntax to keep writing on the current line.

Outside `print` and `printf`, `f"..."` builds and returns an `owned string` that can be stored in a `local`, returned from a function, compared with `==`/`!=`, or passed directly to any `string` parameter:

```c
local score = 25
local summary = f"Score: {score}, doubled: {score * 2}"
print(summary)
```

Formatted text accepts numbers, booleans, characters, strings and checked character arrays.

## Arrays

An array is a fixed number of values of one type, stored next to each other.

```c
int numbers[5];                     // five ints, all 0
int primes[] = {2, 3, 5, 7, 11};    // the size comes from the list
double weights[4] = {0.5, 1.5};     // the rest starts at 0.0
char name[16] = "razum";            // text; the rest are '\0'
int grid[3][4];                     // 3 rows of 4 ints

numbers[0] = 4;
numbers[i + 1] += 2;
grid[2][3] = 7;
print(numbers.length);              // 5
print(grid[1].length);              // 4
print(name);                        // a char array prints as text
```

| Rule | Details |
|---|---|
| Size | A whole number from 1 up, written as a literal or a [constant](#constants-and-enums) expression (`char name[NAME_LENGTH + 1]`); it can be left out only when a `{ }` list or text gives it |
| Index | Any integer expression, starting at 0. The compiler rejects a provably invalid fixed-array index. Other array accesses check that the index is nonnegative and less than the length before using it |
| `.length` | The number of elements, an `int` |
| `.first`, `.last` | The first and last element of a variable or field. Both can be read and assigned. Both trap if an array parameter has zero elements |
| Methods (`import array;`) | On arrays of numbers and `char`s: `values.sort()`, `values.sort_descending()`, `values.reverse()`, `values.fill(x)`, `values.contains(x)`, `values.index_of(x)` (`-1` if missing), `values.min()`, `values.max()`, `values.sum()`. See [libraries.md](libraries.md#array) |
| Starting values | Every element starts at its type's default, then the `{ }` list fills elements in order. A list may hold fewer values, never more |
| Element types | Any type, including structs and other arrays |
| Copying | `a = b;` copies every element when both have the same element type and size |
| As a parameter | Write it without a size: `long sum(int values[])`. Any `int` array can be passed; the function sees the caller's elements and its `.length` |
| As text | A `char` array can be passed where a `string` is expected and printed with `print`; text stops at the first `'\0'` |
| Not possible | Comparing arrays with `==`, returning an array, arrays that grow |

The same bounds rule applies when reading, writing or forming an address such as `&values[i]`. An invalid runtime index traps with `SIGILL` on Linux or exception `0xC000001D` on Windows. Array parameters passed from foreign code must point to valid storage for the supplied length. Razum rejects lengths outside the range from 0 to 2,147,483,647 at those entry points. Raw pointers and null-terminated strings have no length in their representation and their indexing stays unchecked. [Pointers](#pointers)

```c
long sum(int values[]) {
    long total = 0;
    for (int i = 0; i < values.length; i++) {
        total += values[i];
    }
    return total;
}
```

```c
import stdio
import array

int main() {
    int scores[5] = {70, 95, 80, 60, 88};
    print(scores.last);             // 88
    scores.sort_descending();       // 95 88 80 70 60
    print(scores.first);            // 95, the best score
    print(scores.sum());            // 393
    print(scores.contains(60));     // true
    return 0;
}
```

### List and map literals

```c
local scores = [10, 25, 30]
local ports = {"http": 80, "https": 443}
print(scores[1])
print(ports["https"])
```

A list literal creates a fixed-size array. Razum infers a common element type, and nested lists with matching shapes form multidimensional arrays. Use an explicit element type for an empty list, as in `int values[] = []`.

A map literal fixes a set of unique text keys and infers one value type. Assign to an existing key with `ports["http"] = 8080`. Use `has_key(ports, name)` to check a key obtained at runtime before indexing. A missing literal key is a compile-time error. A missing runtime key traps. Literal lookups resolve to array offsets at compile time. The values use ordinary local storage and leave scope with the binding.

## Structs

A struct groups named fields into one value.

```c
import stdio

struct Point {
    int x;
    int y;
}

struct Player {
    char name[16];
    Point position;
    int scores[3];
}

Point origin = {0, 0};
Player hero = {"Ada", {5, 7}, {10, 20, 30}};

int main() {
    Point p = {3, 4};
    Point q = p;                    // a copy
    q.x = 30;                       // p.x is still 3
    hero.position.y += 1;
    hero.scores[2]++;
    Point path[10];                 // an array of structs
    path[2].x = 5;
    print(hero.name);
    return 0;
}
```

| Rule | Details |
|---|---|
| Definition | `struct Name { type field; ... }` at the top level of a file, in any order with functions; at least one field |
| Fields | Any type, including arrays with a size and other structs. A struct cannot contain itself |
| Starting values | All fields start at their defaults; a `{ }` list fills fields in order, nested lists fill nested structs and arrays |
| Copying | `p = q;` and `Point p = q;` copy every field |
| As a parameter | `void move(Point p, int dx)` refers to the caller's struct: `p.x += dx;` changes it |
| Not possible | Comparing structs with `==`, returning a struct, methods |

Field layout follows C: each field starts at a multiple of its own size (arrays and structs: of their largest element), and the struct's size is rounded up to that multiple. `Player` above is 16 + 8 + 12 = 36 bytes.

## Constants and enums

### const

`const` declares a name for a value that never changes. `rzc` computes the value while compiling and writes it straight into each instruction that uses it, so a constant takes no memory and costs nothing at run time.

```c
import stdio

const int SIZE = 16;
const int CELLS = SIZE * SIZE;          // 256, computed while compiling
const long BIG = (long)1 << 40;
const double TAU = 2 * PI;              // may use a constant declared further down
const double PI = 3.141592653589793;
const string NAME = "razum";
const bool VERBOSE = SIZE > 8;

int grid[CELLS];                        // constants can give array sizes

int main() {
    const int LAST = CELLS - 1;         // local constants work the same way
    char row[SIZE + 1];
    print(LAST);                        // 255
    return 0;
}
```

| Rule | Details |
|---|---|
| Form | `const type NAME = value;` at the top level of a file or inside a function |
| Types | Any number type, `bool`, `char`, `string`, or an enum |
| Value | Known when compiling: literals, other constants, enum members, arithmetic, comparisons, `&& \|\| !`, bit operators, casts between number types, and `? :`. It follows the same rules as at run time: `7 / 2` is 3, `1 << 40` on an `int` shifts by 8 |
| Narrowing | An integer constant fits any integer type that holds its value: `const int LIMIT = 200;` can be stored in a `byte`, as in C# |
| Uses | Anywhere a value is allowed, plus array sizes, `case` values and global initial values |
| Not possible | Assigning to it (`'SIZE' is a const; its value cannot change`), taking its address, arrays or structs as constants |

Global constants may refer to each other in any order; a constant that depends on itself is an error.

### enum

An `enum` is a type with a fixed set of named values, its **members**:

```c
import stdio

enum Color {
    RED,            // 0
    GREEN,          // 1
    BLUE,           // 2
}

enum Status { OK = 0, NOT_FOUND = 404, TEAPOT = 418, NEXT }    // NEXT is 419

string color_name(Color color) {
    switch (color) {
        case Color.RED:
            return "red";
        case Color.GREEN:
            return "green";
        default:
            return "blue";
    }
}

int main() {
    Color color = Color.GREEN;
    print(color_name(color));                   // green
    int number = color;                         // 1: an enum converts to int by itself
    Color next = (Color)(color + 1);            // back from a number needs a cast
    print(color == Color.BLUE);                 // false
    print(next == Color.BLUE);                  // true
    return 0;
}
```

| Rule | Details |
|---|---|
| Members | Named with the enum's name in front: `Color.RED`. Without `= value` a member is one more than the one before; the first is 0. Values are whole numbers that fit an `int`; a trailing comma is allowed |
| Storage | An enum value is an `int` (4 bytes), in variables, fields, arrays, parameters, return values and `extern` functions |
| Into an enum | Only a member or another value of the same enum, or a cast: `Color c = 1;` is an error, `(Color)1` is not. A cast does not check that the number is a member |
| Out of an enum | Converts to `int` and wider types by itself, so it can be printed, compared, used in arithmetic and as an index |
| `switch` | Every `case` must be a member of the switched enum |
| Comparison | `==`, `!=`, `<`, ... compare the numbers |

## Pointers

A pointer holds the address of a value. `T *` is a pointer to a `T`: `int *`, `Point *`, `Node **`.

```c
import stdio

struct Node {
    int value;
    Node *next;                 // a struct may point to its own kind
}

Node *push(Node *head, int value) {
    Node *node = new Node;      // zeroed memory from the heap
    node.value = value;         // . reaches through a pointer; node->value works too
    node.next = head;
    return node;
}

void swap(int *a, int *b) {
    int kept = *a;
    *a = *b;
    *b = kept;
}

int main() {
    int x = 1;
    int y = 2;
    swap(&x, &y);

    int n = x + 5;
    long *squares = new long[n];    // n known only while running
    squares[3] = 9;
    free(squares);

    Node *list = null;
    list = push(list, 10);
    for (Node *node = list; node != null; node = node.next) {
        print(node.value);
    }
    return 0;
}
```

| Form | Meaning |
|---|---|
| `&x` | the address of a variable, element (`&values[i]`), field (`&p.y`) or `*p`; type `T *` |
| `*p` | the value `p` points to; can be read, assigned (`*p = 5;`), changed (`*p += 1;`), or copied when it is a struct |
| `p[i]` | element `i` after the address in `p`, counted in elements: `p[0]` is `*p` |
| `p.field`, `p->field` | a field of the struct `p` points to |
| `null` | no address; fits every pointer type |
| `new T` | a zeroed `T` on the heap; its address, or `null` if memory ran out |
| `new T[n]` | Allocate `n` zeroed `T`s. Negative counts, sizes too large to represent and allocation failure return `null`. |
| `free(p)` | Release a heap allocation returned by `new`. `free(null)` does nothing. |
| `sizeof(T)` | the size of a type in bytes, as an `int`: `sizeof(Point)`, `sizeof(long[10])` |
| `p == q`, `p != null`, `if (p)` | compare pointers to the same type; a pointer is true when it is not `null` |
| `(T *)value`, `(ulong)p` | casts between pointer types, and between pointers and integers |

Conversions: an array converts automatically to a pointer to its first element (`int *first = numbers;`), as in C; a `string` converts to and from `char *`. Pointers to different types never convert automatically.

Use `&p[i]` to obtain the address `i` elements from `p`. Release each heap allocation once. The compiler rejects `free` when it can prove the pointer refers to stack or static storage. Razum does not check pointer lifetimes or bounds at runtime. Dereferencing a null, out-of-bounds, or freed pointer can crash or read or corrupt unrelated storage. See [storage and lifetime](#storage-and-lifetime).

## Function values and callbacks

A function type `fn(parameters) -> result` holds the address of a function; leave out `-> result` for `void`. Parameter names are optional and only document: `fn(long window, uint message) -> long`.

```c
import stdio

long add(long a, long b) {
    return a + b;
}

long apply(fn(long, long) -> long operation, long a, long b) {
    return operation(a, b);
}

int main() {
    fn(long, long) -> long operation = add;     // a function's name is its value; &add is the same
    print(operation(2, 3));                     // 5
    print(apply(add, 6, 7));                    // 13
    fn(long, long) -> long table[2] = {add, add};
    print(table[1](1, 2));                      // 3
    return 0;
}
```

| Rule | Details |
|---|---|
| Values | the name of any razum function, or of an `extern` function whose parameters are not arrays (use `T *` instead), `&name`, `null`, or a cast `(fn(int) -> int)address` |
| Array parameters | `fn(int[]) -> int` takes an array without a size, passed like any array parameter (the array and its `.length`): `fn(int[]) -> int total = sum_all; total(numbers)` |
| Globals | a global function value may start as a razum function's name, also inside arrays and structs: `fn(int) -> int steps[2] = {twice, plus_one};`. An `extern` function's address is known only at run time, so set such a global in `main` |
| Calls | `value(arguments)`, also on elements, fields and call results: `table[i](x)`, `pick("+")(1, 2)` |
| Comparing | `==` and `!=` with the same type or `null`; a function value is true when it is not `null` |
| As a callback | Pass a razum function to C or Windows wherever a function pointer is expected: `EnumWindows(count_window, 0)`, `CreateThread(0, 0, worker, 0, 0, &id)`, `qsort(values, n, sizeof(int), compare)`. The calling convention is the same, so it needs no wrapper |
| Loading at run time | `fn(int) -> int metrics = (fn(int) -> int)GetProcAddress(LoadLibraryA("user32.dll"), "GetSystemMetrics");` then `metrics(0)` |

A struct parameter in a function type is passed by reference, as everywhere in razum. A razum function that is used as a value re-extends its narrow integer parameters on entry, because C and Windows callers leave the upper register bits undefined. Several threads may run razum code at once, but `print` and the other buffered output functions are not safe to call from two threads at the same time.

## Modules and import

`import name` makes the declarations in a library or project module available. Call the functions by their plain names, for example `print("hello")` after `import stdio;`.

Use [the project manifest](projects.md) to declare named build targets, compiler profiles and locked Git dependencies. `rz build` resolves package directories and passes them to `rzc` as import roots.

```c
import stdio;           // the built-in stdio library
import math.integer;    // only the integer part of math
import geometry;        // your geometry.rz file or geometry/ folder
```

`rzc` looks for `import a.b;` in this order:

1. Next to the importing file: `a/b.rz`, or every `.rz` file in the folder `a/b/` and its subfolders, plus every `.asm` file in that folder tree.
2. The same, next to the main file (the file given to `rzc`). So `ui/window.rz` can `import math.vector;` to reach `math/vector.rz` beside the main file: a project's folders can use each other.
3. The same, in each folder given with `rzc -I <folder>`, in order. The VS Code extension passes the open workspace folder, so a module in a subfolder checks correctly on its own.
4. The libraries built into `rzc`: `libraries/a/b.rz`, or everything in `libraries/a/b/` ([libraries.md](libraries.md)).

Rules:

- An imported file can import others; each file is loaded once.
- An imported file cannot contain `main`.
- The compiler includes only the code and data reachable from the program's entry points. An import makes its names available during compilation, even when only one function ends up in the executable.
- If your function has the same name as a library function, `rzc` reports both places.

Example layout, as in `tests/modules/`:

```
app.rz                  import geometry; import units; import report.describe_square;
report/describe_square.rz       import geometry.area; (a sibling folder, found next to app.rz)
units.rz                long to_centimeters(long meters) { ... }
geometry/area.rz        long rectangle_area(long width, long height) { ... }
geometry/perimeter.rz   long square_perimeter(long side) { ... }
geometry/assembly/triple.asm    rz@triple: ... (used from an asm block)
```

### Checking a module on its own

A module file has no `main`. When an editor checks it (`rzc file.rz --check`, as the VS Code extension does on every change), `rzc` treats a file without `main` as a module: it also loads the other `.rz` files in the same folder (skipping any that have their own `main`), follows all `import`s, and checks everything without asking for an entry point. So a module may use functions and structs from the files beside it; anything from another folder or library it must `import`, exactly as a program would. To reach a sibling folder of the project when checking a file alone, pass the project folder: `rzc -I . ui/window.rz --check`. Compiling a module file into an `.exe` still reports that it has no `main`.

## extern functions

`extern` declares a function that lives in a Windows DLL. razum code then calls it like its own functions, and `rzc` adds the DLL to the program's import table.

```c
extern "user32" int MessageBoxA(long window, string text, string caption, uint type);
extern "kernel32" void Sleep(uint milliseconds);
extern "winmm.dll" uint timeGetTime();

int main() {
    MessageBoxA(0, "Hello from razum", "razum", 0);
    return 0;
}
```

| Rule | Details |
|---|---|
| Form | `extern "dll" return_type name(parameters);` at the top level, no body. The DLL name may include `.dll`; letter case does not matter |
| Name | Exactly the exported name, including the `A` or `W` suffix: `MessageBoxA` takes ANSI text, `MessageBoxW` UTF-16 (`ushort *`, from `to_utf16`) and so handles every language |
| Parameters | Any razum type. `string` passes the text's address; a pointer passes itself (`&value` for out-parameters); an array passes only its address (no length); a struct passes its address, so the function can fill it |
| Results | `void`, any integer, `float`, `double` or `string` |
| Calling convention | Windows x64, the same one razum uses everywhere |

[libraries.md](libraries.md#windows) maps Windows types to razum types; `import windows;` already declares the most common functions. One name can be declared only once in a program, so a function that `windows` declares should not be declared again when `windows` is imported.

## Making a DLL

Mark the functions or mutable globals a Windows DLL offers with `export` and build with `--dll`:

```c
struct Point {
    int x;
    int y;
}

export int answer = 42;

export long add(long a, long b) {
    return a + b;
}

export void move_point(Point p, int dx, int dy) {
    p.x += dx;
    p.y += dy;
}
```

```powershell
rzc mathlib.rz --dll
```

This writes `mathlib.dll`, `mathlib.def` (the export list, for making an import library) and `mathlib.h` (C and C++ declarations for the public interface). The `.def` marks shared variables as `DATA`. Each DLL has its own globals and its own output buffer. The source may import libraries and modules like a program.

| Using the DLL from | How |
|---|---|
| razum | `extern "mathlib" long add(long a, long b);` and keep `mathlib.dll` next to the `.exe` (or on `PATH`) |
| C or C++ with GCC/MinGW or Clang | `#include "mathlib.h"`, then link the DLL itself: `gcc main.c mathlib.dll` |
| C or C++ with MSVC | make an import library once: `lib /def:mathlib.def /machine:x64 /out:mathlib.lib`, then `cl main.c mathlib.lib` |
| CMake | `add_razum_library(mathlib mathlib.rz)` and `target_link_libraries(app PRIVATE mathlib)`; see [cmake.md](cmake.md) |

How razum types appear in C:

| razum | C |
|---|---|
| `bool`, `char`, `byte`, `short`, `int`, `long`, `ulong`, `float`, `double`, ... | `bool`, `char`, `uint8_t`, `int16_t`, `int32_t`, `int64_t`, `uint64_t`, `float`, `double`, ... |
| `string` | `const char *` |
| `T *` | `T *` |
| `fn(int) -> int` | `int32_t (*)(int32_t)` |
| a struct parameter `Point p` | `Point *p` (passed by reference, as in razum) |
| an array parameter `int values[]` | two parameters: `int32_t *values, int64_t values_length` |

`LoadLibraryA`, `GetProcAddress` and `FreeLibrary` are available through `import windows;`. Cast the result of `GetProcAddress` to a [function type](#function-values-and-callbacks) for a function or a typed pointer for a data export. Check the returned address before using it. Keep the DLL loaded while any of those addresses are in use.

### Run code when Windows loads a DLL

```c
import windows.dll

export int ready = 0;

int DllMain(long module, uint reason, void *reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        ready = 1;
    }
    return 1;
}
```

`DllMain` is optional and uses the signature shown above. A DLL with just `DllMain` may omit exports. Windows supplies the module handle, a reason code and a reserved pointer. `DLL_PROCESS_ATTACH` (1) and `DLL_PROCESS_DETACH` (0) report load and unload. `DLL_THREAD_ATTACH` (2) and `DLL_THREAD_DETACH` (3) report thread startup and exit when Windows sends those notifications.

Return `0` from process attach to refuse the load, or a nonzero value to accept it. Windows ignores the return value for the other reasons. On process attach `reserved` is null for `LoadLibrary` and non-null for load-time linking. On process detach it is non-null when the process is terminating.

The Windows loader holds its lock while calling the hook. Keep the hook to simple local initialization and put work that loads DLLs or waits on other threads in an exported initializer called after loading. Any linked Razum output buffer is flushed after the process detach hook. [Windows DLL entry-point guidance](https://learn.microsoft.com/en-us/windows/win32/dlls/dllmain)

## asm blocks

`asm { ... }` inside a function puts NASM instructions directly into the output, unchanged except for indentation. Use it for anything razum cannot express yet.

```c
import stdio

long add_three(long value) {
    asm {
        mov rax, qword [rsp + .value]
        add rax, 3
    }
}

int main() {
    long count = 5;
    asm {
        shl qword [rsp + .count], 1     ; count = count * 2
    }
    print(count);                       // 10
    return 0;
}
```

| What | How |
|---|---|
| Local variable or parameter `x` | `qword [rsp + .x]` (a variable shadowing an outer one is `.x@1`, `.x@2`, ...; check with `rzc -S`) |
| Local array or struct `a` | Its bytes start at `[rsp + .a]`: element `i` of an `int` array is `dword [rsp + .a + 4*i]`, a field is at its offset. An array or struct parameter's slot holds its address; an array parameter's length is in `qword [rsp + .a@length]` |
| Global variable `x` | `qword [$x]` |
| Your function `f` | `call $f`, with arguments in `rcx`, `rdx`, `r8`, `r9` or `xmm0`-`xmm3` |
| A library routine | `call rz@write_string` (see [libraries.md](libraries.md#assembly-routines)) |
| A Windows function | `call [iat@GetTickCount64]` for `kernel32.dll`, `call [iat@user32@MessageBoxA]` for any other DLL; `rzc` adds the import automatically |
| A result | A non-`void` function may end with an `asm` block that leaves its result in `rax` (integers, bool, char, string) or `xmm0` (`double`; `float` as single precision) |
| Labels | `.done:` is local to the function. Do not reuse a variable's name, since `.x` is already defined for variable `x` |
| Comments | `;` to the end of the line, as in NASM |

Common uses include `popcnt` and `bswap` on parameters, `bsr` with a razum guard for 0, a loop with a local label, writing an `int` variable with the extend rule, reading the time stamp counter, calling `GetTickCount64` from `kernel32.dll`, and `cpuid` with `rbx` saved and its own stack space for a call.

Rules that keep the surrounding code correct:

- Every variable has an 8-byte slot. Integer variables hold their value sign- or zero-extended to 64 bits. Reading a narrow type with a narrower operand is fine (`mov eax, dword [rsp + .i]`). After writing one, extend it first: `movsxd rax, eax` then `mov qword [rsp + .i], rax`. A `float` uses the low 4 bytes (`movss dword [rsp + .f], xmm0`).
- You may change `rax`, `rcx`, `rdx`, `r8`-`r11` and `xmm0`-`xmm5`. Save and restore any other register you change (`rbx`, `rsi`, `rdi`, `rbp`, `r12`-`r15`, `xmm6`-`xmm15`). With `rzc -O` this matters even more: the calling function may keep its variables in exactly those registers ([optimizer.md](optimizer.md)). A function that contains an `asm` block keeps all its own variables in their stack slots, so `[rsp + .x]` works the same with and without `-O`.
- Leave `rsp` as you found it. At the start of an asm block `rsp` is 16-byte aligned and `[rsp]` to `[rsp + 31]` is free shadow space, so you can `call` directly. A call with more than four arguments needs its own stack space: `sub rsp, 48` ... `add rsp, 48`, keeping 16-byte alignment.
- A `}` inside a `;` comment or a quoted string does not end the block.
- Output from `print` and `write_*` is buffered. Before ending the program yourself with `call [iat@ExitProcess]`, `call rz@flush`.

## Errors

`rzc` reports every error it finds, one per line as `file:line:column: error: message`, and exits with code 1. After a syntax error it continues with the next top-level item (a line that starts at column 1) and stops before type checking; type errors are reported per statement, so one mistake does not hide the next. It stops after 100 errors. Each message says what is wrong and, where possible, how to fix it:

```
tour.rz:3:13: error: cannot store a double in int 'a'; convert it with (int)
app.rz:5:14: error: 300 does not fit in byte, which holds 0 to 255
app.rz:7:17: error: '+' mixes a long and a ulong; convert one side with (long) or (ulong)
```

`tests/errors/` holds one example of every kind of error, with its exact message on the first line; `tests/errors_multiple/` holds files with several errors and their full expected output.

For editors, `rzc file.rz --symbols` prints every declaration as tab-separated fields: kind (`function`, `parameter`, `local`, `const`, `global`, `struct`, `field`, `enum`, `member`, `builtin`), name, a one-line description (`long add(long a, long b)`, `const int SIZE = 16`), file, line, column, and for parameters and locals the lines their function spans. It works on files with errors too. `rzc --source <rzc>/libraries/stdio/output/print_long.rz` prints a built-in library file.
