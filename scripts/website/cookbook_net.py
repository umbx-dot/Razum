NET_RECIPES = [
    (
        "tcp_server",
        "Concurrent TCP Echo Server (1 Coroutine per Client)",
        "net.Listen and conn.Read/Write integrate automatically with Razum's epoll netpoller inside go coroutines, letting you write simple blocking-style code that handles thousands of live connections in a few megabytes of RAM.",
        '''import (
    "fmt"
    "net"
)

func handle_client(conn *NetConn) {
    // Always close the client socket when this coroutine finishes.
    defer conn.Close()
    var buf [1024]byte
    for {
        // Parks this coroutine on epoll until data arrives (does not block an OS thread).
        n, err := conn.Read(buf)
        if err != nil || n <= 0 {
            break
        }
        // Echo back only the exact bytes that were read.
        _, werr := conn.Write(buf[:n])
        if werr != nil {
            break
        }
    }
}

func main() {
    ln, err := net.Listen("tcp", "127.0.0.1:8080")
    if err != nil {
        panic(err)
    }
    defer ln.Close()
    fmt.Println("TCP echo server listening on port", ln.Port())

    for {
        conn, aerr := ln.Accept()
        if aerr == nil {
            // Spawn a lightweight coroutine for each incoming connection.
            go handle_client(conn)
        }
    }
}''',
        "tcp server socket listen accept read write echo coroutine net",
    ),
    (
        "tcp_client",
        "TCP Client with Timeout",
        "Connect to any host:port using net.Dial or net.DialTimeout, send bytes or strings, and read the server's reply.",
        '''import (
    "fmt"
    "net"
)

func main() {
    // Connect with a 3-second timeout (TCP_NODELAY is enabled automatically).
    conn, err := net.DialTimeout("tcp", "127.0.0.1:8080", 3000)
    if err != nil {
        panic(err)
    }
    defer conn.Close()

    // Set a 2-second read/write timeout on the established connection.
    _ = conn.SetTimeout(2000)

    // Send a payload (Write accepts []byte; WriteString accepts string).
    sent, werr := conn.Write([]byte("ping\\n"))
    if werr != nil {
        panic(werr)
    }

    var buf [1024]byte
    n, rerr := conn.Read(buf)
    if rerr != nil {
        panic(rerr)
    }
    fmt.Println("Sent:", sent, "Received:", string(buf[:n]))
}''',
        "tcp client dial connect timeout send receive socket net",
    ),
    (
        "poller",
        "Bare-Metal Event-Loop TCP Server (100k+ Connections)",
        "For extreme low-memory servers (100,000+ connections in under 1 MB of RAM), combine net.ListenReusePort with net.NewPoller directly on a single OS thread.",
        '''import (
    "net"
)

func main() {
    // SO_REUSEPORT + non-blocking listener for bare-metal event loops.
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

    // Register the listening socket fd with the O(1) epoll instance.
    srv := ln.Socket()
    _ = poller.Add(srv, NET_READ, u64(srv))

    var evs [512]NetPollEvent
    var buf [4096]byte
    for {
        // Block until one or more sockets are ready.
        n, werr := poller.Wait(evs, -1)
        if werr != nil {
            break
        }
        for i := 0; i < n; i++ {
            fd := int(evs[i].tag)
            if fd == srv {
                // Drain all pending incoming connections without heap allocations.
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
        "UDP Server and Client (Datagrams)",
        "Bind a UDP socket with net.ListenPacket to receive and reply to datagrams, or send packets directly with net.Dial(\"udp\", ...).",
        '''import (
    "fmt"
    "net"
)

func main() {
    // Bind a UDP socket and increase the kernel receive buffer to 4 MiB.
    pc, err := net.ListenPacket("udp4", "127.0.0.1:9000")
    if err != nil {
        panic(err)
    }
    defer pc.Close()
    _ = pc.SetReadBuffer(4194304)

    var buf [1500]byte
    var peer NetAddress
    // Read one datagram and record the sender's IP:port in peer.
    n, rerr := pc.ReadFrom(buf, &peer)
    if rerr == nil && n > 0 {
        fmt.Println("Received UDP bytes:", n)
        // Reply back to the exact sender with the exact slice received.
        _, _ = pc.WriteTo(buf[:n], &peer)
    }
}''',
        "udp datagram packet sendmmsg recvmmsg listenpacket net",
    ),
]
