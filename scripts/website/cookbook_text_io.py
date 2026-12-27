TEXT_IO_RECIPES = [
    (
        "files",
        "Read, Write, Append, and Binary Files",
        "Import os for everyday file and directory operations. Strings and byte slices returned by os.ReadFile and os.ReadBytes are freed automatically when they leave scope.",
        '''import (
    "fmt"
    "os"
)

func main() {
    // Write a new text file (overwrites if it already exists).
    if err := os.WriteFile("notes.txt", "line 1\\n"); err != nil {
        panic(err)
    }
    // Append a second line; discard the error explicitly with _.
    _ = os.AppendFile("notes.txt", "line 2\\n")

    if os.Exists("notes.txt") && os.IsFile("notes.txt") {
        sz, _ := os.FileSize("notes.txt")
        body, _ := os.ReadFile("notes.txt")
        fmt.Println("Text file bytes:", sz)
        fmt.Print(body)
    }

    // Write and read raw binary bytes with []byte.
    raw := []byte{0x52, 0x5A, 0x00, 0x04}
    _ = os.WriteBytes("header.bin", raw)
    loaded, rerr := os.ReadBytes("header.bin")
    if rerr == nil {
        fmt.Println("Binary bytes read:", len(loaded), "first byte:", int(loaded[0]))
    }

    // Clean up both temporary files.
    _ = os.Remove("notes.txt")
    _ = os.Remove("header.bin")
}''',
        "read file write file append binary bytes delete exists filesize os",
    ),
    (
        "strings",
        "Strings, Interpolation, and []byte Conversions",
        "Use the text package for managed string helpers, f-strings for formatting, and []byte(s) / string(b) to convert between strings and byte slices.",
        '''import (
    "fmt"
    "text"
)

func main() {
    // Trim whitespace and transform text (results are auto-freed).
    clean := text.Trim("   Hello Razum   ")
    fmt.Println("Reversed:", text.Reverse(clean))
    fmt.Println("Upper:", text.ToUpper(clean))
    fmt.Println("Replaced:", text.Replace(clean, "Razum", "World"))

    // Convert a string to []byte (e.g. for sockets or hashing) and back.
    bytes := []byte(clean)
    bytes[0] = byte(104)
    back := string(bytes)
    fmt.Println("Modified bytes:", back, "len:", len(bytes))

    // Parse numbers and format values with f"..." interpolation.
    n, err := text.ParseInt("42")
    if err == nil {
        msg := f"double({n}) = {n * 2}"
        fmt.Println(msg)
    }
}''',
        "reverse string trim uppercase lowercase replace bytes parse int text fstring",
    ),
    (
        "slices",
        "Slice Literals, Sub-slicing, and append()",
        "Build dynamic slices with []T{...}, grow them with append(s, x), iterate with range, and take zero-copy bounds-checked views with s[lo:hi], s[:hi], or s[lo:].",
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
    // Create a dynamic slice literal and append extra elements.
    nums := []int{10, 20, 30}
    nums = append(nums, 40, 50)

    // Zero-copy sub-slices share memory with nums (bounds-checked).
    mid := nums[1:4]
    head := nums[:2]
    tail := nums[3:]

    fmt.Println("len:", len(nums), "mid:", sum_all(mid), "head:", sum_all(head), "tail:", sum_all(tail))
}''',
        "slice literal append subslice range view dynamic array",
    ),
]
