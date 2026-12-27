HTTP_RECIPES = [
    (
        "http_server",
        "HTTP Web Server with Routes and JSON",
        "Register handlers with http.Handle and start serving with http.ListenAndServe. Response helpers like Status, Header, Text, and Json are chainable.",
        '''import (
    "fmt"
    "http"
)

func handle_home(req *HttpRequest, res *HttpResponse) {
    // Inspect the request method and optional query parameter (?name=...).
    name := req.Query("name")
    if len(name) == 0 {
        res.Header("X-Powered-By", "Razum").Text(f"Hello, Razum! ({req.Method()})")
        return
    }
    res.Header("X-Powered-By", "Razum").Text(f"Hello, {name}! ({req.Method()})")
}

func handle_status(req *HttpRequest, res *HttpResponse) {
    _ = req
    // Return a 200 OK JSON payload with Content-Type: application/json.
    res.Status(200).Json("{\\"ok\\":true,\\"runtime\\":\\"razum\\"}")
}

func main() {
    http.Handle("/", handle_home)
    http.Handle("/api/status", handle_status)

    fmt.Println("HTTP server running on http://127.0.0.1:8080")
    if err := http.ListenAndServe("127.0.0.1:8080", nil); err != nil {
        panic(err)
    }
}''',
        "http server web route handler api json listenandserve",
    ),
    (
        "http_client",
        "HTTP / HTTPS Client (GET and POST)",
        "Fetch web pages or call REST APIs over HTTP or HTTPS with http.Get and http.Post.",
        '''import (
    "fmt"
    "http"
)

func main() {
    // Perform an HTTPS GET request (always defer resp.Close()).
    resp, err := http.Get("https://example.com")
    if err != nil {
        panic(err)
    }
    defer resp.Close()
    fmt.Println("GET status:", resp.status, "bytes:", len(resp.text()))

    // Send a JSON POST request with explicit Content-Type.
    post, perr := http.Post("https://httpbin.org/post", "application/json", "{\\"hello\\":\\"razum\\"}")
    if perr == nil {
        defer post.Close()
        fmt.Println("POST status:", post.status)
    }
}''',
        "http https get post request client rest api",
    ),
]
