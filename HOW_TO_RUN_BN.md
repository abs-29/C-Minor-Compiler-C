# C Minor Compiler — বাংলায় চালানোর নিয়ম

## কোন file run করবে?

এটি **C programming language** দিয়ে লেখা। `src/main.c` হলো main C file, কিন্তু শুধু `main.c` আলাদা করে run করলে কাজ হবে না; এটি আরও পাঁচটি `.c` file ব্যবহার করে। পুরো project build করলে `cminorcc` নামের executable তৈরি হবে, সেটিই চালাবে।

## Windows-এ VS Code ব্যবহার করলে

1. ZIP extract করো। VS Code-এ পুরো `C_Minor_Compiler_C` folder open করো।
2. Linux x86-64 target-এর জন্য WSL2 + Ubuntu ব্যবহার করো। PowerShell terminal-এ `wsl` লিখে Ubuntu terminal-এ যাও। (WSL না থাকলে আগে Microsoft-এর অফিসিয়াল WSL installation guide অনুসরণ করো।)
3. Project folder-এ যাও: `cd /mnt/c/Users/<YourWindowsName>/Downloads/C_Minor_Compiler_C`। নিজের actual folder location অনুযায়ী path পরিবর্তন করবে।
4. Ubuntu terminal-এ dependencies install করো:

```bash
sudo apt update
sudo apt install -y build-essential make clang llvm
```

5. Build করো:

```bash
make
```

6. প্রথম sample check করো:

```bash
./cminorcc --check examples/B1_precedence.cm
```

Expected: `Source checks passed`।

7. Lexer / syntax tree / intermediate code দেখতে:

```bash
./cminorcc --dump-tokens examples/B3_loops.cm
./cminorcc --dump-ast examples/B3_loops.cm
./cminorcc --dump-symbols examples/B3_loops.cm
./cminorcc --dump-ir examples/B3_loops.cm
```

8. LLVM IR এবং assembly তৈরি করো:

```bash
./cminorcc --emit-backend-ir examples/B3_loops.cm -o demo.ll
llc --version
./cminorcc examples/B3_loops.cm -o demo.s
```

9. Object ও executable বানাও:

```bash
gcc -c demo.s -o demo.o
gcc -no-pie demo.o -o demo
./demo
echo $?
```

**Expected last output:** `0`। `llc: command not found` দেখালে `llvm` ইনস্টল ও PATH ঠিক করতে হবে। LLVM release ও actual behavior স্যারের SRS অনুযায়ী যাচাই করতে হবে।

## সব tests

```bash
make check
```

`llc` পাওয়া গেলে script native compilation-ও করবে। যদি পাওয়া না যায়, script স্পষ্টভাবে SKIP দেখাবে।

## গুরুত্বপূর্ণ পার্থক্য

- `src/main.c` = compiler-এর entry point, C code।
- `cminorcc` = GCC দিয়ে build করা Linux compiler executable।
- `examples/B3_loops.cm` = নিজের compiler-এর **input**, এটি full C language নয়।
- `demo.ll` = student IR থেকে বানানো LLVM IR।
- `demo.s` = LLVM `llc` বানানো assembly।
- `demo` = assemble/link শেষে চালানোর executable।

**Visual Studio Code-এ Run button চাপার পরিবর্তে আগে terminal-এ `make` এবং `./cminorcc` কমান্ড ব্যবহার করো।**
