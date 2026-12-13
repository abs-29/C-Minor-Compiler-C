#include "common.h"

Program program={0};
static int block_depth=0, expr_depth=0,stmt_depth=0,unary_depth=0;
static Token peek(void){return tokens[pos];}
static Token prev(void){return tokens[pos>0?pos-1:0];}
static int check(const char *s){return !strcmp(peek().text,s);}
static Token take(void){Token t=peek();if(t.kind!=TK_END)pos++;return t;}
static int accept(const char *s){if(check(s)){take();return 1;}return 0;}
static Token expect(const char *s){Token t=peek();if(!accept(s))fail_at("SYNTAX_ERROR",t.line,t.col,"expected '%s', found '%s'",s,t.text[0]?t.text:"end of file");return t;}
static Token identifier(void){Token t=peek();if(t.kind!=TK_ID)fail_at("SYNTAX_ERROR",t.line,t.col,"expected identifier, found '%s'",t.text);return take();}

Node *make_node(NodeKind kind, Token start){Node *n=newmem(sizeof(Node));n->kind=kind;n->line=start.line;n->col=start.col;n->end_line=start.end_line;n->end_col=start.end_col;n->sym=-1;n->type=-1;n->scope=-1;return n;}
static Node *finish(Node *n){Token t=prev();n->end_line=t.end_line;n->end_col=t.end_col;return n;}
void node_append(Node *node, Node *item){
    if(node->count==node->capacity){node->capacity=node->capacity?node->capacity*2:8;node->items=realloc(node->items,sizeof(Node*)*(size_t)node->capacity);if(!node->items)exit(1);}
    node->items[node->count++]=item;
}
static void append_program(Node *node){
    if(program.count==program.capacity){program.capacity=program.capacity?program.capacity*2:8;program.items=realloc(program.items,sizeof(Node*)*(size_t)program.capacity);if(!program.items)exit(1);}
    program.items[program.count++]=node;
}
static Node *expression(void);
static Node *statement(void);
static Node *block(void);
static Node *declaration(void);

static Node *primary(void){
    Token start=peek();
    if(start.kind==TK_NUM){take();Node *n=make_node(N_NUMBER,start);n->value=(int)strtol(start.text,NULL,10);return finish(n);}
    if(start.kind==TK_ID){
        take();Node *n;
        if(accept("(")){
            n=make_node(N_CALL,start);n->name=copystr(start.text);
            if(!check(")")){
                node_append(n,expression());
                while(accept(","))node_append(n,expression());
            }
            expect(")");return finish(n);
        }
        n=make_node(N_VAR,start);n->name=copystr(start.text);return finish(n);
    }
    if(accept("(")){
        Node *n=make_node(N_PAREN,start);n->a=expression();expect(")");return finish(n);
    }
    fail_at("SYNTAX_ERROR",start.line,start.col,"expected expression, found '%s'",start.text[0]?start.text:"end of file");return NULL;
}
static Node *unary(void){
    if(check("+")||check("-")||check("!")){
        Token t=take();if(++unary_depth>16)fail_at("LIMIT_ERROR",t.line,t.col,"unary nesting exceeds 16");
        Node *n=make_node(N_UNARY,t);n->op=copystr(t.text);n->a=unary();unary_depth--;return finish(n);
    }
    return primary();
}
static Node *multiplicative(void){Node *l=unary();while(check("*")||check("/")||check("%")){Token op=take();Node *n=make_node(N_BINARY,op);n->op=copystr(op.text);n->line=l->line;n->col=l->col;n->a=l;n->b=unary();l=finish(n);}return l;}
static Node *additive(void){Node *l=multiplicative();while(check("+")||check("-")){Token op=take();Node *n=make_node(N_BINARY,op);n->op=copystr(op.text);n->line=l->line;n->col=l->col;n->a=l;n->b=multiplicative();l=finish(n);}return l;}
static Node *relational(void){Node *l=additive();while(check("<")||check("<=")||check(">")||check(">=")){Token op=take();Node *n=make_node(N_BINARY,op);n->op=copystr(op.text);n->line=l->line;n->col=l->col;n->a=l;n->b=additive();l=finish(n);}return l;}
static Node *equality(void){Node *l=relational();while(check("==")||check("!=")){Token op=take();Node *n=make_node(N_BINARY,op);n->op=copystr(op.text);n->line=l->line;n->col=l->col;n->a=l;n->b=relational();l=finish(n);}return l;}
static Node *land(void){Node *l=equality();while(check("&&")){Token op=take();Node *n=make_node(N_BINARY,op);n->op=copystr(op.text);n->line=l->line;n->col=l->col;n->a=l;n->b=equality();l=finish(n);}return l;}
static Node *lor(void){Node *l=land();while(check("||")){Token op=take();Node *n=make_node(N_BINARY,op);n->op=copystr(op.text);n->line=l->line;n->col=l->col;n->a=l;n->b=land();l=finish(n);}return l;}
static Node *expression(void){
    Token start=peek();if(++expr_depth>64)fail_at("LIMIT_ERROR",start.line,start.col,"expression nesting too deep");
    Node *n=lor();
    if(accept("=")){Node *a=make_node(N_ASSIGN,start);a->a=n;a->b=expression();n=finish(a);}
    expr_depth--;return n;
}
static Node *declaration(void){
    Token start=expect("int");
    if(check("*"))fail_at("UNSUPPORTED_FEATURE",peek().line,peek().col,"pointers are not supported");
    Token t=identifier();Node *n=make_node(N_DECL,start);n->name=copystr(t.text);
    if(accept("="))n->a=expression();
    expect(";");return finish(n);
}
static Node *block(void){
    Token start=expect("{");if(++block_depth>16)fail_at("LIMIT_ERROR",start.line,start.col,"block nesting exceeds 16");
    Node *n=make_node(N_BLOCK,start);
    while(!check("}")&&peek().kind!=TK_END){node_append(n,check("int")?declaration():statement());}
    expect("}");block_depth--;return finish(n);
}
static Node *statement(void){
    Token start=peek();if(++stmt_depth>80)fail_at("LIMIT_ERROR",start.line,start.col,"statement nesting too deep");
    Node *n=NULL;
    if(check("{"))n=block();
    else if(accept("if")){
        n=make_node(N_IF,start);expect("(");n->a=expression();expect(")");n->b=statement();if(accept("else"))n->c=statement();finish(n);
    } else if(accept("while")){
        n=make_node(N_WHILE,start);expect("(");n->a=expression();expect(")");n->b=statement();finish(n);
    } else if(accept("for")){
        n=make_node(N_FOR,start);expect("(");
        if(check("int"))n->a=declaration();
        else if(!accept(";")){Token t=peek();n->a=make_node(N_EXPRSTMT,t);n->a->a=expression();expect(";");finish(n->a);}
        if(!check(";"))n->b=expression();
        expect(";");
        if(!check(")"))n->c=expression();
        expect(")");n->d=statement();finish(n);
    } else if(accept("break")){n=make_node(N_BREAK,start);expect(";");finish(n);}
    else if(accept("continue")){n=make_node(N_CONTINUE,start);expect(";");finish(n);}
    else if(accept("return")){
        n=make_node(N_RETURN,start);if(!check(";"))n->a=expression();expect(";");finish(n);
    } else if(accept(";")){n=finish(make_node(N_EMPTY,start));}
    else if(check("int")||check("void"))fail_at("SYNTAX_ERROR",start.line,start.col,"declaration requires a block or for initializer");
    else {n=make_node(N_EXPRSTMT,start);n->a=expression();expect(";");finish(n);}
    stmt_depth--;return n;
}
static Node *external(void){
    Token start=take();if(strcmp(start.text,"int")&&strcmp(start.text,"void"))fail_at("SYNTAX_ERROR",start.line,start.col,"expected function return type int or void");
    Token name=identifier();Node *n=make_node(N_FUNC,start);n->name=copystr(name.text);n->rettype=!strcmp(start.text,"void");
    expect("(");
    if(accept("void")){if(!check(")"))fail_at("SYNTAX_ERROR",peek().line,peek().col,"use (void) for zero arguments");}
    else {
        if(check(")"))fail_at("SYNTAX_ERROR",peek().line,peek().col,"use (void), not (), in definitions/prototypes");
        do {
            Token p=expect("int");if(check("*"))fail_at("UNSUPPORTED_FEATURE",peek().line,peek().col,"pointers are not supported");
            Node *param=make_node(N_PARAM,p);if(peek().kind==TK_ID)param->name=copystr(take().text);
            finish(param);node_append(n,param);
            if(n->count>6)fail_at("UNSUPPORTED_FEATURE",p.line,p.col,"function has more than 6 arguments");
        } while(accept(","));
    }
    expect(")");
    if(accept(";")){n->kind=N_PROTO;return finish(n);}
    for(int i=0;i<n->count;i++)if(!n->items[i]->name)fail_at("SYNTAX_ERROR",n->items[i]->line,n->items[i]->col,"function definition requires named parameters");
    n->a=block();return finish(n);
}
void parse_source(void){while(peek().kind!=TK_END)append_program(external());}

static const char *kind_name(NodeKind k){
    const char *names[]={"Function","Prototype","Parameter","Block","Decl","If","While","For","Break","Continue","Return","Empty","ExprStmt","Number","Var","Call","Unary","Binary","Assign","Paren"};return names[(int)k];
}
static void print_tree(Node *n,int indent){
    if(!n)return;
    for(int i=0;i<indent;i++)printf("  ");
    printf("%s [%d:%d-%d:%d]",kind_name(n->kind),n->line,n->col,n->end_line,n->end_col);
    if(n->name)printf(" name=%s",n->name);
    if(n->op)printf(" op=%s",n->op);
    if(n->kind==N_NUMBER)printf(" value=%d",n->value);
    if(n->kind==N_FUNC||n->kind==N_PROTO)printf(" return=%s",n->rettype?"void":"int");
    puts("");
    for(int i=0;i<n->count;i++)print_tree(n->items[i],indent+1);
    print_tree(n->a,indent+1);print_tree(n->b,indent+1);print_tree(n->c,indent+1);print_tree(n->d,indent+1);
}
void dump_ast(void){for(int i=0;i<program.count;i++)print_tree(program.items[i],0);}
