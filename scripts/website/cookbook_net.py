NET_RECIPES = [
    (
        "tcp",
        "Simple TCP Server and Client",
        "net.Listen and net.Dial enable TCP_NODELAY automatically and return clean (*NetListener, error) and (*NetConn, error) handles.",
        '''import (
    "fmt"
    "net"
)

func handle_client(conn *NetConn) {
    defer conn.Close()
    var buf [1024]byte
    n, err := conn.Read(buf)
    if err == nil && n > 0 {
        _, _ = conn.Write(buf)
    }
}

func main() {
    ln, err := net.Listen("tcp", "127.0.0.1:8080")
    if err != nil {
        panic(err)
    }
    defer ln.Close()
    fmt.Println("Listening on port", ln.Port())
    for {
        conn, aerr := ln.Accept()
        if aerr == nil {
            go handle_client(conn)
        }
    }
}''',
        "tcp server client socket listen dial accept read write net",
    ),
    (
        "poller",
        "High-Concurrency TCP Server (100k+ Connections)",
        "Combine net.ListenReusePort with net.NewPoller (O(1) epoll on Linux) for single-thread event loops holding 100,000+ connections in under 1 MB of RAM.",
        '''import (
    "net"
)

func main() {
    ln, err := net.ListenReusePort("tcp4", "127.0.0.1:8080")
    if err != nil {
        panic(err)
    }
    defer ln.Close()

    poller, perr := net.NewPoller()
    if perr != nil {
        panic(perr)
    }
    defer poller.Close()

    srv := ln.Socket()
    _ = poller.Add(srv, NET_READ, u64(srv))

    var evs [512]NetPollEvent
    var buf [4096]byte
    for {
        n, werr := poller.Wait(evs, -1)
        if werr != nil {
            break
        }
        for i := 0; i < n; i++ {
            fd := int(evs[i].tag)
            if fd == srv {
                for {
                    c, cerr := ln.AcceptNonBlock()
                    if cerr != nil {
                        break
                    }
                    _ = poller.Add(c, NET_READ, u64(c))
                }
            } else {
                got := net_receive(fd, &buf[0], 4096)
                if got <= 0 {
                    _ = poller.Del(fd)
                    net_close(fd)
                } else {
                    net_send(fd, &buf[0], got)
                }
            }
        }
    }
}''',
        "epoll poller high concurrency c100k reuseport nonblock server net",
    ),
    (
        "udp",
        "UDP Server and Batched Packets (sendmmsg)",
        "Use net.ListenPacket for standard UDP datagrams, or ReadBatch / WriteBatch to move up to 64 packets per syscall.",
        '''import (
    "fmt"
    "net"
)

func main() {
    pc, err := net.ListenPacket("udp4", "127.0.0.1:9000")
    if err != nil {
        panic(err)
    }
    defer pc.Close()
    _ = pc.SetReadBuffer(4194304)

    var buf [1500]byte
    var peer NetAddress
    n, rerr := pc.ReadFrom(buf, &peer)
    if rerr == nil && n > 0 {
        fmt.Println("Received UDP bytes:", n)
        _, _ = pc.WriteTo(buf, &peer)
    }
}''',
        "udp datagram packet sendmmsg recvmmsg listenpacket net",
    ),
    (
        "http",
        "HTTP / HTTPS Client Request",
        "Make HTTPS GET or POST requests with http.Get and http.Post.",
        '''import (
    "fmt"
    "http"
)

func main() {
    resp, err := http.Get("https://example.com")
    if err != nil {
        panic(err)
    }
    defer resp.Close()
    fmt.Println("Status:", resp.status)
    fmt.Println("Body bytes:", len(resp.text()))
}''',
        "http https get post request client web server",
    ),
    (
        "timing",
        "Benchmarking Time, JSON, and SHA-256",
        "Measure elapsed nanoseconds with time.NowMonotonicNs, parse JSON fields, and hash bytes with hardware-accelerated SHA-256.",
        '''import (
    "crypt"
    "fmt"
    "json"
    "text"
    "time"
)

func main() {
    t0 := time.NowMonotonicNs()
    src := "{\\"users\\":42}"
    var toks [16]JsonToken
    n := json_parse(src, length(src), &toks[0], 16)
    idx := json_member(src, &toks[0], n, 0, "users")
    var users int = 0
    _ = json_read_long(src, toks[idx], &users)

    msg := "hello razum"
    var digest [32]byte
    _ = sha256(digest, (*byte)(msg), length(msg))

    elapsed := time.NowMonotonicNs() - t0
    fmt.Println("users:", users, "sha256[0]:", int(digest[0]), "ns:", elapsed)
}''',
        "time sleep monotonic json parse sha256 hash crypto",
    ),
]
