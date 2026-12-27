DATA_RECIPES = [
    (
        "json",
        "Parsing JSON Objects with json.Parse",
        "Use json.Parse to decode JSON into a *JsonDoc handle, then read typed fields with GetString, GetInt, GetBool, and GetFloat.",
        '''import (
    "fmt"
    "json"
)

func main() {
    raw := "{\\"app\\":\\"razum\\",\\"port\\":8080,\\"tls\\":true}"

    // Parse the JSON string and free the document when main() exits.
    doc, err := json.Parse(raw)
    if err != nil {
        panic(err)
    }
    defer doc.Close()

    // Each getter returns (value, found).
    app, _ := doc.GetString("app")
    port, ok_port := doc.GetInt("port")
    tls, _ := doc.GetBool("tls")

    if ok_port {
        fmt.Println("app:", app, "port:", port, "tls:", tls)
    }
}''',
        "json parse decode object getstring getint getbool config",
    ),
    (
        "sha256",
        "Hashing Bytes with Hardware-Accelerated SHA-256",
        "Compute 32-byte SHA-256 digests with crypt.sha256 (automatically uses x86-64 SHA-NI hardware instructions when supported by the CPU).",
        '''import (
    "crypt"
    "fmt"
)

func main() {
    // Convert any string to []byte before hashing.
    msg := []byte("hello razum")

    // Allocate a 32-byte output buffer on the stack (zero heap allocation).
    var digest [32]byte
    _ = sha256(digest, &msg[0], len(msg))

    fmt.Println("SHA-256 first 4 bytes:", int(digest[0]), int(digest[1]), int(digest[2]), int(digest[3]))
}''',
        "sha256 hash digest crypto crypt checksum",
    ),
    (
        "aes_gcm",
        "Authenticated Encryption with AES-GCM",
        "Pre-expand an AesGcmKey once and reuse it to encrypt and authenticate messages with AES-128-GCM (hardware AES-NI + PCLMULQDQ / VAES accelerated).",
        '''import (
    "crypt"
    "fmt"
)

func main() {
    // 16-byte AES-128 key and 12-byte unique nonce.
    var key [16]byte
    var nonce [12]byte
    for i := 0; i < 16; i++ {
        key[i] = byte(i + 1)
    }
    nonce[0] = byte(7)

    // Pre-expand the key schedule once so repeated encrypts stay fast.
    var gcm AesGcmKey
    aes_gcm_key_init(gcm, key, 16)

    plain := []byte("secret payload")
    aad := []byte("header")
    // Ciphertext buffer needs len(plain) + 16 bytes for the GCM auth tag.
    var sealed [30]byte
    n := aes_gcm_key_encrypt(sealed, gcm, &nonce[0], &aad[0], len(aad), &plain[0], len(plain))
    fmt.Println("Sealed bytes (ciphertext + 16B tag):", n)
}''',
        "aes gcm encrypt decrypt crypto authenticated key nonce",
    ),
    (
        "timing",
        "Benchmarking Code and Sorting Slices",
        "Measure elapsed time in nanoseconds with time.NowMonotonicNs and sort integer slices in place with array_sort_int.",
        '''import (
    "array"
    "fmt"
    "time"
)

func main() {
    // Build a slice in descending order.
    nums := make([]int, 10000)
    for i := 0; i < len(nums); i++ {
        nums[i] = len(nums) - i
    }

    // Read the monotonic clock before and after the work.
    t0 := time.NowMonotonicNs()
    array_sort_int(nums)
    elapsed_us := (time.NowMonotonicNs() - t0) / 1000

    fmt.Println("First:", nums[0], "Last:", nums[len(nums) - 1], "Time (us):", elapsed_us)
}''',
        "benchmark time monotonic nanoseconds sort array performance",
    ),
]
