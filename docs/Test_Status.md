# Verification record — C-language compiler implementation

## Results observed in this environment

| Check | Result |
|---|---|
| GCC builds all six C source files with `-std=c11 -O0 -Wall -Wextra -Wpedantic` | PASS; zero compiler warnings after fixes |
| 40 positive source tests (`--check`) | 40/40 PASS |
| 49 negative source tests (`--check`) | 49/49 rejected |
| Boundary cases: 32KiB/4000+ tokens, 32 functions, 64 locals, 16 blocks, 16 parentheses | 5/5 PASS through semantic check and LLVM IR output |
| 100 distinct invalid source files, independent compiler processes, 5-second `timeout` each | 100/100 rejected with source-error exit 1 |
| Instructor SRS Appendix B four positive programs | PASS, process exit 0 in development LLVM IR smoke test |
| Total 40 positive LLVM IR development executions via Clang 17 | 40/40 PASS (development-only; not approved native acceptance path) |
| Existing `.s` preservation when LLVM `llc` unavailable | PASS, unchanged sentinel file; compiler exited 1 |
| Unsupported `--backend=qbe` returns command misuse status 2 | PASS |

Evidence files in `evidence/`. All results refer to tests actually run here; do not copy these as evidence for a different system without running them again.

## Not yet verified (do not mark full SRS acceptance)

1. **LLVM `llc` native backend:** llc is not installed here, so official `.ll → llc → .s → gcc -c → .o → gcc link → ELF` compatibility and running the full positive suite through this exact path remain untested.
2. Complete final **requirement-by-requirement** audit and teacher acceptance, including full malformed input categories, output reproducibility across toolchain versions, all stated resource/runtime bounds, and platform configuration.
3. Official toolchain version and resulting deterministic `.s` assembly in your Linux/WSL installation.

The automated `make check` command runs the official native positive cases when `llc` and GNU/GCC are installed. If those tools are missing it prints **SKIP** rather than claiming a pass.
