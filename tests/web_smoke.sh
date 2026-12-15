#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
PORT="${WEBUI_TEST_PORT:-18787}"
BASE="http://127.0.0.1:${PORT}"
command -v curl >/dev/null || { echo 'curl is required'; exit 1; }
make ui >/dev/null
./webui --port "$PORT" >/tmp/cminor_web_smoke.log 2>&1 &
SERVER_PID=$!
trap 'kill "$SERVER_PID" 2>/dev/null || true; wait "$SERVER_PID" 2>/dev/null || true' EXIT
sleep .3
kill -0 "$SERVER_PID" 2>/dev/null || { cat /tmp/cminor_web_smoke.log; exit 1; }
passes=0
check() {
  local name="$1" data="$2" expectation="$3"
  if printf '%s' "$data" | grep -Fq "$expectation"; then
    echo "PASS  $name"
    passes=$((passes+1))
  else
    echo "FAIL  $name"
    printf '%s\n' "$data" | head -c 400
    echo
    exit 1
  fi
}
check 'server health' "$(curl -fsS "$BASE/api/health")" '"ok":true'
check 'HTML page' "$(curl -fsS "$BASE/")" 'C Minor Studio'
check 'sample program' "$(curl -fsS "$BASE/api/example?name=B3_loops.cm")" 'int main(void)'
for stage in check tokens ast symbols ir llvm; do
  result="$(curl -fsS -X POST "$BASE/api/compile?stage=$stage" -H 'Content-Type: text/plain' --data-binary @examples/B3_loops.cm)"
  check "compiler stage: $stage" "$result" '"ok":true'
done
bad='int main(void) { int broken = ; return 0; }'
check 'syntax errors rejected' "$(curl -fsS -X POST "$BASE/api/compile?stage=check" --data-binary "$bad")" '"ok":false'
blocked_code="$(curl -s -o /dev/null -w '%{http_code}' -X POST "$BASE/api/compile?stage=check" -H 'Origin: https://evil.example' --data-binary 'int main(void) {return 0;}')"
check 'cross-site requests blocked' "$blocked_code" '403'
check 'file traversal blocked' "$(curl -s -o /dev/null -w '%{http_code}' "$BASE/api/example?name=../.gitignore")" '400'
if command -v llc >/dev/null 2>&1; then
  result="$(curl -fsS -X POST "$BASE/api/compile?stage=assembly" --data-binary @examples/B3_loops.cm)"
  check 'LLVM assembly stage' "$result" '"ok":true'
else
  echo 'SKIP  LLVM assembly (llc not installed)'
fi
echo "Web UI smoke checks passed: $passes"
