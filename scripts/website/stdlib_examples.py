STDLIB_EXAMPLES = {
    "os": '''import (
    "os"
    "stdio"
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
    ch := threads.NewStringChannel(8)
    defer ch.Free()
    go func() {
        ch.Send("hello from thread")
    }()
    msg, _ := ch.Receive()
    fmt.Println("received:", msg)
}''',
    "crypt": '''import (
    "crypt"
    "stdio"
)

func main() {
    fmt.Println("BLAKE3:", crypt.Blake3Hex("hello"))
    masked := crypt.XorString("secret", "key")
    plain := crypt.XorKey(masked, []byte("key"))
    fmt.Println("XOR roundtrip:", string(plain))

    kp, err := crypt.MlKem768Keygen()
    if err != nil {
        panic(err)
    }
    defer kp.Close()
    enc, _ := crypt.MlKem768Encaps(kp.PublicKey())
    defer enc.Close()
    ss2, _ := crypt.MlKem768Decaps(enc.Ciphertext(), kp.SecretKey())
    fmt.Println("ML-KEM-768 match:", crypt.Equal(enc.SharedSecret(), ss2))
}''',
    "json": '''import (
    "fmt"
    "json"
)

func main() {
    doc, err := json.Parse("{\\"name\\":\\"Razum\\",\\"count\\":30}")
    if err != nil {
        panic(err)
    }
    defer doc.Close()
    name, _ := doc.GetString("name")
    count, _ := doc.GetInt("count")
    fmt.Println(name, "count:", count)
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
    s := text.Trim("  razum  ")
    fmt.Println("rev:", text.Reverse(s), "upper:", text.ToUpper(s))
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
    array_sort_int(nums)
    fmt.Println("min:", nums[0], "max:", nums[4], "sum:", array_sum_int(nums))
}''',
    "collections": '''import (
    "collections"
    "stdio"
    "threads"
)

func main() {
    nums := VecNew[int]()
    defer nums.Free()
    nums.Push(10)
    nums.Push(20)
    var val int = 0
    _ = nums.PopInto(&val)

    scores := StrMapNew[int]()
    defer scores.Free()
    scores.Set("alice", 95)
    got, ok := scores.Get("alice")

    seen := StrSetNew()
    defer seen.Free()
    _ = seen.Add("razum")

    ch := ChanNew[int](4)
    defer ch.Free()
    go func() {
        ch.Send(got)
        ch.Close()
    }()
    var out int = 0
    _ = ch.RecvInto(&out)
    print(val, ok, seen.Has("razum"), out)
}''',
    "archive": '''import (
    "archive"
    "fmt"
)

func main() {
    rc := gzip_compress("input.txt", "input.txt.gz")
    fmt.Println("status:", rc)
}''',
    "process": '''import (
    "os"
    "process"
    "stdio"
)

func main() {
    fmt.Println("cpu count:", process.CpuCount())

    p, err := process.Attach(os.Getpid())
    if err != nil {
        panic(err)
    }
    defer p.Close()

    secret := 1337
    val, _ := p.ReadInt(int(&secret))
    _ = p.WriteInt(int(&secret), 9001)
    fmt.Println("read:", val, "after write:", secret)
}''',
    "gui": '''import (
    "gui"
)

func main() int {
    if !gui_open("Razum Studio", 1024, 680) {
        return 1
    }
    gui_apply_theme_preset(GUI_THEME_TOKYO_NIGHT)
    var split_r float = 0.28
    var dock_side i32 = GUI_DOCK_LEFT
    var blur_amt float = 0.65
    var ed GuiTextEditor
    gui_text_editor_init(&ed, "func main() {\\n    print(\\"hello gui\\")\\n}\\n")
    for gui_frame() {
        var lw float = 0.0
        var rw float = 0.0
        gui_split_h(&split_r, gui_available_width(), 620.0, &lw, &rw)
        gui_begin_row()
        gui_begin_column(lw)
        gui_dock_bar("Inspector", &dock_side)
        gui_begin_glass_panel(14, 16)
        gui_slider_float("Glass Blur", &blur_amt, 0.0, 1.0)
        if gui_button("Open File...") {
            _ = gui_open_file_dialog("Open Razum Source", "*.rz")
        }
        gui_end()
        gui_end()
        gui_begin_column(rw)
        gui_text_editor(&ed, 540.0, true)
        gui_end()
        gui_end()
        gui_watermark("RAZUM UI", "Glass + ImGui", 16, 12)
    }
    gui_close()
    return 0
}''',
    "android": '''import (
    "android"
)

export func Java_com_example_App_add(env *byte, cls *byte, a i32, b i32) i32 {
    android.LogInfo("Razum", "add")
    return a + b
}''',
    "stdio": '''import (
    "stdio"
)

func main() {
    name := "Razum"
    n := 42
    fmt.Println("name:", name, "n:", n)
    stdio.Print(f"formatted: {name} ({n})\\n")
    stdio.Eprintln("stderr note")
}''',
    "flag": '''import (
    "flag"
    "os"
    "stdio"
)

func main() {
    host := flag.String("host", "127.0.0.1", "bind host")
    port := flag.Int("port", 8080, "listen port")
    verbose := flag.Bool("verbose", false, "enable verbose logs")
    err := flag.Parse(os.Args)
    if err != nil {
        panic(err)
    }
    fmt.Println("host:", *host, "port:", *port, "verbose:", *verbose)
}''',
    "log": '''import (
    "log"
)

func main() {
    log.SetLevel(LOG_DEBUG)
    log.Info("server starting")
    log.InfoKV("listening", "addr", "127.0.0.1:8080")
    log.SetJson(true)
    log.Warn("switching to json logs")
}''',
    "url": '''import (
    "stdio"
    "url"
)

func main() {
    u, err := url.Parse("https://example.com:8443/api/search?q=hello%20world&page=2#top")
    if err != nil {
        panic(err)
    }
    defer u.Close()
    fmt.Println(u.scheme, u.host, u.port, u.path, "q =", u.Query("q"))
}''',
    "regex": '''import (
    "regex"
    "stdio"
)

func main() {
    re, err := regex.Compile("[a-z]+-[0-9]+")
    if err != nil {
        panic(err)
    }
    defer re.Close()
    m := re.Find("order id: item-42 ready")
    defer m.Close()
    fmt.Println("matched:", m.matched, "text:", m.text)
    fmt.Println("replaced:", re.ReplaceAll("a-1 and b-2", "X"))
}''',
    "csv": '''import (
    "csv"
    "stdio"
)

func main() {
    doc, err := csv.Parse("name,score\\nAlice,95\\nBob,88\\n")
    if err != nil {
        panic(err)
    }
    defer doc.Close()
    for r := 0; r < doc.RowCount(); r++ {
        fmt.Println(doc.Cell(r, 0), "->", doc.Cell(r, 1))
    }
}''',
    "toml": '''import (
    "stdio"
    "toml"
)

func main() {
    doc, err := toml.Parse("[server]\\nhost = \\"127.0.0.1\\"\\nport = 8080\\n")
    if err != nil {
        panic(err)
    }
    defer doc.Close()
    host, _ := doc.GetString("server.host")
    port, _ := doc.GetInt("server.port")
    fmt.Println(host, port)
}''',
    "yaml": '''import (
    "stdio"
    "yaml"
)

func main() {
    doc, err := yaml.Parse("server:\\n  host: localhost\\n  port: 8080\\n")
    if err != nil {
        panic(err)
    }
    defer doc.Close()
    host, _ := doc.GetString("server.host")
    port, _ := doc.GetInt("server.port")
    fmt.Println(host, port)
}''',
    "sql": '''import (
    "sql"
    "stdio"
)

func main() {
    db, err := sql.Open("memory", "")
    if err != nil {
        panic(err)
    }
    defer db.Close()
    _, _ = db.Exec("CREATE TABLE users (id INT, name TEXT)")
    _, _ = db.Exec("INSERT INTO users VALUES (1, 'Alice'), (2, 'Bob')")
    rows, qerr := db.Query("SELECT id, name FROM users ORDER BY id ASC")
    if qerr != nil {
        panic(qerr)
    }
    defer rows.Close()
    for rows.Next() {
        fmt.Println(rows.GetInt(0), rows.GetString(1))
    }
}''',
    "image": '''import (
    "image"
    "stdio"
)

func main() {
    img := image.New(32, 32)
    defer img.Close()
    img.Fill(10, 10, 14, 255)
    img.FillRect(4, 4, 24, 24, 249, 115, 22, 255)
    png := image.EncodePNG(img)
    fmt.Println("PNG bytes:", len(png))
}''',
    "testing": '''import (
    "testing"
)

func add(a int, b int) int {
    return a + b
}

func test_add() {
    testing.EqualInt(add(2, 3), 5, "2 + 3")
    testing.Assert(add(-1, 1) == 0, "inverse")
}''',
}
