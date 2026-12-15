# C Minor Studio
### A C11 compiler for the C Minor teaching language

[![C11](https://img.shields.io/badge/Compiler-C11-2f7d32?style=flat-square)](src/)
[![LLVM IR](https://img.shields.io/badge/Backend-LLVM%20IR-4d6ca3?style=flat-square)](src/llvm.c)
[![Platform](https://img.shields.io/badge/Native%20target-Linux%20x86--64-555?style=flat-square)](#native-executable-linux)
[![Project](https://img.shields.io/badge/Project-Compiler%20Construction-303030?style=flat-square)](docs/Developer_Report.md)

**C Minor Studio** is an educational compiler and interactive code playground built for a Compiler Construction project. The compiler is implemented in **ISO C11**. It accepts a restricted subset of C, checks source code, produces an abstract syntax tree (AST) and a separate student-designed intermediate representation (IR), and lowers that IR to textual LLVM IR. With the LLVM `llc` backend on Linux x86-64, the project can produce assembly for an executable.

[**Try the Web Playground**](https://c-minor-compiler-c.vercel.app/) · [**Source Code**](src/) · [**Course SRS v1.0**](https://github.com/imusshas/compiler-construction/blob/main/project/C_Minor_Compiler_SRS_v1_0.pdf) · [**Bangla Run Guide**](HOW_TO_RUN_BN.md)

> **Important:** C Minor is **not full C**. The browser-based demo supports compiler inspection stages, but hosted Vercel execution does **not** produce native assembly. The C compiler core remains in C; JavaScript is used only for the website and hosted API adapter.

## Table of contents

- [What it does](#what-it-does)
- [Quick start](#quick-start)
- [Try a sample program](#try-a-sample-program)
- [Native executable (Linux)](#native-executable-linux)
- [Web deployment](#web-deployment)
- [Project structure](#project-structure)
- [Tests and limitations](#tests-and-limitations)
- [Contributors and academic notes](#contributors-and-academic-notes)

## What it does

| Compiler stage | Implementation | Result |
| --- | --- | --- |
| **Lexical analysis** | `src/lexer.c` | Tokens and source locations |
| **Syntax analysis** | `src/parser.c` | Recursive-descent parsing and AST |
| **Semantic analysis** | `src/semantics.c` | Scope, symbol, type and function checks |
| **Student IR** | `src/ir.c` | Three-address-style instructions and control flow |
| **LLVM lowering** | `src/llvm.c` | Textual LLVM IR (`.ll`) |
| **Native backend** | LLVM `llc` + GCC | Linux x86-64 assembly, object and executable |

```mermaid
flowchart TD
    A["C Minor source (.cm / .c)"] --> B["Lexer → Tokens"]
    B --> C["Parser → AST"]
    C --> D["Semantic checks → Symbols"]
    D --> E["Student IR"]
    E --> F["LLVM IR (.ll)"]
    F --> G["LLVM llc → Assembly (.s)"]
    G --> H["Assembler + Linker → Executable"]
```

**Supported:** signed 32-bit `int`, `void` functions, prototypes and recursion (up to six parameters), nested local scopes, `if/else`, `while`, `for`, `break`, `continue`, `return`, arithmetic, comparisons, assignments, and short-circuit `&&` / `||`.

**Not supported:** preprocessing (`#include` / `#define`), global variables, arrays, pointers, strings, floats, `printf`, `++` and other full-C features. The compulsory observable program result is the process **exit status**, not printed output. See the [language guide](docs/Language_Guide.md).

## Quick start

### Option A — Online playground

Open **[C Minor Studio on Vercel](https://c-minor-compiler-c.vercel.app/)**. Paste a C Minor program into the editor, choose a stage, and run it.

| Available online | Requires Linux + LLVM |
| --- | --- |
| Validation, Tokens, AST, Symbols, Student IR, LLVM IR | Assembly (`.s`) and native executable |

Hosted source is sent to a temporary serverless compiler process. **Do not submit passwords, proprietary code or secrets.**

### Option B — Run locally on macOS

In VS Code Terminal (Xcode Command Line Tools / Clang and Make required):

```bash
git clone https://github.com/abs-29/C-Minor-Compiler-C.git
cd C-Minor-Compiler-C
make ui CC=clang
./webui
```

Open **http://127.0.0.1:8787**. Leave the Terminal open while using the UI; press **Ctrl+C** to stop the server.

### Option C — Run locally on Ubuntu / WSL2 Linux

```bash
sudo apt update
sudo apt install -y build-essential make llvm
git clone https://github.com/abs-29/C-Minor-Compiler-C.git
cd C-Minor-Compiler-C
make ui
./webui
```

Open **http://127.0.0.1:8787**. For the command-line compiler, run `make` (or `make CC=clang` on macOS) and use `./cminorcc`.

The local UI server, `src/webui.c`, is also written in C11. The website frontend uses plain HTML, CSS and JavaScript. [Local UI instructions →](docs/WEB_UI_BN.md)

## Try a sample program

Paste this into the editor or save it as a `.cm` file:

```c
int add(int a, int b) {
    return a + b;
}

int main(void) {
    int total = add(10, 20);
    if (total == 30) {
        return 0;
    }
    return 1;
}
```

Then check it from your project directory:

```bash
./cminorcc --check examples/B1_precedence.cm
./cminorcc --dump-tokens examples/B3_loops.cm
./cminorcc --dump-ast examples/B3_loops.cm
./cminorcc --dump-symbols examples/B3_loops.cm
./cminorcc --dump-ir examples/B3_loops.cm
./cminorcc --emit-backend-ir examples/B3_loops.cm -o demo.ll
```

Valid source returns **`Source checks passed`** when using `--check`. A syntax or semantic error instead produces diagnostic output. A successful native execution of the sample above exits with code `0`; the language does not provide `printf`.

## Native executable (Linux)

On a Linux x86-64 machine with LLVM `llc` and GCC installed:

```bash
llc --version
./cminorcc examples/B3_loops.cm -o demo.s
gcc -c demo.s -o demo.o
gcc -no-pie demo.o -o demo
./demo
echo $?
```

The included `B3_loops.cm` acceptance example is expected to exit with `0`. The compiler uses `llc` to generate `.s`; GCC only assembles and links that output. The original C Minor file is **never** passed to GCC/Clang as a C source file.

**macOS note:** Mac can run the compiler validation and inspection stages, but the SRS's native target is **Linux x86-64 ELF**. Use a Linux VM, Docker Linux/amd64, or WSL2 for native acceptance.

## Web deployment

Vercel hosts the static interface and provides serverless handlers for compilation requests. Its build script compiles the original C11 compiler into a native binary. The **Node.js adapter does not replace the lexer, parser, semantic analyzer or IR generator.**

| Configuration | Value |
| --- | --- |
| Root Directory | Repository root (`./`) |
| Framework | Other / no preset |
| Build command | `npm run build` |
| Output directory | `public` |
| Production branch | `main` |

Deployment source: `vercel.json`, `package.json`, `scripts/vercel-build.mjs` and `api/`. See [Vercel deployment and 404 troubleshooting](docs/VERCEL_DEPLOY_BN.md). LLVM `llc` is not included in the hosted serverless runtime, so it only supports inspection stages.

## Project structure

```text
src/           C11 compiler stages and local C web server
web/           Browser editor (HTML / CSS / JavaScript)
api/           Vercel serverless adapter for the actual C binary
scripts/       Vercel build script
examples/      Four course-SRS acceptance programs
tests/         Positive, negative, boundary, mutation, UI and API tests
docs/          Architecture, SRS traceability, run guides and viva notes
evidence/      Selected historical local test evidence
Makefile       Compiler and local UI build/test commands
vercel.json    Hosted application configuration
```

## Tests and limitations

```bash
make check           # Linux with GNU 'timeout'; includes native tests if llc exists
make web-check       # Local web UI smoke tests
npm run build        # Hosted build, including the C compiler
npm run test:vercel  # Serverless adapter tests
```

The [test record](docs/Test_Status.md) documents **previous local** results: **40/40 positive source tests**, **49/49 negative source tests**, **5/5 boundary cases**, **100/100 malformed-input runs**, and **40/40 development-only LLVM IR executions using Clang**. These are **historical results**, not fresh tests of the latest commit.

**Pending verification:** The full SRS-required `llc → .s → .o → native Linux executable` path and final instructor acceptance have **not** been independently confirmed in the authoring environment that lacked `llc`. Running tests on the final toolchain is still necessary.

## Contributors and academic notes

- [Abu Bokor Siddiq](https://github.com/abs-29) — repository owner and compiler project work.
- [Shraboni Majumder Borsha](https://github.com/Shraboni2002-mjr) — [README contribution](https://github.com/abs-29/C-Minor-Compiler-C/commit/955020cb9a2441712ed5407a80ec60524a4b0a88).
- **Tusar Ray** — project contributor (acknowledged by the repository owner).
- **Chaity Koiry** — project contributor (acknowledged by the repository owner).

> This is a manually maintained acknowledgement list. GitHub's automatic **Contributors** graph is calculated from attributed commits and is not controlled by README entries.

The project follows the instructor's [C Minor Compiler SRS v1.0](https://github.com/imusshas/compiler-construction/blob/main/project/C_Minor_Compiler_SRS_v1_0.pdf). Development involved **AI assistance**; acknowledge assistance according to course rules. Read [Academic Integrity](docs/Academic_Integrity.md) before academic submission.
