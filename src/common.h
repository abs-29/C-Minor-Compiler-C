#ifndef CMINOR_COMMON_H
#define CMINOR_COMMON_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdint.h>

#define VERSION "1.0-C"
#define MAX_PARAMS 6
#define MAX_SOURCE 1048576
#define MAX_TOKENS 100000

typedef struct { char *text; int kind, line, col, end_line, end_col; } Token;
enum {TK_END, TK_ID, TK_NUM, TK_OTHER};
extern Token *tokens;
extern int token_count, pos;
extern const char *source_path;

void fail_at(const char *code, int line, int col, const char *fmt, ...);
void *newmem(size_t size);
char *copystr(const char *str);
void lex_source(const char *source);
void dump_tokens(void);

typedef enum {
    N_FUNC, N_PROTO, N_PARAM, N_BLOCK, N_DECL, N_IF, N_WHILE, N_FOR,
    N_BREAK, N_CONTINUE, N_RETURN, N_EMPTY, N_EXPRSTMT,
    N_NUMBER, N_VAR, N_CALL, N_UNARY, N_BINARY, N_ASSIGN, N_PAREN
} NodeKind;

typedef struct Node {
    NodeKind kind;
    int line, col, end_line, end_col;
    char *name, *op;
    int value, rettype, sym, type, scope;
    struct Node *a,*b,*c,*d;
    struct Node **items;
    int count, capacity;
} Node;

typedef struct { Node **items; int count, capacity; } Program;
extern Program program;
Node *make_node(NodeKind kind, Token start);
void node_append(Node *node, Node *item);
void parse_source(void);
void dump_ast(void);

typedef struct { int line, col; } Use;
typedef struct {
    int id, scope, kind, line, col, rettype, argc, defined;
    char *name;
    Use *uses;
    int use_count, use_capacity;
} Symbol;
enum {SYM_FUNCTION, SYM_PARAMETER, SYM_LOCAL};
typedef struct { int id, parent; } Scope;
extern Symbol *symbols;
extern int symbol_count;
extern Scope *scopes;
extern int scope_count;
void analyze_program(void);
void dump_symbols(void);

typedef struct { int is_const, n; } Val;
static inline Val constant(int n) { Val v={1,n}; return v; }
static inline Val temporary(int n) { Val v={0,n}; return v; }

typedef enum {IR_LABEL,IR_LOAD,IR_STORE,IR_MOVE,IR_UNARY,IR_BINARY,IR_JZ,IR_JUMP,IR_CALL,IR_RETURN} IROp;
typedef struct {
    IROp kind;
    int dest, sym, label, ret_void, argc, function_sym;
    const char *op;
    Val left, right, args[MAX_PARAMS];
} Instr;
typedef struct {
    Node *fn;
    Instr *inst;
    int count, capacity, temps;
} IRFunction;
extern IRFunction *ir_functions;
extern int ir_count;
void build_ir(void);
void dump_ir(void);
void write_llvm(FILE *out);
#endif
