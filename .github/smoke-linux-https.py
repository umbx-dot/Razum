import http.server
from pathlib import Path
import ssl
import subprocess
import sys
import threading


Path("client.rz").write_text(
    """import (
    "fmt"
    "http.client"
    "os"
    "text"
)

func main() int {
    var response HttpClientResponse
    result := http_https_get_ca(&response, os.Args[1], 3000, 4096, os.Args[2])
    ok := result == 0 && response.status == 200 &&
        equals(string(response.body), "Hello over TLS")
    if !ok {
        fmt.Println(f"HTTPS error {result}, status {response.status}")
    }
    http_client_free(&response)
    if ok {
        return 0
    }
    return 1
}
""",
    encoding="utf-8",
)
Path("index.html").write_bytes(b"Hello over TLS")
subprocess.run([sys.argv[1], "client.rz", "-o", "client"], check=True, timeout=30)
subprocess.run(
    ["openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "1",
     "-subj", "/CN=localhost", "-addext", "subjectAltName=IP:127.0.0.1",
     "-keyout", "key.pem", "-out", "cert.pem"],
    check=True, timeout=15, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
)

with http.server.ThreadingHTTPServer(("127.0.0.1", 0), http.server.SimpleHTTPRequestHandler) as server:
    tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    tls.load_cert_chain("cert.pem", "key.pem")
    server.socket = tls.wrap_socket(server.socket, server_side=True)
    thread = threading.Thread(target=server.serve_forever)
    thread.start()
    try:
        url = f"https://127.0.0.1:{server.server_port}/"
        subprocess.run(["./client", url, "cert.pem"], check=True, timeout=10)
    finally:
        server.shutdown()
        thread.join()
