CORE_RECIPES = [
    (
        "errors",
        "Error Handling with check(err)",
        "Functions that can fail return an error as their last value (nil means success). Unpack both values with a, err := ... and pass err to a tiny helper.",
        '''import (
    "fmt"
    "os"
)

func check(err error) {
    if err != nil {
        panic(err)
    }
}

func main() {
    err := os.WriteFile("hello.txt", "Razum 0.4\\n")
    check(err)

    content, rerr := os.ReadFile("hello.txt")
    check(rerr)
    fmt.Println(content)
}''',
        "error check panic multi return unpack nil",
    ),
    (
        "files",
        "Read, Write, and Append Files",
        "Import os for everyday file operations. os.ReadFile automatically frees the returned string when it goes out of scope.",
        '''import (
    "fmt"
    "os"
)

func main() {
    if err := os.WriteFile("notes.txt", "line 1\\n"); err != nil {
        panic(err)
    }
    _ = os.AppendFile("notes.txt", "line 2\\n")

    if os.Exists("notes.txt") {
        sz, _ := os.FileSize("notes.txt")
        body, _ := os.ReadFile("notes.txt")
        fmt.Println("bytes:", sz)
        fmt.Print(body)
    }
    _ = os.Remove("notes.txt")
}''',
        "read file write file append file delete exists filesize os",
    ),
    (
        "strings",
        "Reverse, Trim, Replace, and Parse Strings",
        "Use the text package for high-level string helpers that return managed strings automatically.",
        '''import (
    "fmt"
    "text"
)

func main() {
    clean := text.Trim("   Hello Razum   ")
    fmt.Println("Reversed:", text.Reverse(clean))
    fmt.Println("Upper:", text.ToUpper(clean))
    fmt.Println("Replaced:", text.Replace(clean, "Razum", "World"))

    n, err := text.ParseInt("42")
    if err == nil {
        fmt.Println("Parsed:", n * 2, "As text:", text.Int(n * 2))
    }
}''',
        "reverse string trim uppercase lowercase replace parse int text",
    ),
    (
        "slices",
        "Slice Literals, Sub-slicing, and append()",
        "Build dynamic slices with []T{...}, grow them with append(s, x), and take zero-copy bounds-checked views with s[lo:hi], s[:hi], or s[lo:].",
        '''import (
    "fmt"
)

func sum_all(xs []int) int {
    total := 0
    for i := 0; i < len(xs); i++ {
        total += xs[i]
    }
    return total
}

func main() {
    nums := []int{10, 20, 30}
    nums = append(nums, 40, 50)
    mid := nums[1:4]
    fmt.Println("len:", len(nums), "mid sum:", sum_all(mid), "first two:", sum_all(nums[:2]))
}''',
        "slice literal append subslice range view dynamic array",
    ),
    (
        "channels",
        "Threads and Passing Strings over Channels",
        "Spawn background OS threads with go and pass strings safely through threads.NewStringChannel without manual locks or pointer casts.",
        '''import (
    "fmt"
    "text"
    "threads"
)

func worker(in_ch *StringChannel, out_ch *StringChannel) {
    msg, ok := in_ch.Receive()
    if ok {
        out_ch.Send(text.Reverse(msg))
    }
}

func main() {
    in_ch := threads.NewStringChannel(4)
    out_ch := threads.NewStringChannel(4)
    defer in_ch.Free()
    defer out_ch.Free()

    go worker(in_ch, out_ch)

    in_ch.Send("Hello Razum")
    reply, _ := out_ch.Receive()
    fmt.Println("Reversed:", reply)
}''',
        "threads channel goroutine go send receive string concurrent",
    ),
]
