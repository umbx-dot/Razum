CORE_RECIPES = [
    (
        "errors",
        "Error Handling with check(err) and Custom Errors",
        "Functions that can fail return an error as their last value (nil means success). Unpack both values with a, err := ... and handle errors with a tiny helper.",
        '''import (
    "fmt"
    "os"
)

// Reusable helper: stops the program immediately if an error happened.
func check(err error) {
    if err != nil {
        panic(err)
    }
}

// Returning (int, error): return nil on success, or a message string on failure.
func divide(a int, b int) (int, error) {
    if b == 0 {
        return 0, "cannot divide by zero"
    }
    return a / b, nil
}

func main() {
    // Check an error directly with if err != nil.
    q, derr := divide(20, 4)
    if derr != nil {
        fmt.Println("Math error:", derr)
        os.Exit(1)
    }
    fmt.Println("20 / 4 =", q)

    // Or pass the error straight to check() for concise scripts.
    err := os.WriteFile("hello.txt", "Razum 0.4\\n")
    check(err)

    content, rerr := os.ReadFile("hello.txt")
    check(rerr)
    fmt.Print(content)
    _ = os.Remove("hello.txt")
}''',
        "error check panic multi return unpack nil custom error",
    ),
    (
        "cli",
        "Command-Line Arguments, Environment Variables, and Exit Codes",
        "Read arguments directly from os.Args without declaring main parameters, look up environment variables with os.Getenv, and exit with os.Exit.",
        '''import (
    "fmt"
    "os"
    "text"
)

func main() {
    // os.Args[0] is the executable path; user arguments start at index 1.
    if len(os.Args) < 2 {
        fmt.Println("Usage:", os.Args[0], "<count>")
        os.Exit(1)
    }

    // Parse the first argument from text into an integer.
    count, err := text.ParseInt(os.Args[1])
    if err != nil {
        fmt.Println("Invalid number:", os.Args[1])
        os.Exit(1)
    }

    // Read an environment variable (returns "" if not set).
    user := os.Getenv("USER")
    if len(user) == 0 {
        user = "friend"
    }
    fmt.Println("Hello", user, "- pid:", os.Getpid(), "count:", count)
}''',
        "args cli argv flags getenv env exit pid os.Args",
    ),
    (
        "structs",
        "Structs, Methods, defer, and Automatic Cleanup",
        "Group fields with type Name struct, attach methods with a receiver, use defer for guaranteed cleanup, and clone() when an independent copy needs to escape scope.",
        '''import (
    "fmt"
    "text"
)

type User struct {
    name string
    score int
}

// Value receiver: reads fields without mutating the caller's struct.
func (u User) describe() string {
    return f"{u.name} (score: {u.score})"
}

// Pointer receiver: mutates the struct in place.
func (u *User) add_points(pts int) {
    u.score += pts
}

func main() {
    // defer runs automatically when main() returns, in reverse order.
    defer fmt.Println("Cleanup finished.")

    var u User
    u.name = "Alice"
    u.score = 10
    u.add_points(25)

    // b := a creates a zero-cost alias; use clone() for an independent copy.
    tag := text.ToUpper(u.name)
    saved := clone(tag)
    fmt.Println(u.describe(), "tag:", saved)
}''',
        "struct method receiver pointer defer ownership clone raii",
    ),
]
