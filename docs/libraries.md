# Razum 0.4 Standard Library Reference

Import libraries with `import ( ... )` (both quoted and unquoted names work, e.g. `import ( "fmt" )` or `import ( fmt )`). Unused library functions and globals are skipped during checking and stripped by dead-code elimination.

## `fmt`

Go-style formatted console output (wraps `stdio`, zero overhead).

- `fmt.Println(args...)` — prints 0, 1, or multiple space-separated values of any scalar/string type followed by a newline.
- `fmt.Print(args...)` — prints values without a trailing newline.

```razum
import (
    "fmt"
)

func main() {
    x := 42
    fmt.Println("answer =", x, f"(hex: {x})")
}
```

## `os`

Unified portable process, environment, argument, and filesystem library under `libraries/os/` across all 30 targets (`linux`, `windows`, `winsock`, `filesystem`, and `wasm` backends share this package; on `wasip1-wasm`, unsupported host calls return an error or stub).

- `os.Args` — command-line arguments available from any function without declaring parameters on `func main()`:
  - `len(os.Args)` (`int`)
  - `os.Args[i]` (`string`, bounds-checked)
  - `for i, arg := range os.Args` / `for arg := range os.Args`
- **Files & directories:**
  - `os.ReadFile(path string) (string, error)` — reads an entire file into a string.
  - `os.WriteFile(path string, content string) error` — writes (or overwrites) a file.
  - `os.AppendFile(path string, content string) error` — appends text to a file.
  - `os.Exists(path string) bool` — checks whether a path exists.
  - `os.IsDir(path string) bool` — checks whether a path is a directory.
  - `os.IsFile(path string) bool` — checks whether a path is a regular file.
  - `os.FileSize(path string) (int, error)` — returns a file's size in bytes.
  - `os.Rename(old_path string, new_path string) error` — renames or moves a file or directory.
  - `os.Remove(path string) error` — removes a file.
  - `os.RemoveDir(path string) error` — removes an empty directory.
  - `os.Mkdir(path string) error` — creates a directory.
  - `os.MkdirAll(path string) error` — creates a directory and any missing parent directories.
  - `os.Getwd() (string, error)` — returns the current working directory.
  - `os.Chdir(path string) error` — changes the current working directory.
- **Process & environment:**
  - `os.Getenv(name string) string` — returns the value of an environment variable or `""` if unset.
  - `os.Exit(code int)` — immediately exits the process with status `code`.
  - `os.Getpid() int` — returns the current process ID.

Backwards-compatible submodule aliases remain supported: `import ( "linux" )`, `import ( "windows" )`, `import ( "winsock" )`, and `import ( "filesystem" )` resolve directly to `libraries/os/{linux,windows,winsock,filesystem}/`.

```razum
import (
    "fmt"
    "os"
)

func main() {
    if len(os.Args) < 2 {
        fmt.Println("usage: app <target>")
        os.Exit(1)
    }
    data, err := os.ReadFile(os.Args[1])
    if err != nil {
        panic(err)
    }
    fmt.Println("bytes:", len(data), "pid:", os.Getpid())
}
```

## `android`

JNI constants and direct Android Logcat logging (`libraries/android/`, targeting `android-arm64`, `android-x64`, `android-armv7`, and `android-x86`; falls back to `stderr` on desktop Linux):

- **Logcat functions:** `android.Log(priority i32, tag string, message string)`, `android.LogDebug(tag string, message string)`, `android.LogInfo(tag string, message string)`, `android.LogWarn(tag string, message string)`, `android.LogError(tag string, message string)`.
- **JNI types & constants:** `JniMethod`, `JNI_FALSE`, `JNI_TRUE`, `JNI_OK`, `JNI_ERR`, `JNI_EDETACHED`, `JNI_EVERSION`, `JNI_ENOMEM`, `JNI_EEXIST`, `JNI_EINVAL`, `JNI_COMMIT`, `JNI_ABORT`, `JNI_VERSION_1_2`, `JNI_VERSION_1_4`, `JNI_VERSION_1_6`.
- **Log priority constants:** `ANDROID_LOG_UNKNOWN`, `ANDROID_LOG_DEFAULT`, `ANDROID_LOG_VERBOSE`, `ANDROID_LOG_DEBUG`, `ANDROID_LOG_INFO`, `ANDROID_LOG_WARN`, `ANDROID_LOG_ERROR`, `ANDROID_LOG_FATAL`, `ANDROID_LOG_SILENT`.

## `stdio`

Direct console I/O and interactive prompts:

- `print(args...)` / `printf(args...)` — variadic console output (newline / no newline).
- `input([prompt string]) string` — reads a line of text (returns an automatically freed heap string).
- `read_int([prompt string]) i32`, `read_long([prompt string]) int`, `read_float([prompt string]) float`, `read_double([prompt string]) float`.
- `flush_output()` — flushes buffered stdout.

## `time`

Clocks, timestamps, and sleeping across all 30 targets:

- `time.Sleep(milliseconds int)` — sleeps for `milliseconds` ms.
- `time.NowUnixMs() int` — current Unix timestamp in milliseconds.
- `time.NowMonotonicNs() int` — monotonic clock in nanoseconds.
- `time_monotonic_ns() int`, `time_unix_us() int`, `time_format_utc(unix_us int, out []char) i32`.

## `net`

Three-tier networking library spanning Go-style high-level networking, mid-level checked packet construction, and bare-metal raw sockets/ioctls.

### Tier 1 — Go-style `net.Dial` / `net.Listen` & easy structs

Accepts `"1.1.1.1:80"`, `"example.com:443"`, `"[::1]:8080"`, and `":8080"` directly (no manual IP/port splitting required):

- `net.Dial(network string, address string) (*NetConn, error)` — supports `"tcp"`, `"tcp4"`, `"tcp6"`, `"udp"`, `"udp4"`, `"udp6"`.
- `net.DialTimeout(network string, address string, timeout_ms i32) (*NetConn, error)`.
- `net.Listen(network string, address string) (*NetListener, error)` — supports `"tcp"`, `"tcp4"`, `"tcp6"`.
- `net.SplitHostPort(address string, host []char, port *i32) bool`.
- `NetConn` methods:
  - `conn.Write(data []byte) (int, error)` — accepts `nil` (sends a 0-byte UDP datagram on UDP connections).
  - `conn.WriteString(payload string) (int, error)`
  - `conn.Read(buffer []byte) (int, error)`
  - `conn.SetTimeout(timeout_ms i32) error`
  - `conn.Socket() int`, `conn.LocalPort() i32`, `conn.RemotePort() i32`
  - `conn.Close() error` — closes the socket and frees `conn` (use `defer conn.Close()`).
- `NetListener` methods: `ln.Accept() (*NetConn, error)`, `ln.Port() i32`, `ln.Socket() int`, `ln.Close() error`.
- Stack-allocated easy structs (zero heap allocation, exposing `.socket` directly):
  - `TcpListener`: `listen(host, port)`, `accept(&conn)`, `port()`, `close()`.
  - `TcpConn`: `connect(host, port)`, `connect_timeout(host, port, ms)`, `send(text)`, `send_bytes(data)`, `recv(buf)`, `recv_exact(buf)`, `peek(buf)`, `read_line(buf, ms)`, `write_line(line, ms)`, `set_timeout(ms)`, `set_nodelay(on)`, `set_keepalive(on)`, `shutdown(how)`, `close()`.
  - `UdpSocket`: `bind(host, port)`, `open_v4()`, `open_v6()`, `send_to(host, port, data)`, `send_text(host, port, text)`, `send_addr(&addr, data)`, `recv_from(buf, &peer)`, `peek_from(buf, &peer)`, `set_broadcast(on)`, `join_multicast(group, iface)`, `leave_multicast(group, iface)`, `set_multicast_ttl(ttl)`, `set_multicast_loop(on)`, `set_timeout(ms)`, `port()`, `close()`.

### Tier 2 — Checked `NetPacket` builder & reader (`libraries/net/packet/`)

Zero-allocation caller-owned packet builder/reader (`NetPacket`) with bounds-checked big-endian and little-endian integers (`put_u8`, `put_be16`, `put_be32`, `put_be64`, `put_le16`, `put_le32`, `put_bytes`, `get_u8`, `get_be16`, `get_be32`, `get_bytes`, `skip`, `remaining`), plus IPv4 header + checksum (`put_ipv4_header`, `checksum`) and UDP header helpers.

### Tier 3 — Bare-bone / raw networking (`libraries/net/socket/`, `libraries/net/interface/`, `libraries/net/raw/`)

- Low-level socket primitives: `net_open`, `net_bind`, `net_listen`, `net_accept`, `net_connect`, `net_connect_for`, `net_send`, `net_receive`, `net_send_to`, `net_receive_from`, `net_shutdown`, `net_close`, `net_wait`, `net_wait_many`, `net_set_blocking`, `net_set_timeout`.
- Per-call flags & peek: `net_receive_flags`, `net_receive_from_flags`, `net_send_flags`, `net_send_to_flags`, `net_peek` (`NET_MSG_PEEK`, `NET_MSG_DONTWAIT`, `NET_MSG_WAITALL`, `NET_MSG_OOB`, `NET_MSG_MORE`, etc.).
- Vectored / scatter-gather I/O: `net_send_msg`, `net_receive_msg` (`NetMessage`, `NetIoVec`), `net_send_vectored`, `net_receive_vectored`.
- Socket & multicast options: `net_set_option`, `net_get_option`, `net_set_reuse_address`, `net_set_reuse_port`, `net_set_broadcast`, `net_set_keepalive`, `net_set_send_buffer`, `net_set_receive_buffer`, `net_set_ttl`, `net_multicast_join`, `net_multicast_leave`, `net_multicast_ttl`, `net_multicast_loop`.
- Interface inspection & ioctls: `net_ioctl`, `net_interface_index`, `net_interface_info`, `net_list_interfaces` (`NetInterface`), `net_local_address`, `net_peer_address`, `net_address_format`, `net_resolve`.
- Raw sockets & frames: `AF_PACKET` Ethernet/ARP frames on Linux and native raw IP/ICMP on Linux & Windows.

## `http`

Three-tier HTTP/HTTPS server and client library.

### Tier 1 — Go-style package API

- `http.Get(url string) (*HttpClientResponse, error)` — pure-Razum HTTP/1.1 client (all 30 targets; handles chunked encoding and custom headers).
- `http.Post(url string, content_type string, body string) (*HttpClientResponse, error)`.
- `http.HandleFunc(pattern string, handler func(*HttpRequest, *HttpResponse))`.
- `http.ListenAndServe(addr string, handler func(*HttpRequest, *HttpResponse)) error` — accepts `":8080"` or `"127.0.0.1:8080"`.
- `HttpClientResponse` methods: `resp.status`, `resp.text()` / `resp.body_text()`, `resp.header(key, buf)`, `resp.Close()`.

### Tier 2 — Express/Chi-style `HttpServer` methods

```razum
import (
    "http"
)

func user_handler(req *HttpRequest, res *HttpResponse) {
    id := req.param("id")
    res.status(200).header("X-App", "Razum").json(f"{\"id\":\"{id}\"}")
}

func main() {
    srv := http_new()
    srv.use(func_middleware)
    srv.get("/users/:id", user_handler)
    srv.static("/assets", "public")
    srv.not_found(custom_404)
    srv.serve("127.0.0.1", 8080)
}
```

- `HttpServer` methods: `get`, `post`, `put`, `patch`, `del`, `any`, `route`, `static`, `use` (middleware returning `bool`), `not_found`, `workers`, `max_body`, `timeouts`, `listen`, `listen_tls`, `start`, `wait`, `stop`, `port`, `serve`.
- `HttpRequest` methods: `header(key)`, `query(key, buf)`, `param(key)`, `body_text(buf)`.
- Chainable `HttpResponse` methods: `status(code)`, `header(key, val)`, `content_type(mime)`, `text(body)`, `html(body)`, `json(body)`, `redirect(code, url)`, `write(text)`, `write_bytes(data)`, `error(code, msg)`.

### Tier 3 — Low-level & HTTPS/WebSocket

- `http_parse_url(url, &parsed)` (`HttpUrl`), `http_request(&resp, &call)`, `http_get`, `http_post`.
- `http_fetch` / `http_fetch_get` — unified `http://` and verified `https://` client (native WinHTTP on Windows, embedded libcurl helper on Linux x64/ARM64/RISC-V64).
- Native TLS server (`http_listen_tls`) and secure WebSockets (`http_wss_open`, `http_wss_send`, `http_wss_receive`, `http_wss_close`).

## `threads`

Native OS threads, lock-free channels, atomics, mutexes, and wait groups (for simple detached concurrency, use the built-in `go` keyword without needing to import `threads`).

- **Threads:** `thread_start(work func(int), arg int) int`, `thread_join(h)`, `thread_detach(h)`, `thread_sleep(ms u32)`, `thread_yield()`, `cpu_count() i32`.
- **Channels (`Channel`):** `channel_new(capacity)`, methods `ch.send(value)`, `v, ok := ch.receive()`, `ch.close()`. Uses lock-free Vyukov bounded MPMC ring with spin-then-futex wake coalescing.
- **Synchronization:** `Mutex` (`mutex_lock`, `mutex_try_lock`, `mutex_unlock`), `WaitGroup` (`wait_group_add`, `wait_group_done`, `wait_group_wait`).
- **Atomics:** `atomic_load`, `atomic_store`, `atomic_add`, `atomic_exchange`, `atomic_compare_exchange`, `atomic_pause`.

## `filesystem`

Cross-platform file and directory I/O (`File` struct with methods `f.open(path, mode)`, `f.write(data)`, `f.write_line(text)`, `f.read_line(buf)`, `f.flush()`, `f.seek(offset, whence)`, `f.tell()`, `f.close()`), checked `FileBuffer` (`buf.read`, `buf.view`), plus path/directory helpers (`file_exists`, `directory_exists`, `make_directory`, `remove_file`, `copy_file`, `rename_path`, `list_directory`).

## `crypt`

Hardware-accelerated cryptography (runtime-detected SHA-NI, AES-NI, PCLMULQDQ, VAES+VPCLMULQDQ on x86-64, plus portable fallback across all 30 targets):

- `sha256`, `sha512`, `hmac_sha256`, `pbkdf2_sha256`, `hkdf_sha256`, `random_bytes`, `constant_time_equals`.
- One-shot `aes_gcm_encrypt` / `aes_gcm_decrypt` and reusable key-schedule `AesGcmKey` (`key.init(raw_key)`, `key.encrypt(...)`, `key.decrypt(...)`, `key.close()`).
- `x25519`, `ed25519`, `chacha20_poly1305`.

## `json`, `text`, `math`, `array`, `process`, `archive`, `gui`

- **`json`:** Fast streaming & DOM JSON parser/writer (`json_parse`, `json_get`, `json_string`, `json_number`, `json_bool`, `json_array_length`, `json_write_*`).
- **`text`:** `length`, `equals`, `equals_ignore_case`, `starts_with`, `ends_with`, `contains`, `copy`, `concat`, `parse_int`, `parse_long`, `parse_double`, `format_int`, `text_find_byte`.
- **`math`:** `sqrt`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`, `exp`, `log`, `log10`, `pow`, `floor`, `ceil`, `round`, `fabs`, `fmod`, `PI`, `E` (hardware instructions on x64/ARM64/RISC-V64, IEEE-754 soft-float on Linux32).
- **`array`:** `sort`, `reverse`, `find`, `sum`, `min`, `max`, `fill` across numeric slice types.
- **`process`:** Spawn child processes with captured stdin/stdout/stderr and exit code (`process_run`, `process_run_from`).
- **`archive`:** Read/write `.zip`, `.tar`, `.tar.gz`, `.tar.zst` archives (`libarchive` on Linux, `archiveint.dll` on Windows).
- **`gui`:** Native desktop windows, software/GDI+ 2D drawing, widgets, clipboard, and input (Win32+GDI+ on Windows; native Wayland & X11 on Linux).
- **`linux` / `windows` / `winsock`:** Direct OS syscall (`system_call`, `system_call6`, ABI constants across all Linux ABIs) and Win32/Winsock FFI bindings (backwards-compatible aliases under `libraries/os/`).
