# Learn Razum

This guide walks through Razum `0.4` from a first program to functions, error handling, concurrency, and networking. To run the examples locally, [install Razum](install.md) and save your code in a `.rz` file.

## Print a line

Save this as `hello.rz`:

```razum
import (
    "fmt"
)

func main() {
    fmt.Println("Hello, world!")
}
```

```sh
rzc hello.rz --run
```

Every import uses `import ( ... )` (quotes are optional: both `import ( "fmt" )` and `import ( fmt )` work). Execution starts in `func main()`. `fmt.Println` prints any number of space-separated values followed by a newline.

## Variables and constants

```razum
import (
    "fmt"
)

func main() {
    apples := 3
    fmt.Println(apples)
    apples = 5
    fmt.Println(apples)

    const limit = 100
    fmt.Println("limit =", limit)
}
```

`:=` declares a new variable and infers its type automatically (`int` for whole numbers, `float` for decimals, `string` for text, `bool` for `true`/`false`). Use `var name Type` when you want an explicit type or a zero-initialized value, and `const` for compile-time constants.

## Formatting and combining strings

Use `f"..."` to interpolate expressions, or `+` to join strings:

```razum
import (
    "fmt"
)

func main() {
    tickets := 12
    user := "Ada"
    msg := "Hello, " + user + "!"
    fmt.Println(msg, f"Tickets left: {tickets}")
}
```

Heap strings and slices are freed automatically at scope exit with zero garbage collector.

## Reading input and command-line arguments

Read interactive input with `stdio` (`input`, `read_int`, `read_float`), or read CLI arguments anywhere with `os.Args`:

```razum
import (
    "fmt"
    "os"
    "stdio"
)

func main() {
    if len(os.Args) > 1 {
        fmt.Println("CLI arg:", os.Args[1])
        os.Exit(0)
    }
    name := input("Your name? ")
    if name == "Ada" {
        fmt.Println("Welcome back,", name)
    } else {
        fmt.Println("Hello,", name)
    }
}
```

## Decisions and `switch`

```razum
import (
    "fmt"
    "stdio"
)

func main() {
    score := read_int("Score: ")
    if score >= 50 {
        fmt.Println("pass")
    } else {
        fmt.Println("fail")
    }

    switch score / 10 {
    case 10, 9:
        fmt.Println("grade A")
    case 8:
        fmt.Println("grade B")
    default:
        fmt.Println("keep practicing")
    }
}
```

`if` also supports Go-style init statements: `if n, err := conn.Read(buf); err == nil { ... }`. `switch` cases never fall through implicitly.

## Loops

`for` is the only loop keyword in Razum:

```razum
import (
    "fmt"
)

func main() {
    for i := range 5 {
        fmt.Println("count:", i)
    }

    for i := range(3, 0, -1) {
        fmt.Println("countdown:", i)
    }

    scores := [8, 6, 9]
    total := 0
    for score := range scores {
        total += score
    }
    fmt.Println("total =", total)

    for i, score := range scores {
        fmt.Println(f"[{i}] = {score}")
    }
}
```

Three-clause loops (`for i := 0; i < 10; i++`), condition-only loops (`for x > 0`), and infinite loops (`for { ... }`) all use `for`.

## Functions, methods, and `defer`

You can omit parameter and return types on everyday functions, or write explicit types and multiple return values:

```razum
import (
    "fmt"
)

func double(x) {
    return x * 2
}

type Point struct {
    x, y float
}

func (p *Point) scale(k float) {
    p.x *= k
    p.y *= k
}

func divide(a, b int) (int, error) {
    if b == 0 {
        return 0, "division by zero"
    }
    return a / b, nil
}

func check(e error) {
    if e != nil {
        panic(e)
    }
}

func main() {
    defer fmt.Println("done")
    fmt.Println("double(8) =", double(8))

    var p = Point{3.0, 4.0}
    p.scale(2.0)
    fmt.Println(p.x, p.y)

    q, err := divide(42, 6)
    check(err)
    fmt.Println("42 / 6 =", q)
}
```

## Concurrency with `go`

Launch any function call or inline closure on a detached native OS thread with `go`:

```razum
import (
    "fmt"
    "time"
)

func worker(id int) {
    fmt.Println("worker", id)
}

func main() {
    go worker(1)
    msg := "from closure"
    go func() {
        fmt.Println(msg)
    }()
    time.Sleep(50)
}
```

## Networking

Connect with `"host:port"` addresses just like Go:

```razum
import (
    "fmt"
    "net"
)

func check(e error) {
    if e != nil {
        panic(e)
    }
}

func main() {
    conn, err := net.Dial("udp", "127.0.0.1:9999")
    check(err)
    defer conn.Close()
    n, err := conn.WriteString("hello")
    check(err)
    fmt.Println("sent bytes:", n)
}
```

## Compiler feedback

When you misspell a variable, function, package call, struct field, type, or import, `rzc` prints the exact source line with a caret underline and a suggestion (such as `did you mean 'fmt.Println'?` or `did you forget 'import time'?`).

[Build a project](projects.md#build-a-project) · [Language reference](language.md) · [Standard library](libraries.md)
