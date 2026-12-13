# GitHub-এ এই C Minor Compiler project push করা (Mac)

এখানে **সম্পূর্ণ C source** আছে; `cminorcc` নামে compiled binary repo-তে দেওয়া হয় না।

## Step 1 — GitHub-এ নতুন public repository তৈরি

1. https://github.com/new খুলে **Owner: abs-29** নির্বাচন করো।
2. **Repository name:** `c-minor-compiler-c`
3. **Visibility:** Public
4. README, .gitignore বা license auto-generate করো না (এই package-এ README ও .gitignore আছে)।
5. **Create repository** চাপো।

## Step 2 — VS Code terminal (Mac)

ZIP extract করে **C_Minor_Compiler_C** folder-এর ভেতরে Terminal চালাও।

```bash
git --version
git init -b main
git add .
git status
git commit -m "Initial commit: C Minor compiler in C"
git remote add origin https://github.com/abs-29/C-Minor-Compiler-C.git
git push -u origin main
```

যদি প্রথমবার git commit করার সময় identity চায়, নিজের GitHub-এ ব্যবহার করা নাম ও email দিয়ে configure করো:

```bash
git config --global user.name "Your Name"
git config --global user.email "your-email@example.com"
```

**Password authentication:** GitHub HTTPS-এ account password নয়, Git Credential Manager / browser sign-in / fine-grained token ব্যবহার হয়। Password বা token কাউকে পাঠাবে না।

## Step 3 — verify

এই URL খুলে `src/`, `examples/`, `tests/`, `docs/` এবং `README.md` আছে কি না দেখো:

https://github.com/abs-29/C-Minor-Compiler-C

## Notes

- `.gitignore` compiled executables (`cminorcc`), `.o`, `.s`, top-level `.ll`, Mac/editor temp files বাদ রাখবে।
- Code build: `make` (Linux/WSL), বা Mac-এ `make CC=clang`।
- Sample check: `./cminorcc --check examples/B1_precedence.cm`।
- SRS-এর native `llc` output-এর চূড়ান্ত পরীক্ষা Linux x86-64 পরিবেশে করতে হবে।
- Repository public হলে অন্যরা সব committed code দেখতে পাবে। Copy/AI assistance নিয়ে coursework নিয়ম মানবে; `docs/Academic_Integrity.md` রয়েছে।
