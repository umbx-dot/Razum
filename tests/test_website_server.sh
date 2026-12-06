#!/usr/bin/env bash
set -u

source "$(dirname "$0")/environment.sh"
failures=0
port=$((20000 + $$ % 20000))
server="$work/razum-learn$exe"

check() {
    local name="$1" expected="$2" actual="$3"
    if [ "$expected" == "$actual" ]; then
        echo "ok   website $name"
    else
        echo "FAIL website $name: expected '$expected', got '$actual'"
        failures=$((failures + 1))
    fi
}

if ! "$rzc" "$root/website/learn.rz" -o "$server" 2> "$work/razum-learn.log"; then
    echo "FAIL website: rzc failed: $(cat "$work/razum-learn.log")"
    exit 1
fi

cd "$root"
"$server" --port "$port" --rzc "$rzc" > "$work/razum-learn.out" 2>&1 &
pid=$!
ready=0
for attempt in $(seq 100); do
    if curl -s --max-time 1 "http://127.0.0.1:$port/api/health" > /dev/null 2>&1; then
        ready=1
        break
    fi
    sleep 0.1
done
if [ "$ready" != 1 ]; then
    echo "FAIL website: the server did not start: $(cat "$work/razum-learn.out")"
    kill "$pid" 2> /dev/null
    wait "$pid" 2> /dev/null
    exit 1
fi

origin="http://127.0.0.1:$port"
check "health" "1" "$(curl -s --max-time 5 "http://127.0.0.1:$port/api/health" | grep -c '"ok": true')"
check "index" "200" "$(curl -s --max-time 5 -o /dev/null -w '%{http_code}' "http://127.0.0.1:$port/")"
check "docs" "200" "$(curl -s --max-time 5 -o /dev/null -w '%{http_code}' "http://127.0.0.1:$port/docs/language.md")"
benchmarks=$(curl -s --max-time 5 "$origin/api/benchmarks")
check "library benchmarks" "1" "$(printf '%s' "$benchmarks" | grep -c '^## Library performance$')"
check "Arch benchmarks" "1" "$(printf '%s' "$benchmarks" | grep -c '^## Arch Linux compiler benchmarks$')"
check "compiler frontend benchmarks" "1" "$(printf '%s' "$benchmarks" | grep -c '^## Compiler frontend performance$')"
check "compiler parser benchmarks" "1" "$(printf '%s' "$benchmarks" | grep -c '^## Compiler parser performance$')"
check "project benchmarks" "1" "$(printf '%s' "$benchmarks" | grep -c '^## Project build performance$')"
check "TOML reader benchmarks" "1" "$(printf '%s' "$benchmarks" | grep -c '^## TOML reader performance$')"
check "Razum project driver benchmarks" "1" "$(printf '%s' "$benchmarks" | grep -c '^## Razum project driver performance$')"
sample='{"code":"import stdio\nlocal main() {\n    local score = 42\n    print(f\"Score: {score}\")\n}"}'
check "check with optional semicolons" "1" "$(curl -s --max-time 30 "$origin/api/check" -H "Origin: $origin" -H 'Content-Type: application/json' -d "$sample" | grep -c '"check".*"exit_code": 0')"
check "run with optional semicolons" "1" "$(curl -s --max-time 30 "$origin/api/run" -H "Origin: $origin" -H 'Content-Type: application/json' -d "$sample" | grep -c '"run".*"output": "Score: 42')"
run_request() {
    curl -s --max-time 30 "$origin/api/run" -H "Origin: $origin" -H 'Content-Type: application/json' -d "$1"
}

code='import filesystem; import stdio; long sample(long n) { long sum = 0; for (long i = 0; i < n; i++) { sum += i; } return sum; } int main() { print(sample(5)); print(file_size("main.exe")); return 0; }'
for target in default portable znver3; do
    flags=()
    case "$target" in
        portable) flags=(-O) ;;
        znver3) flags=(-march=znver3) ;;
    esac
    if ! "$rzc" "$work/main.rz" --stdin "${flags[@]}" -o "$work/target-reference$exe" <<< "$code"; then
        echo "FAIL website $target reference build"
        failures=$((failures + 1))
        continue
    fi
    size=$(wc -c < "$work/target-reference$exe" | tr -d '[:space:]')
    body=$(printf '%s' "$code" | sed 's/"/\\"/g')
    result=$(run_request "{\"target\":\"$target\",\"code\":\"$body\"}")
    check "$target executable" "1" "$(printf '%s' "$result" | grep -Ec "\"run\".*\"output\": \"10(\\\\r)?\\\\n$size(\\\\r)?\\\\n\".*\"exit_code\": 0")"
done
for invalid in '"-O --run"' 'true' '"default\u0000x"'; do
    check "invalid target $invalid" "400" "$(curl -s --max-time 5 -o /dev/null -w '%{http_code}' "$origin/api/run" -H "Origin: $origin" -H 'Content-Type: application/json' -d "{\"code\":\"\",\"target\":$invalid}")"
done
check "foreign origin" "403" "$(curl -s --max-time 5 -o /dev/null -w '%{http_code}' -X POST "http://127.0.0.1:$port/api/check" -H 'Origin: http://example.com' -H 'Content-Type: application/json' -d '{"code":""}')"

lesson_python=python3
if [ "$host" == windows ]; then
    lesson_python=python
fi
if ! "$lesson_python" "$root/website/check_lessons.py" "$port"; then
    failures=$((failures + 1))
fi

kill "$pid" 2> /dev/null
wait "$pid" 2> /dev/null
exit $failures
