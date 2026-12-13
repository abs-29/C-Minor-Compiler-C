#include "common.h"
Symbol *symbols=NULL;
int symbol_count=0;
Scope *scopes=NULL;
int scope_count=0;
static int sym_cap=0,scope_cap=0;
static int current_function=-1,loop_depth=0;

static int add_scope(int parent){
    if(scope_count==scope_cap){scope_cap=scope_cap?scope_cap*2:32;scopes=realloc(scopes,sizeof(Scope)*(size_t)scope_cap);if(!scopes)exit(1);}
    int id=scope_count++;scopes[id]=(Scope){id,parent};return id;
}
static int add_symbol(const char *name,int kind,int scope,Node *n){
    if(symbol_count==sym_cap){sym_cap=sym_cap?sym_cap*2:64;symbols=realloc(symbols,sizeof(Symbol)*(size_t)sym_cap);if(!symbols)exit(1);}
    int id=symbol_count++;symbols[id]=(Symbol){.id=id,.scope=scope,.kind=kind,.line=n->line,.col=n->col,.name=copystr(name)};
    return id;
}
static int same_scope(const char *name,int scope){
    for(int i=0;i<symbol_count;i++)if(symbols[i].scope==scope && symbols[i].kind!=SYM_FUNCTION&&!strcmp(symbols[i].name,name))return i;
    return -1;
}
static int find_local(int scope,const char *name){
    while(scope>=0){
        int id=same_scope(name,scope);
        if(id>=0)return id;
        scope=scopes[scope].parent;
    }
    return -1;
}
static int find_func(const char *name){
    for(int i=0;i<symbol_count;i++)
        if(symbols[i].kind==SYM_FUNCTION && !strcmp(symbols[i].name,name))return i;
    return -1;
}
static void record_use(int sid,Node *n){
    Symbol *s=&symbols[sid];
    if(s->use_count==s->use_capacity){
        s->use_capacity=s->use_capacity?s->use_capacity*2:8;
        s->uses=realloc(s->uses,sizeof(Use)*(size_t)s->use_capacity);
        if(!s->uses)exit(1);
    }
    s->uses[s->use_count++]=(Use){n->line,n->col};
}
static int declare_local(Node *n,int scope,int kind){
    if(same_scope(n->name,scope)>=0)fail_at("NAME_ERROR",n->line,n->col,"'%s' already declared in this scope",n->name);
    int sid=add_symbol(n->name,kind,scope,n);n->sym=sid;return sid;
}
static int expr(Node *n,int scope);
static void int_expr(Node *n,int scope){if(expr(n,scope)!=0)fail_at("TYPE_ERROR",n->line,n->col,"an int value is required here");}
static int expr(Node *n,int scope){
    if(!n)return 1;
    switch(n->kind){
        case N_NUMBER:n->type=0;break;
        case N_VAR:{
            int id=find_local(scope,n->name);
            if(id<0){if(find_func(n->name)>=0)fail_at("TYPE_ERROR",n->line,n->col,"function '%s' is not an int variable",n->name);
                fail_at("NAME_ERROR",n->line,n->col,"undeclared variable '%s'",n->name);}
            n->sym=id;n->type=0;record_use(id,n);break;
        }
        case N_PAREN:n->type=expr(n->a,scope);break;
        case N_UNARY:int_expr(n->a,scope);n->type=0;break;
        case N_BINARY:int_expr(n->a,scope);int_expr(n->b,scope);n->type=0;break;
        case N_ASSIGN:{
            Node *target=n->a;while(target && target->kind==N_PAREN)target=target->a;
            if(!target||target->kind!=N_VAR)fail_at("TYPE_ERROR",n->line,n->col,"left side of assignment must be an identifier");
            int_expr(target,scope);int_expr(n->b,scope);n->sym=target->sym;n->type=0;break;
        }
        case N_CALL:{
            if(find_local(scope,n->name)>=0)fail_at("CALL_ERROR",n->line,n->col,"'%s' is a variable, not a function",n->name);
            int id=find_func(n->name);
            if(id<0)fail_at("CALL_ERROR",n->line,n->col,"function '%s' needs a prior declaration",n->name);
            if(n->count!=symbols[id].argc)fail_at("CALL_ERROR",n->line,n->col,"'%s' needs %d argument(s), got %d",n->name,symbols[id].argc,n->count);
            for(int i=0;i<n->count;i++)int_expr(n->items[i],scope);
            n->sym=id;n->type=symbols[id].rettype;record_use(id,n);break;
        }
        default:fail_at("TYPE_ERROR",n->line,n->col,"invalid expression node");
    }
    return n->type;
}
static void statement(Node *n,int scope);
static void block(Node *n,int parent,int make_inner){
    int here=make_inner?add_scope(parent):parent;
    n->scope=here;
    for(int i=0;i<n->count;i++){
        Node *item=n->items[i];
        if(item->kind==N_DECL){
            declare_local(item,here,SYM_LOCAL);
            if(item->a)int_expr(item->a,here);
        } else statement(item,here);
    }
}
static void statement(Node *n,int scope){
    switch(n->kind){
        case N_BLOCK:block(n,scope,1);break;
        case N_EXPRSTMT:(void)expr(n->a,scope);break;
        case N_EMPTY:break;
        case N_IF:
            int_expr(n->a,scope);statement(n->b,scope);if(n->c)statement(n->c,scope);break;
        case N_WHILE:
            int_expr(n->a,scope);loop_depth++;statement(n->b,scope);loop_depth--;break;
        case N_FOR:{
            int inner=add_scope(scope);n->scope=inner;
            if(n->a){
                if(n->a->kind==N_DECL){declare_local(n->a,inner,SYM_LOCAL);if(n->a->a)int_expr(n->a->a,inner);}
                else statement(n->a,inner);
            }
            if(n->b)int_expr(n->b,inner);
            if(n->c)(void)expr(n->c,inner);
            loop_depth++;statement(n->d,inner);loop_depth--;break;
        }
        case N_BREAK:case N_CONTINUE:
            if(!loop_depth)fail_at("CONTROL_FLOW_ERROR",n->line,n->col,"%s outside a loop",n->kind==N_BREAK?"break":"continue");
            break;
        case N_RETURN:
            if(symbols[current_function].rettype){if(n->a)fail_at("RETURN_ERROR",n->line,n->col,"void functions require 'return;'");}
            else{if(!n->a)fail_at("RETURN_ERROR",n->line,n->col,"int functions require a return value");int_expr(n->a,scope);}
            break;
        default:fail_at("SYNTAX_ERROR",n->line,n->col,"unknown statement");
    }
}
void analyze_program(void){
    add_scope(-1);
    if(program.count==0)fail_at("NAME_ERROR",1,1,"source requires a function definition");
    for(int i=0;i<program.count;i++){
        Node *n=program.items[i];int f=find_func(n->name);
        if(f<0){f=add_symbol(n->name,SYM_FUNCTION,0,n);symbols[f].rettype=n->rettype;symbols[f].argc=n->count;}
        else if(symbols[f].rettype!=n->rettype||symbols[f].argc!=n->count)
            fail_at("TYPE_ERROR",n->line,n->col,"incompatible function declaration '%s'",n->name);
        if(n->kind==N_FUNC){
            if(symbols[f].defined)fail_at("NAME_ERROR",n->line,n->col,"duplicate function definition '%s'",n->name);
            symbols[f].defined=1;
        }
        n->sym=f;
        if(n->kind==N_FUNC){
            current_function=f;
            int parent=add_scope(0);
            for(int p=0;p<n->count;p++)declare_local(n->items[p],parent,SYM_PARAMETER);
            block(n->a,parent,0);
            if(n->rettype==0){
                Node *last=n->a->count?n->a->items[n->a->count-1]:NULL;
                if(!last||last->kind!=N_RETURN||!last->a)fail_at("RETURN_ERROR",n->a->line,n->a->col,"int function '%s' needs final top-level return <expression>;",n->name);
            }
            current_function=-1;
        }
    }
    for(int i=0;i<symbol_count;i++)if(symbols[i].kind==SYM_FUNCTION && !symbols[i].defined)
        fail_at("NAME_ERROR",symbols[i].line,symbols[i].col,"declared function '%s' has no definition",symbols[i].name);
    int main_id=find_func("main");
    if(main_id<0 || !symbols[main_id].defined || symbols[main_id].rettype!=0 || symbols[main_id].argc!=0)
        fail_at("RETURN_ERROR",program.items[0]->line,program.items[0]->col,"exactly one int main(void) definition is required");
}
void dump_symbols(void){
    puts("ID  NAME                 KIND       SCOPE  LOCATION  TYPE / SIGNATURE");
    for(int i=0;i<symbol_count;i++){
        Symbol *s=&symbols[i];
        printf("%-3d %-20s %-10s %-6d %d:%-6d ",s->id,s->name,s->kind==SYM_FUNCTION?"function":s->kind==SYM_PARAMETER?"parameter":"local",s->scope,s->line,s->col);
        if(s->kind==SYM_FUNCTION)printf("%s (%d int args)%s",s->rettype?"void":"int",s->argc,s->defined?" defined":" prototype");
        else printf("int (symbol v%d)",s->id);
        printf("; resolved uses:");
        if(!s->use_count)printf(" none");
        for(int j=0;j<s->use_count;j++)printf(" %d:%d",s->uses[j].line,s->uses[j].col);
        puts("");
    }
}
