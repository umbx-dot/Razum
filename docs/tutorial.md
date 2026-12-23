# Learn Razum

This guide starts with printing a line. To run the examples on your computer, [install Razum](install.md) and save your code in a file ending in `.rz`. To work in a browser, start the website with `./website/start.sh` on Linux or `.\website\start.ps1` on Windows and open **Learn**.

## Print a line

Save this as `hello.rz`.

```c
import stdio

local main() {
    print("Hello, world!")
}
```

```sh
rzc hello.rz --run
```

The program starts inside `main`. Its braces enclose the instructions. Double quotes mark text, and `print` writes it to the terminal. Change the words between the quotes, then run the command again.

## Use a name for a value

Try these lines inside `main`.

```c
local apples = 3
print(apples)
apples = 5
print(apples)
```

`local` creates a name and gives it a starting value. The next assignment can reuse the name. This prints 3, then 5.

Write `localconst` if a value should stay fixed.

## Calculate a value

```c
local bags = 3
local apples_per_bag = 4
local total = bags * apples_per_bag
print(total)
```

This prints 12. Use `+` to add, `-` to subtract, `*` to multiply, and `/` to divide.

## Put a value in a message

Put `f` in front of the quotes and enclose a name in braces.

```c
local tickets = 12
print(f"Tickets left: {tickets}")
```

This prints `Tickets left: 12`. The words outside the braces appear as written.

## Read input

```c
local greet(string name) {
    print(f"Hello, {name}!")
}

local main() {
    local name = input("Your name? ")
    greet(name)
    if name == "Ada" {
        print("Welcome back!")
    }
}
```

Type a name and press Enter. `input()` reads the whole line as an `owned string` that passes straight to `string` functions and compares with `==` and `!=`. Use `read_int("Age? ")` (or `read_int()`) to read a whole number.

## Make a decision

```c
local score = read_int()
if score >= 50 {
    print("pass")
} else {
    print("fail")
}
```

Try 49 and then 50. The `>=` comparison includes 50, so the second run prints `pass`. The braces mark which lines belong to each branch.

## Repeat a step

```c
local count = 3
while count > 0 {
    print(count)
    count = count - 1
}
```

The loop prints 3, 2, and 1. It ends when the count reaches 0.

If you already know the start and stop, write a range. This loop prints the same countdown. It starts at 3, moves down by 1 each time and stops before 0.

```rz
for count in range(3, 0, -1) {
    print(count)
}
```

To repeat a step five times, use `range(5)`. The numbers will be 0 through 4.

## Work with a list

```c
local scores = [8, 6, 9]
local total = 0

for score in scores {
    total = total + score
}

print(total)
```

The loop visits each score once. The last line prints 23.

## Write a function

Put the function before or after `main`, outside its braces.

```c
local double_score(int score) {
    return score * 2
}
```

Call it from `main` with `print(double_score(8))`. The argument 8 goes into `score`. The result comes back to `print`.

## Read a compiler error

If you write `print(tikets)` after declaring `tickets`, the compiler points to the misspelled name. Open the reported line, fix the spelling, and run again.

## Practice

Read a name on one line and a score on the next. Print a report such as `Ada: 91 pass`. Use a pass mark of 50. Try the cases 49, 50, and 91.

[Build a project](projects.md#build-a-project) · [Look up a language feature](language.md) · [Find a library function](libraries.md)
