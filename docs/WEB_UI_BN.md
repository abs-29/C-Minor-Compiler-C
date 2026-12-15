# C Minor Studio — Web User Interface (Bangla Guide)

This is a **real working user interface** for the existing C Minor compiler, not a mockup. The compiler is written in **ISO C11** (`src/lexer.c`, `src/parser.c`, `src/semantics.c`, `src/ir.c`, `src/llvm.c`). The local web server is **also written in C11** (`src/webui.c`). HTML/CSS/JavaScript are only used to display the interface in a browser.

## 1. Mac এ Run করার সহজ পদ্ধতি

1. GitHub repository ZIP extract করে VS Code-এ `C-Minor-Compiler-C` folder খুলবে।
2. VS Code-এর Terminal > New Terminal খুলবে। Terminal-এ Makefile দেখতে `ls` লিখে চেক করবে।
3. নিচের command দেবে:

```bash
make ui CC=clang
./webui
```

4. Terminal-এ দেখানো address browser-এ খুলবে:

**http://127.0.0.1:8787**

5. প্রথমে `Loops & scopes` example loaded থাকবে। বাম দিক থেকে **Validate code** select করে **Run validation** চাপবে। Output window-তে **Source checks passed** দেখাবে।
6. এরপর Lexical analysis, Syntax analysis, Semantic analysis, Student IR ও LLVM IR select করে একই Run button চাপবে।
7. Server বন্ধ করতে terminal-এ **Ctrl+C** চাপবে।

Note: Mac-এর Terminal-এ compiler installed থাকলে `xcode-select --install` আবার করার প্রয়োজন নেই। `make ui CC=clang` executable দুটো বানাবে: `cminorcc` (compiler) এবং `webui` (local server)। `web/index.html` directly double-click করবে না—এটি `./webui` দিয়ে serve করতে হবে।

## 2. Linux / WSL Ubuntu-তে Run

```bash
sudo apt update
sudo apt install -y build-essential make curl llvm
make ui
./webui
```

Browser-এ `http://127.0.0.1:8787` খুলবে। Linux/WSL-এ `llc` পাওয়া গেলে **Assembly** stage-ও কাজ করবে। Apple Mac-এর native environment-এ Linux x86-64 assembly executable সরাসরি চালানো যায় না। শিক্ষকের SRS অনুযায়ী `.s`, `.o`, native ELF executable সম্পূর্ণ test করতে Linux x86-64 / Docker / WSL ব্যবহার করবে।

## 3. UI এর কী কী Feature আছে?

- C Minor code লিখতে পারবে। Syntax highlighting, line numbers, Tab indent, cursor position আছে।
- চারটি project example switch করতে পারবে।
- Lexer, AST, Symbol table, Student IR, LLVM IR এবং Assembly inspect করতে পারবে।
- Source file `main.cm` হিসেবে download করতে পারবে।
- Output copy ও export করতে পারবে।
- **Mac: Cmd+Enter** / **Windows/Linux: Ctrl+Enter** দিয়ে compile করতে পারবে।
- Syntax বা semantic error হলে compiler-এর বাস্তব diagnostic output দেখাবে।
- Server শুধুমাত্র `127.0.0.1`-এ accessible। Code বা output cloud server-এ upload হয় না।

## 4. Website কীভাবে Compiler-এর সঙ্গে কাজ করে?

```text
Browser UI (web/index.html, styles.css, app.js)
             |
             | POST /api/compile?stage=ir
             v
Local HTTP server (src/webui.c, written in C)
             |
             | fork / exec (no shell)
             v
Actual compiler (./cminorcc, written in C)
             |
             v
Tokens / AST / Symbols / Student IR / LLVM IR / assembly
             |
             v
Browser output panel
```

Each request uses a temporary `.cm` source file. The server captures the compiler's stdout/stderr, normalizes temporary source paths to `main.cm`, removes temporary files and displays the result. The compiler has an 8-second subprocess timeout. Requests are limited to 128 KiB. There is no login, database, public hosting or multi-user isolation; this is a **local coursework UI**, so do not expose the HTTP server to the public internet.

## 5. UI Test

```bash
make web-check
```

This automatically checks UI static content, example loading, all six local compiler stages, invalid-source handling, cross-origin protection, and (when llc is installed) LLVM assembly output.

## 6. Troubleshooting

| Problem | Solution |
|---|---|
| `make: command not found` | Install Xcode Command Line Tools / GCC & Make. |
| Browser says `site can't be reached` | Run `./webui` in the project folder and leave Terminal open. |
| `bind: Address already in use` | Stop the previous `./webui`, or run `./webui --port 8788` then use `http://127.0.0.1:8788`. |
| `Compiler not built` | Run `make ui CC=clang` (Mac) or `make ui` (Linux). |
| Assembly shows BACKEND_ERROR | Install LLVM `llc` in Linux environment; other six stages can run without it. |
| Invalid source shows error | Fix code in the editor; the compiler validates the real source. |

## 7. Academic note

This UI is an optional supplementary demonstration frontend. It does **not replace** the teacher's SRS-required terminal driver, compiler implementation or backend acceptance tests. Follow the course's academic-integrity and AI-use disclosure requirements before submission.
