# C Minor Compiler — C programming language edition

**Implementation language: ISO C11.** All compiler stages in `src/` are written in C. This is not the earlier Python project. The project follows the instructor's **C Minor Compiler SRS v1.0 (9 October 2026)**, published at:

https://github.com/imusshas/compiler-construction/blob/main/project/C_Minor_Compiler_SRS_v1_0.pdf

The source language is **C Minor**, not all of modern C. The compiler reads one `.cm` or `.c` file, checks it, produces independent student IR, lowers that IR to LLVM text IR, and invokes the approved `llc` backend to produce x86-64 Linux assembly. GCC is only used to **build this compiler** or to assemble/link the generated assembly. **Original C Minor input is never passed to GCC/Clang as C source.**

## 1. Project files

| File | Purpose |
|---|---|
| `src/common.h` | Shared tokens, AST, symbols and IR types |
| `src/main.c` | Command-line driver, file I/O, LLVM tool launch |
| `src/lexer.c` | Handwritten tokenizer |
| `src/parser.c` | Recursive-descent parser and AST printing |
| `src/semantics.c` | Scopes, symbols, type and return checks |
| `src/ir.c` | Student-developed intermediate code |
| `src/llvm.c` | Converts *student IR*, not source, into LLVM IR |
| `Makefile` | Builds `cminorcc` using GCC |
| `examples/*.cm` | Instructor's four Appendix B examples |
| `tests/cases/*.cm` | 40 positive and 49 negative cases |
| `tests/mutations/*.cm` | 100 distinct malformed inputs |
| `tests/boundary/*.cm` | 5 resource-limit tests |
| `tests/run_tests.sh` | Reproducible test commands |
| `docs/` | Run guide, developer notes, test report, viva |
| `evidence/` | Local logs and intermediate outputs |

## 2. Build on Linux or WSL2 Ubuntu

```bash
sudo apt update
sudo apt install -y build-essential make clang llvm
make
./cminorcc --version
./cminorcc --capabilities
```

**Important:** Confirm `llc --version` works. The SRS references LLVM llc 23.1.3; other LLVM versions require documented compatibility testing. `llc` is not installed in the authoring environment used for the pre-delivery validation, so official native backend acceptance is pending.

## 3. Run checks

```bash
./cminorcc --check examples/B1_precedence.cm
./cminorcc --dump-tokens examples/B3_loops.cm
./cminorcc --dump-ast examples/B3_loops.cm
./cminorcc --dump-symbols examples/B3_loops.cm
./cminorcc --dump-ir examples/B3_loops.cm
./cminorcc --emit-backend-ir examples/B3_loops.cm -o demo.ll
```

## 4. Build an executable using the required backend

```bash
./cminorcc examples/B3_loops.cm -o demo.s
# The previous command itself uses LLVM llc to make demo.s

gcc -c demo.s -o demo.o
gcc -no-pie demo.o -o demo
./demo
echo $?
```

Expected exit status is `0`; C Minor programs do not use `printf`. Their process return status is the compulsory observable output.

## 5. Run tests

```bash
make check
```

The test script checks 89 stage cases, five boundary cases, and 100 independently executed malformed cases (`timeout 5`). If LLVM `llc` and GCC are found, it also compiles and executes all 40 positive cases through the official native path. If `llc` is unavailable, it **reports native validation as skipped**, not as passed.

## 6. Compiler flags

| Command | Result |
|---|---|
| `--check` | Lex, parse and run semantic validation only |
| `--dump-tokens` | Show tokens with source coordinates |
| `--dump-ast` | Show source syntax tree |
| `--dump-symbols` | Show declarations, scopes and recorded use positions |
| `--dump-ir` | Show independent three-address student IR |
| `--emit-backend-ir` | Emit textual `.ll`, to stdout or `-o` path |
| `--backend=llvm` | Select approved LLVM llc backend |
| `-o PATH` | Set assembly or LLVM IR output path |
| `--capabilities`, `--version`, `--help` | Information |

Exit codes: **0** success, **1** source/I/O/backend failure, **2** command misuse. Supported output from normal compilation is `.s`, not `.c`.

## 7. Language summary

- Only signed 32-bit `int` locals/parameters/expressions; `void` functions and `(void)` zero-parameter spelling.
- One `int main(void)` definition, compatible prototypes, 0–6 arguments, direct function calls, recursion.
- Local variable declarations, blocks, `if/else`, `while`, `for`, `break`, `continue`, `return`.
- Decimal integer literals 0..2147483647 and operators `+ - * / % < <= > >= == != ! && || =`.
- Short-circuit operators; evaluation order left-to-right; lexical scoping and shadowing.
- A top-level final `return expression;` statement is required in every int function.
- **Excluded:** preprocessing (`#include`, `#define`), globals, strings, floats, arrays, pointers, `++`, external library calls and `printf`.

See `docs/Language_Guide.md` for fuller restrictions and `docs/Test_Status.md` for acceptance limitations.

## 8. Academic integrity

This is a learning implementation developed with AI assistance. The SRS specifically requires disclosing AI help according to the course policy (EXT-009). **Review all logic yourself before submission; do not present untested requirements as satisfied.** See `docs/Academic_Integrity.md`.
