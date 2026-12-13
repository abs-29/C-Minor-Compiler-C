# Dependencies and environment

- Compiler implementation: ISO C11 standard library and POSIX/Linux facilities (`fork`, `execvp`, `waitpid`, `mkstemp`, `rename`).
- Build compiler: GCC 14.2.0 (validated locally), with Make.
- Native assembly backend: LLVM `llc` (required by SRS; not installed in local authoring environment). SRS reference: LLVM `llc` 23.1.3; alternative version must be documented and compatibility-tested.
- Assembly/linking: GNU-compatible assembler and GCC driver on Linux x86-64 (required for native acceptance).
- Tests: Bash and `timeout` (GNU Coreutils), plus GCC for native tests.
- Development-only LLVM IR validation: Clang 17 (`-x ir`); NOT a replacement for approved `llc` backend.

Use WSL2 Ubuntu or Linux x86-64. Windows native GCC may build these C source files only after POSIX adaptations; the SRS target is Linux ELF, so use WSL2.

Installed authoring versions checked: GCC 14.2.0, Clang 17.0.0, `llc` not found, Linux x86-64. For your own SRS evidence run `gcc --version`, `llc --version`, `uname -m`, `make check` and store the real terminal output.
