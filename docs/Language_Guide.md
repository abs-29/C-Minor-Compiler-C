# C Minor language reference — SRS v1.0

Allowed types: signed 32-bit `int` for variables/parameters/expressions; `void` is a function return type and the sole marker in a zero-parameter declaration or definition. There are no globals, pointers, arrays or separate translation units. At least one function is required, including exactly `int main(void)`.

Functions may be declared before definition with prototypes. All prototypes must have matching definitions in the same file; a function call needs a prior declaration/definition. Definitions require named parameters, prototypes may use unnamed int parameters. Up to six int parameters are allowed, and direct and recursive calls are supported.

Blocks allow mixed `int name [= expr];` and statements. Statements are `{...}`, `;`, expression statement, `if/else`, `while`, `for`, `break`, `continue` and `return`. For-loop initializer can be omitted, an expression, or one int declaration. The loop variable is invisible after the loop. Every int function must have `return expr;` as its final top-level block item; void functions may fall through.

**Expressions:** decimal int literals (0–2147483647), declared variables, direct function calls, parentheses, unary `+ - !`, multiplication/division/remainder, addition/subtraction, signed comparisons, equalities, logical `&& ||`, and assignment `=`. Assignment is right-associative and must target a declared int identifier. Normal binary operations associate left to right. `&&` and `||` short-circuit. Operand and call argument evaluation is left-to-right; assignment evaluates its right side before storing.

**Comments:** `//` and non-nested `/* ... */`; LF and CRLF accepted. ASCII source only. `#`, `%:`, backslash-newline, preprocessing directives and source preprocessor functionality are rejected.

**Not supported:** `++`, `--`, compound assignments, strings, chars, floats, bool, globals, pointers, arrays, structs, external library calls such as `printf`, `#include`, `0x10`, leading-zero decimal forms such as `012`, or literal values greater than 2147483647.

Execution indicates success with `main` exit status `0`; no console printing is required by the compulsory profile. Signed overflow, division by zero, INT_MIN / -1 and reading uninitialized variables are undefined and should not be used in correctness tests.

**Resource limits in the implementation:** 1MB source, 100000 tokens, 2048 physical source characters per line, 16 nested blocks, 64 parser expression-recursion depth. SRS minima tested in `tests/boundary/`: 32KiB/4000 tokens, 32 function definitions, 64 locals in one block, 16 nested blocks and 16 nested parentheses.
