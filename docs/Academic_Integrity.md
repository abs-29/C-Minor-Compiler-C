# Academic integrity / disclosure

The instructor SRS EXT-009 requires disclosure of outside assistance, third-party packages and AI usage according to course rules. This project was drafted with AI assistance and was prepared as a study implementation. Review and change it as you understand the functions; be able to explain each compiler stage, run the test suite yourself, and record your real machine's results before submitting.

Reused public tools: ISO C11 standard library, GCC for building the compiler, GNU assembler/linker for generated assembly, LLVM `llc` for native backend, GNU Make and Bash/timeout for tests. Development-only smoke tests used Clang 17 to validate generated LLVM IR; Clang is **not** used as the required SRS production backend. No full third-party C parser/compiler frontend is used.

Four `examples/B*.cm` are transcribed from the instructor's SRS Appendix B and are labeled as instructional acceptance examples. The test cases were assembled for this project, with assistance. Please do not claim independent authorship of generated materials contrary to your school's policy.
