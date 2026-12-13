#include "common.h"

IRFunction *ir_functions=NULL;
int ir_count=0;
static IRFunction *current=NULL;
static int next_label=0;
static int break_to[128],continue_to[128],loops=0;

static int label_new(void){return next_label++;}
static int temp_new(void){return current->temps++;}
static Instr *emit(IROp op){
    if(current->count==current->capacity){current->capacity=current->capacity?current->capacity*2:128;current->inst=realloc(current->inst,sizeof(Instr)*(size_t)current->capacity);if(!current->inst)exit(1);}
    Instr *i=&current->inst[current->count++];memset(i,0,sizeof(*i));i->kind=op;i->dest=-1;i->sym=-1;i->function_sym=-1;return i;
}
static void do_label(int label){emit(IR_LABEL)->label=label;}
static void do_jump(int label){emit(IR_JUMP)->label=label;}
static void do_jz(Val val,int label){Instr *i=emit(IR_JZ);i->left=val;i->label=label;}
static void do_move(int dest,Val val){Instr *i=emit(IR_MOVE);i->dest=dest;i->left=val;}
static Val lower_expr(Node *n){
    if(!n)return constant(0);
    switch(n->kind){
        case N_NUMBER:return constant(n->value);
        case N_VAR:{int t=temp_new();Instr *i=emit(IR_LOAD);i->dest=t;i->sym=n->sym;return temporary(t);}
        case N_PAREN:return lower_expr(n->a);
        case N_ASSIGN:{Val v=lower_expr(n->b);Instr *i=emit(IR_STORE);i->sym=n->sym;i->left=v;return v;}
        case N_UNARY:{Val v=lower_expr(n->a);if(!strcmp(n->op,"+"))return v;int t=temp_new();Instr *i=emit(IR_UNARY);i->dest=t;i->op=n->op;i->left=v;return temporary(t);}
        case N_BINARY:{
            if(!strcmp(n->op,"&&")){
                int result=temp_new(),false_label=label_new(),end_label=label_new();
                do_jz(lower_expr(n->a),false_label);
                do_jz(lower_expr(n->b),false_label);
                do_move(result,constant(1));do_jump(end_label);
                do_label(false_label);do_move(result,constant(0));do_label(end_label);
                return temporary(result);
            }
            if(!strcmp(n->op,"||")){
                int result=temp_new(),right_label=label_new(),false_label=label_new(),end_label=label_new();
                do_jz(lower_expr(n->a),right_label);
                do_move(result,constant(1));do_jump(end_label);
                do_label(right_label);
                do_jz(lower_expr(n->b),false_label);
                do_move(result,constant(1));do_jump(end_label);
                do_label(false_label);do_move(result,constant(0));do_label(end_label);
                return temporary(result);
            }
            Val x=lower_expr(n->a),y=lower_expr(n->b);
            int t=temp_new();Instr *i=emit(IR_BINARY);i->dest=t;i->left=x;i->right=y;i->op=n->op;
            return temporary(t);
        }
        case N_CALL:{
            Val args[MAX_PARAMS];for(int j=0;j<n->count;j++)args[j]=lower_expr(n->items[j]);
            int is_void=symbols[n->sym].rettype;
            int t=is_void?-1:temp_new();
            Instr *i=emit(IR_CALL);i->dest=t;i->argc=n->count;i->function_sym=n->sym;i->ret_void=is_void;
            for(int j=0;j<n->count;j++)i->args[j]=args[j];
            return is_void?constant(0):temporary(t);
        }
        default:fail_at("BACKEND_ERROR",n->line,n->col,"cannot lower expression");return constant(0);
    }
}
static void lower_stmt(Node *n){
    if(!n)return;
    switch(n->kind){
        case N_BLOCK:
            for(int j=0;j<n->count;j++)lower_stmt(n->items[j]);
            break;
        case N_DECL:
            if(n->a){Val v=lower_expr(n->a);Instr *i=emit(IR_STORE);i->sym=n->sym;i->left=v;}break;
        case N_EXPRSTMT:if(n->a)(void)lower_expr(n->a);break;
        case N_EMPTY:break;
        case N_RETURN:{Instr *i;Val v=constant(0);int is_void=n->a==NULL;if(!is_void)v=lower_expr(n->a);i=emit(IR_RETURN);i->ret_void=is_void;i->left=v;break;}
        case N_IF:{
            int els=label_new(),end=label_new();do_jz(lower_expr(n->a),els);
            lower_stmt(n->b);
            if(n->c){do_jump(end);do_label(els);lower_stmt(n->c);do_label(end);}else do_label(els);
            break;
        }
        case N_WHILE:{
            int cond=label_new(),end=label_new();
            do_label(cond);do_jz(lower_expr(n->a),end);
            break_to[loops]=end;continue_to[loops]=cond;loops++;
            lower_stmt(n->b);loops--;
            do_jump(cond);do_label(end);break;
        }
        case N_FOR:{
            int cond=label_new(),update=label_new(),end=label_new();
            if(n->a)lower_stmt(n->a);
            do_label(cond);
            if(n->b)do_jz(lower_expr(n->b),end);
            break_to[loops]=end;continue_to[loops]=update;loops++;
            lower_stmt(n->d);loops--;
            do_label(update);
            if(n->c)(void)lower_expr(n->c);
            do_jump(cond);do_label(end);break;
        }
        case N_BREAK:do_jump(break_to[loops-1]);break;
        case N_CONTINUE:do_jump(continue_to[loops-1]);break;
        default:fail_at("BACKEND_ERROR",n->line,n->col,"cannot lower statement");
    }
}
void build_ir(void){
    ir_functions=newmem(sizeof(IRFunction)*(size_t)program.count);
    for(int p=0;p<program.count;p++){
        Node *fn=program.items[p];if(fn->kind==N_PROTO)continue;
        current=&ir_functions[ir_count++];current->fn=fn;next_label=0;loops=0;
        lower_stmt(fn->a);
    }
}
static void show_value(Val v){if(v.is_const)printf("%d",v.n);else printf("t%d",v.n);}
void dump_ir(void){
    for(int f=0;f<ir_count;f++){
        IRFunction *fn=&ir_functions[f];printf("function %s:\n",fn->fn->name);
        for(int p=0;p<fn->count;p++){
            Instr *i=&fn->inst[p];printf("  ");
            switch(i->kind){
                case IR_LABEL:printf("L%d:",i->label);break;
                case IR_LOAD:printf("t%d = load v%d",i->dest,i->sym);break;
                case IR_STORE:printf("store v%d, ",i->sym);show_value(i->left);break;
                case IR_MOVE:printf("t%d = ",i->dest);show_value(i->left);break;
                case IR_UNARY:printf("t%d = %s",i->dest,i->op);show_value(i->left);break;
                case IR_BINARY:printf("t%d = ",i->dest);show_value(i->left);printf(" %s ",i->op);show_value(i->right);break;
                case IR_JZ:printf("ifzero ");show_value(i->left);printf(" goto L%d",i->label);break;
                case IR_JUMP:printf("goto L%d",i->label);break;
                case IR_CALL:if(!i->ret_void)printf("t%d = ",i->dest);printf("call %s(",symbols[i->function_sym].name);for(int j=0;j<i->argc;j++){if(j)printf(", ");show_value(i->args[j]);}printf(")");break;
                case IR_RETURN:printf("return");if(!i->ret_void){putchar(' ');show_value(i->left);}break;
            }
            putchar('\n');
        }
    }
}
