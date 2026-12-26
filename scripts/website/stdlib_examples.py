STDLIB_EXAMPLES = {
    "os": '''import (
    "fmt"
    "os"
)

func main() {
    err := os.WriteFile("note.txt", "hello razum\\n")
    if err != nil {
        panic(err)
    }
    text, rerr := os.ReadFile("note.txt")
    if rerr != nil {
        panic(rerr)
    }
    fmt.Println("pid:", os.Getpid(), "text:", text)
    _ = os.Remove("note.txt")
}''',
    "fmt": '''import (
    "fmt"
)

func main() {
    name := "Razum"
    n := 42
    fmt.Println("name:", name, "n:", n)
    fmt.Print(f"formatted: {name} ({n})\\n")
}''',
    "net": '''import (
    "fmt"
    "net"
)

func main() {
    conn, err := net.Dial("tcp", "127.0.0.1:8080")
    if err != nil {
        panic(err)
    }
    defer conn.Close()
    _, _ = conn.WriteString("PING\\n")
    var buf [256]byte
    n, _ := conn.Read(buf)
    fmt.Println("read bytes:", n)
}''',
    "http": '''import (
    "fmt"
    "http"
)

func main() {
    resp, err := http.Get("https://example.com")
    if err != nil {
        panic(err)
    }
    defer resp.Close()
    fmt.Println("status:", resp.status, "len:", len(resp.text()))
}''',
    "threads": '''import (
    "fmt"
    "threads"
)

func main() {
    ch := channel_new(8)
    go func() {
        ch.put(21 * 2)
    }()
    fmt.Println("received:", ch.take())
    ch.free()
}''',
    "crypt": '''import (
    "crypt"
    "fmt"
)

func main() {
    var digest [32]byte
    sha256(as_bytes("hello"), digest)
    fmt.Println("byte 0:", int(digest[0]))
}''',
    "json": '''import (
    "fmt"
    "json"
)

func main() {
    doc := json_parse("{\\"count\\":30}")
    val := json_member(doc, "count")
    fmt.Println("count:", json_read_long(val))
}''',
    "math": '''import (
    "fmt"
    "math"
)

func main() {
    fmt.Println("gcd:", gcd(84, 36))
    fmt.Println("prime:", is_prime(97))
    fmt.Println("sqrt:", sqrt(2.0))
}''',
    "text": '''import (
    "fmt"
    "text"
)

func main() {
    s := "razum"
    fmt.Println("len:", length(s), "has az:", contains(s, "az"))
}''',
    "time": '''import (
    "fmt"
    "time"
)

func main() {
    t0 := time.NowMonotonicNs()
    time.Sleep(10)
    fmt.Println("elapsed ns:", time.NowMonotonicNs() - t0)
}''',
    "array": '''import (
    "array"
    "fmt"
)

func main() {
    var nums [5]int = {42, 7, 19, 3, 25}
    quick_sort(nums)
    fmt.Println("min:", nums[0], "max:", nums[4], "sum:", sum(nums))
}''',
    "archive": '''import (
    "archive"
    "fmt"
)

func main() {
    var out [256]byte
    n := gzip_compress(as_bytes("hello"), out)
    fmt.Println("compressed bytes:", n)
}''',
    "process": '''import (
    "fmt"
    "process"
)

func main() {
    fmt.Println("cpu count:", process_task_count())
}''',
    "gui": '''import (
    "gui"
)

program gui

func main() {
    _ = 0
}''',
    "android": '''import (
    "android"
)

export func Java_com_example_App_add(env *byte, cls *byte, a i32, b i32) i32 {
    android_log(ANDROID_LOG_INFO, "Razum", "add")
    return a + b
}''',
    "stdio": '''import (
    "stdio"
)

func main() {
    print("Hello from stdio")
    flush_output()
}''',
    "program": '''import (
    "fmt"
)

func main() {
    buf := new(int, 4)
    buf[0] = 42
    fmt.Println(buf[0])
    free(buf)
}''',
}
