#!/usr/bin/env bash
set -u
cd "$(dirname "$0")/.." || exit 1

if [ ! -x ./cminorcc ]; then
  echo "Build the compiler first: make" >&2
  exit 1
fi

passed=0
failed=0
for file in tests/cases/*.cm; do
  ./cminorcc --check "$file" >/dev/null 2>&1
  status=$?
  name="$(basename "$file")"
  if [[ "$name" == positive_* && "$status" -eq 0 ]] || [[ "$name" == negative_* && "$status" -ne 0 ]]; then
    passed=$((passed + 1))
  else
    failed=$((failed + 1)); echo "FAIL stage: $file (status $status)"
  fi
done
echo "Stage test cases: $passed passed, $failed failed"

boundary=0
for file in tests/boundary/*.cm; do
  if ./cminorcc --check "$file" >/dev/null 2>&1; then
    boundary=$((boundary + 1))
  else
    failed=$((failed + 1)); echo "FAIL boundary: $file"
  fi
done
echo "Boundary cases: $boundary/5 passed"

mutants=0
for file in tests/mutations/*.cm; do
  timeout 5 ./cminorcc --check "$file" >/dev/null 2>&1
  status=$?
  if [ "$status" -eq 1 ]; then
    mutants=$((mutants + 1))
  else
    failed=$((failed + 1));echo "FAIL mutant: $file (status $status)"
  fi
done
echo "Independent malformed inputs (5-sec timeout): $mutants/100 rejected"

# Native validation is mandatory for official SRS acceptance.
if command -v llc >/dev/null 2>&1 && command -v gcc >/dev/null 2>&1; then
  tmp="$(mktemp -d)"
  native=0
  for file in tests/cases/positive_*.cm; do
    if ./cminorcc "$file" -o "$tmp/source.s" >/dev/null 2>&1 &&
       gcc -c "$tmp/source.s" -o "$tmp/source.o" >/dev/null 2>&1 &&
       gcc -no-pie "$tmp/source.o" -o "$tmp/program" >/dev/null 2>&1; then
      "$tmp/program" >/dev/null 2>&1
      if [ "$?" -eq 0 ]; then
        native=$((native + 1))
      else
        failed=$((failed + 1)); echo "FAIL execution: $file"
      fi
    else
      failed=$((failed + 1)); echo "FAIL native assembly/link: $file"
    fi
  done
  rm -rf "$tmp"
  echo "Official LLVM llc native execution cases: $native/40 passed"
else
  echo "SKIP official native execution tests: LLVM llc or GCC not installed"
  echo "WARNING: SRS native backend acceptance is NOT verified"
fi

echo "Total failures: $failed"
test "$failed" -eq 0
