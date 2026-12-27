CONCURRENCY_RECIPES = [
    (
        "coroutines",
        "Lightweight Coroutines (go) vs OS Threads (go thread)",
        "Use go for lightweight M:N coroutines scheduled across all CPU cores (ideal for thousands of concurrent tasks or connections). Use go thread when you explicitly want a dedicated 1:1 OS thread.",
        '''import (
    "fmt"
    "threads"
)

func main() {
    // WaitGroup tracks how many concurrent tasks are still running (zero-initialized).
    var wg WaitGroup
    ch := threads.NewChannel(64)
    defer ch.Free()

    // Launch 10 lightweight M:N coroutines on the work-stealing scheduler.
    for i := 0; i < 10; i++ {
        wait_group_add(wg, 1)
        go func(id int) {
            ch.Send(id * id)
            wait_group_done(wg)
        }(i)
    }

    // Launch a dedicated 1:1 OS thread (e.g. for blocking C FFI or CPU pinning).
    wait_group_add(wg, 1)
    go thread func() {
        ch.Send(1000)
        wait_group_done(wg)
    }()

    // Wait for every coroutine and thread to finish, then sum all 11 values.
    wait_group_wait(wg)
    total := 0
    for i := 0; i < 11; i++ {
        v, _ := ch.Receive()
        total += v
    }
    fmt.Println("Total:", total)
}''',
        "coroutine goroutine go thread waitgroup concurrent parallel scheduler",
    ),
    (
        "channels",
        "Passing Strings and Integers Over Channels",
        "Pass strings safely between coroutines or OS threads with threads.NewStringChannel (copies payloads cleanly with automatic cleanup) or ints with threads.NewChannel.",
        '''import (
    "fmt"
    "text"
    "threads"
)

func worker(in_ch *StringChannel, out_ch *StringChannel) {
    // Loop until the input channel is closed (ok becomes false).
    for {
        msg, ok := in_ch.Receive()
        if !ok {
            break
        }
        out_ch.Send(text.Reverse(msg))
    }
}

func main() {
    in_ch := threads.NewStringChannel(4)
    out_ch := threads.NewStringChannel(4)
    defer in_ch.Free()
    defer out_ch.Free()

    // Start the worker coroutine in the background.
    go worker(in_ch, out_ch)

    // Send two messages, then close in_ch so the worker exits cleanly.
    in_ch.Send("Hello Razum")
    in_ch.Send("Coroutines")
    in_ch.Close()

    first, _ := out_ch.Receive()
    second, _ := out_ch.Receive()
    fmt.Println("1:", first, "| 2:", second)
}''',
        "threads channel goroutine go send receive string concurrent pipeline",
    ),
    (
        "select",
        "Multiplexing Channels with threads.Select2 and Worker Pools",
        "Fan work out across a pool of coroutines and collect results from whichever channel finishes first using threads.Select2 (or threads.Select3).",
        '''import (
    "fmt"
    "threads"
    "time"
)

func main() {
    fast := threads.NewChannel(4)
    slow := threads.NewChannel(4)
    defer fast.Free()
    defer slow.Free()

    // Fast coroutine finishes in 5 ms; slow coroutine finishes in 25 ms.
    go func() {
        time.Sleep(5)
        fast.Send(100)
    }()
    go func() {
        time.Sleep(25)
        slow.Send(200)
    }()

    // Select2 returns (channel_index, value, ok) for whichever is ready first.
    for i := 0; i < 2; i++ {
        idx, val, ok := threads.Select2(fast, slow)
        if ok {
            fmt.Println("Received from channel", idx, "value:", val)
        }
    }
}''',
        "select select2 select3 multiplex channels worker pool concurrent",
    ),
    (
        "sleep_yield",
        "Concurrent Timers (time.Sleep) and Cooperative Yielding",
        "Inside a coroutine, time.Sleep parks on the scheduler's O(log N) timer heap without blocking an OS thread, and threads.Yield hands the core to another ready coroutine.",
        '''import (
    "fmt"
    "threads"
    "time"
)

func main() {
    var wg WaitGroup
    t0 := time.NowMonotonicNs()

    // All 500 coroutines sleep 20 ms concurrently (~20 ms total, not 10 seconds!).
    for i := 0; i < 500; i++ {
        wait_group_add(wg, 1)
        go func() {
            threads.Yield()
            time.Sleep(20)
            wait_group_done(wg)
        }()
    }

    wait_group_wait(wg)
    ms := (time.NowMonotonicNs() - t0) / 1000000
    fmt.Println("500 sleepers finished in", ms, "ms")
}''',
        "time sleep timer yield coroutine concurrent waitgroup",
    ),
    (
        "go_scope",
        "Structured Concurrency & Zero-Copy Borrowing (go scope)",
        "Wrap concurrent work in go scope { ... } to automatically join every spawned coroutine on normal exit or early return, safely borrow outer locals and owned strings with zero copies, and catch data races at compile time without lifetime annotations.",
        '''import (
    "fmt"
    "text"
)

func double_into(src *int, dst *int) {
    // Safe: src is only read while dst is disjointly mutated.
    *dst = *src * 2
}

func main() {
    base := 21
    left := 0
    right := 0
    banner := text.ToUpper("structured concurrency")

    // go scope creates a hidden WaitGroup and guarantees every task finishes
    // before the block exits (even on early return, break, or continue).
    go scope {
        // Shared immutable reads (&base, banner) and disjoint writes (&left, &right)
        // are statically proven race-free with zero heap copies.
        go double_into(&base, &left)
        go double_into(&base, &right)
        go func() {
            fmt.Println("Banner:", banner)
        }()
    }

    // All three coroutines have already joined here.
    fmt.Println("Results:", left, "+", right, "=", left + right)
}''',
        "go scope structured concurrency data race borrow safety waitgroup zero copy",
    ),
]
