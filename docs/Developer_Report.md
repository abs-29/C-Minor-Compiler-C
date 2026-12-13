# Developer Report: C Minor Compiler (C Implementation)

## Overview

The compiler is implemented in ISO C11 using handwritten scanner, parser, semantics, IR generation and LLVM lowering. The six `src/*.c` files form one `cminorcc` program. It implements the course-defined C Minor language described in the instructor's SRS v1.0, not the whole C standard.

## Pipeline and ownership

```
Input .cm / .c
    |
    v
lexer.c             -> Token list (line and column)
    |
    v
parser.c            -> AST nodes (functions/statements/expressions)
    |
    v
semantics.c         -> Scope table, symbol IDs, type/call checks
    |
    v
ir.c                -> Independent three-address instructions
    |
    v
llvm.c              -> Textual LLVM IR (.ll)
    |
    v
LLVM llc [external] -> Linux x86-64 assembly (.s)
    |
    v
GCC/as/ld [external]-> object (.o) and executable
```

The compiler does not send C Minor source to GCC/Clang, nor translate source into regenerated C for GCC. GCC builds the student compiler and later assembles/links the **generated assembly only**. LLVM `llc` handles native register allocation and instruction selection; none of that is student-written optimization.

## Lexer — `src/lexer.c`

`lex_source()` moves through the input one character at a time. The scanner skips whitespace and `//`/`/* */` comments, creates tokens, tracks line and column, and rejects disallowed preprocessor directives, unsupported symbols and malformed literals. Input `a/**/b` becomes separate `a` and `b` identifiers. Token objects are simple structs from `src/common.h`.

## Parser — `src/parser.c`

The recursive-descent parser follows the grammar's precedence levels with functions such as `primary()`, `unary()`, `multiplicative()`, `additive()`, `relational()`, `equality()`, `land()`, `lor()` and `expression()`. Functions, prototypes, declarations, expressions and all compulsory statements are represented by `Node` structs. `--dump-ast` prints child nodes and their positions.

## Semantic analyzer — `src/semantics.c`

`analyze_program()` visits functions in source order. Compatible earlier prototypes make later definitions callable. Each block has a scope number and a parent scope. `find_local()` searches from the current scope outward, so nested shadowing works while duplicate same-scope declarations do not. Each `Node` variable or call gets a symbol index. The checker rejects void expressions in int positions, wrong argument counts, bad return forms and break/continue outside loops. Every int function must end with a top-level return expression.

## Independent IR — `src/ir.c`

The student IR is a simple instruction list. Examples:

```
t3 = load v2
t4 = t3 + 1
store v2, t4
ifzero t4 goto L2
goto L1
L2:
return 0
```

The IR has `load`, `store`, `move`, `unary`, `binary`, `ifzero`, `goto`, `label`, `call` and `return`. Unique symbol IDs (`vN`) prevent shadowed variables from being confused. `&&` and `||` generate branches to skip unnecessary right-hand expressions. For-loop `continue` targets its update label, then retests the condition.

## IR → LLVM — `src/llvm.c`

The LLVM backend consumes `Instr` objects created by `ir.c`, not AST nodes for expression translation. It maps each local to an `alloca i32` storage slot and each temporary to another slot. It lowers arithmetic into `add/sub/mul/sdiv/srem`, comparisons into signed `icmp` followed by `zext`, and conditions into `icmp` + `br`. Direct calls use typed i32 arguments, with `ret void` for void functions and `ret i32` for int functions.

## Driver / failure handling — `src/main.c`

The driver validates CLI arguments (exit 2 on misuse), reads exactly one `.cm` or `.c`, and runs each compiler stage. For ordinary assembly mode it creates temporary backend-IR and assembly files next to the requested destination and invokes LLVM `llc` using POSIX `fork`/`execvp`, never source-derived shell interpolation. It renames the temporary assembly only when llc succeeds, protecting a preexisting output file on error.

## Source/code pointers for viva

- `src/lexer.c : lex_source` — how tokens are produced
- `src/parser.c : expression / statement / external` — grammar handling
- `src/semantics.c : expr / statement / analyze_program` — semantic checks
- `src/ir.c : lower_expr / lower_stmt / build_ir` — IR generation
- `src/llvm.c : emit_function / write_llvm` — LLVM translation
- `src/main.c : main / make_assembly` — command and llc driver

## Validation and limitations

Local results: GCC build clean with `-std=c11 -O0 -Wall -Wextra -Wpedantic`, 89/89 positive/negative stage cases, 5/5 boundary cases, 100/100 malformed source files rejected by separate 5-second timed processes. All 40 positive programs compiled from generated LLVM IR to development executables with Clang 17 and returned exit 0. **This Clang development-only path is not the authorized llc SRS backend acceptance route.** Official llc native-output tests and complete requirement-by-requirement acceptance review are still pending in a suitable Linux/WSL environment.
