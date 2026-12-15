# C Minor Compiler — C11 Implementation

A small educational compiler for the **C Minor** language, implemented in **ISO C11** for a Compiler Construction course. It checks source code, builds an abstract syntax tree and a student-defined intermediate representation, then lowers that IR to LLVM IR. On a compatible Linux machine, LLVM `llc` can generate x86-64 assembly for linking into an executable.

**[Online compiler playground](https://c-minor-compiler-c.vercel.app/)** · **[Original course SRS (v1.0)](https://github.com/imusshas/compiler-construction/blob/main/project/C_Minor_Compiler_SRS_v1_0.pdf)** · **[Bangla UI guide](docs/WEB_UI_BN.md)**

> **Scope:** C Minor is a teaching-language subset, **not** the complete C programming language. The compiler core is written in C; the optional browser interface uses HTML/CSS/JavaScript and the Vercel hosting adapter uses Node.js.

## Features

- Handwritten lexer: tokens, comments, source locations and lexical errors.
- Recursive-descent parser that constructs an **AST**.
- Semantic checks for variables, nested scopes, function declarations/calls, return types and loop controls.
- Independent **student IR** with arithmetic, assignments, branches, labels, calls and returns.
- Student-written IR-to-LLVM IR translation, using signed 32-bit integers.
- LLVM `llc` assembly generation for **Linux x86-64**, followed by GCC assembly/linking.
- CLI diagnostics and inspection modes; browser editor with samples and compiler-stage output.

### Compilation pipeline

```text
C Minor source (.cm / .c)
    -> Lexer -> Tokens
    -> Parser -> AST
    -> Semantic analysis -> Symbol table
    -> Student three-address IR
    -> LLVM IR (.ll)
    -> LLVM llc -> x86-64 assembly (.s)
    -> GNU assembler + linker -> executable
```

The compiler never sends C Minor source to GCC/Clang as ordinary C. GCC builds **this compiler** and assembles/links its generated assembly; LLVM `llc` handles machine-code lowering.

## Run the browser interface locally

### macOS (VS Code Terminal)

You need Xcode Command Line Tools (Clang + Make).

```bash
git clone https://github.com/abs-29/C-Minor-Compiler-C.git
cd C-Minor-Compiler-C
make ui CC=clang
./webui
```

Open **http://127.0.0.1:8787**. Keep the Terminal running; stop it with **Ctrl+C**.

### Ubuntu / Linux / WSL2

```bash
sudo apt update
sudo apt install -y build-essential make llvm
git clone https://github.com/abs-29/C-Minor-Compiler-C.git
cd C-Minor-Compiler-C
make ui
./webui
```

The local C HTTP server (`src/webui.c`) invokes the real `cminorcc` binary. See [local UI details](docs/WEB_UI_BN.md) and the [Bangla terminal guide](HOW_TO_RUN_BN.md).

## Compile and inspect source from Terminal

Build the compiler (`make` on Linux; `make CC=clang` on Mac), then:

```bash
./cminorcc --check examples/B1_precedence.cm
./cminorcc --dump-tokens examples/B3_loops.cm
./cminorcc --dump-ast examples/B3_loops.cm
./cminorcc --dump-symbols examples/B3_loops.cm
./cminorcc --dump-ir examples/B3_loops.cm
./cminorcc --emit-backend-ir examples/B3_loops.cm -o demo.ll
```

Successful validation prints `Source checks passed`.

To generate **Linux x86-64 assembly and an executable**, run the following on Linux/WSL/Docker with `llc` and GCC available:

```bash
./cminorcc examples/B3_loops.cm -o demo.s
gcc -c demo.s -o demo.o
gcc -no-pie demo.o -o demo
./demo
echo $?
```

The sample is expected to exit with status `0`. Native Linux ELF executables cannot be run directly on macOS.

## Online demo / Vercel

The hosted UI serves `web/` as a static site and calls `api/*.js` serverless handlers. During deployment, `scripts/vercel-build.mjs` compiles the **original C11 compiler** to a binary. The Node.js handlers only adapt HTTP requests to that executable: they **do not implement compiler stages**.

- Hosted modes: **Validate, Tokens, AST, Symbols, Student IR, LLVM IR**.
- **Assembly is intentionally unavailable on Vercel** because `llc` is not bundled.
- The public demo sends submitted source to the server for temporary processing. **Do not paste secrets or private source code.**
- Vercel settings: project root `./`, build `npm run build`, output `public`, branch `main`.

For setup and 404 troubleshooting, see [Vercel deployment guide](docs/VERCEL_DEPLOY_BN.md).

## Supported C Minor subset

`int` expressions and variables; `void` functions; `int main(void)`; compatible prototypes; function calls and recursion (up to six parameters); nested scopes and shadowing; `if/else`, `while`, `for`, `break`, `continue`, `return`; arithmetic, comparisons, assignments and short-circuit `&&` / `||`.

**Not supported:** `#include`/`#define`, globals, `printf`, strings, arrays, pointers, floating-point values, `++`, or the full C standard. C Minor uses the `main` return value/exit status for observable results.

See [Language Guide](docs/Language_Guide.md) for details.

## Project structure

| Path | Purpose |
| --- | --- |
| `src/lexer.c`, `src/parser.c`, `src/semantics.c` | Compiler frontend |
| `src/ir.c`, `src/llvm.c` | Student IR and LLVM lowering |
| `src/main.c`, `src/common.h` | CLI, shared structures and diagnostics |
| `src/webui.c` | Optional C11 local HTTP server |
| `web/` | HTML, CSS and JavaScript editor |
| `api/`, `scripts/`, `vercel.json` | Hosted compiler adapter and deployment |
| `examples/` | Four SRS acceptance examples |
| `tests/` | Positive, negative, mutation, boundary, UI and API tests |
| `docs/` | SRS traceability, developer report, guides and viva |
| `evidence/` | Selected stage outputs and local validation evidence |

## Testing and verification

```bash
make check           # On Linux with GNU coreutils 'timeout'
make web-check       # Local web UI smoke tests
npm run build        # Build hosted UI + actual C compiler
npm run test:vercel  # Test the serverless API adapter
```

The [verification record](docs/Test_Status.md) reports previous local results: **40/40 positive** and **49/49 negative** source cases, **5/5 boundary** cases, and **100/100 separately executed invalid inputs**. Forty positive LLVM IR programs also passed **development-only** Clang-based execution. These are historical test records, **not a claim that this commit was freshly retested**.

**Important limitation:** The required LLVM `llc` → `.s` → `.o` → native Linux executable acceptance path was **not verified in that authoring environment** because `llc` was unavailable. Run it on your own Linux toolchain before claiming complete SRS acceptance.

## Contributors and acknowledgements

- [Abu Bokor Siddiq (abs-29)](https://github.com/abs-29) — repository and project work.
- [Shraboni Majumder Borsha (Shraboni2002-mjr)](https://github.com/Shraboni2002-mjr) — README contribution ([commit](https://github.com/abs-29/C-Minor-Compiler-C/commit/955020cb9a2441712ed5407a80ec60524a4b0a88)).

The project uses the instructor's C Minor SRS and its normative sample programs. Development involved AI assistance; follow the course disclosure policy and read [Academic Integrity](docs/Academic_Integrity.md) before submission.
