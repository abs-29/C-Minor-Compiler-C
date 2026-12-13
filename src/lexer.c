#include "common.h"
#include <stdarg.h>
Token *tokens=NULL;
int token_count=0, pos=0;
const char *source_path="<input>";
static int token_cap=0;

void *newmem(size_t n) {
    void *p=calloc(1,n ? n:1);
    if (!p) { fprintf(stderr,"error [LIMIT_ERROR]: out of memory\n"); exit(1); }
    return p;
}
char *copystr(const char *s) {
    size_t len=strlen(s);
    char *p=newmem(len+1);
    memcpy(p,s,len+1);
    return p;
}
void fail_at(const char *code, int line, int col, const char *fmt, ...) {
    va_list args;
    fprintf(stderr,"%s:%d:%d: error [%s]: ",source_path,line,col,code);
    va_start(args,fmt); vfprintf(stderr,fmt,args); va_end(args);
    fputc('\n',stderr); exit(1);
}
static void addtok(int kind, const char *begin, size_t length, int line, int col, int endline, int endcol) {
    if(token_count>=MAX_TOKENS) fail_at("LIMIT_ERROR",line,col,"too many tokens");
    if(token_count==token_cap){ token_cap=token_cap?token_cap*2:256; tokens=realloc(tokens,sizeof(Token)*(size_t)token_cap); if(!tokens)exit(1); }
    Token *t=&tokens[token_count++];
    t->text=newmem(length+1);memcpy(t->text,begin,length);
    t->kind=kind;t->line=line;t->col=col;t->end_line=endline;t->end_col=endcol;
}
static int name_start(int c){return(c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';}
static int digit(int c){return c>='0'&&c<='9';}
static int name_char(int c){return name_start(c)||digit(c);}
static int is_keyword(const char *s){
    const char *keys[]={"int","void","if","else","while","for","break","continue","return"};
    for(int i=0;i<9;i++)if(!strcmp(s,keys[i]))return 1;
    return 0;
}
static int reserved(const char *s){
    const char *words[]={"auto","char","const","double","enum","extern","float","goto","inline","long","register","restrict","short","signed","sizeof","static","struct","switch","typedef","union","unsigned","volatile","_Bool","_Complex","_Atomic","_Alignas","_Alignof","_Generic","_Noreturn","_Static_assert","_Thread_local","_BitInt","alignas","alignof","bool","constexpr","false","nullptr","static_assert","thread_local","true","typeof","typeof_unqual","do","case","default",NULL};
    for(int i=0;words[i];i++)if(!strcmp(s,words[i]))return 1;
    return 0;
}
static int pair_is(const char *s,const char *want){return s[0] && s[1] && s[0]==want[0] && s[1]==want[1];}
static int bad_operator(const char *s){
    const char *ops[]={"<<=",">>=","++","--","+=","-=","*=","/=","%=","<<",">>","&=","|=","^=","->","...","::",NULL};
    for(int j=0;ops[j];j++) if(!strncmp(s,ops[j],strlen(ops[j])))return (int)strlen(ops[j]);
    return 0;
}
void lex_source(const char *src){
    size_t len=strlen(src),i=0;
    int line=1,col=1,beginning=1;
    int line_chars=0, physical_line=1;
    for (size_t k=0;k<len;k++) {
        if (src[k]=='\r' || src[k]=='\n') {
            if (src[k]=='\r' && src[k+1]=='\n') k++;
            physical_line++;
            line_chars=0;
        } else if (++line_chars>2048) {
            fail_at("LIMIT_ERROR",physical_line,line_chars,"source line exceeds 2048 characters");
        }
    }
    if(len>MAX_SOURCE)fail_at("LIMIT_ERROR",1,1,"source exceeds 1 MB");
    while(i<len){
        unsigned char ch=(unsigned char)src[i];
        int sl=line,sc=col;
        if(ch>127)fail_at("LEXICAL_ERROR",line,col,"only ASCII source is supported");
        if(ch=='\r'||ch=='\n'){
            if(ch=='\r'&&src[i+1]=='\n')i++;
            i++;line++;col=1;beginning=1;continue;
        }
        
        if(ch==' '||ch=='\t'||ch=='\v'||ch=='\f'){i++;col++;continue;}
        if(ch=='/' && src[i+1]=='/'){
            i+=2;col+=2;
            while(src[i]&&src[i]!='\r'&&src[i]!='\n'){i++;col++; }
            continue;
        }
        if(ch=='/'&&src[i+1]=='*'){
            int start_line=line,start_col=col;
            i+=2;col+=2;
            while(src[i]&&!(src[i]=='*'&&src[i+1]=='/')){
                if(src[i]=='\r'||src[i]=='\n'){
                    if(src[i]=='\r'&&src[i+1]=='\n')i++;
                    i++;line++;col=1;beginning=1;
                } else {i++;col++;}
            }
            if(!src[i])fail_at("LEXICAL_ERROR",start_line,start_col,"unterminated block comment");
            i+=2;col+=2;continue;
        }
        if(ch=='\\'&&(src[i+1]=='\n'||src[i+1]=='\r'))fail_at("UNSUPPORTED_LINE_SPLICING",line,col,"backslash-newline is not supported");
        if(ch=='#'||(ch=='%'&&src[i+1]==':')){
            if(beginning)fail_at("UNSUPPORTED_PREPROCESSING_DIRECTIVE",line,col,"preprocessing directives are not supported");
            fail_at("LEXICAL_ERROR",line,col,"unexpected character in source");
        }
        beginning=0;
        if(name_start(ch)){
            size_t start=i;
            while(name_char((unsigned char)src[i])){i++;col++;}
            addtok(TK_ID,src+start,i-start,sl,sc,line,col);
            Token *t=&tokens[token_count-1];
            if(reserved(t->text))fail_at("UNSUPPORTED_FEATURE",sl,sc,"reserved C keyword '%s' is outside C Minor",t->text);
            if(is_keyword(t->text))t->kind=TK_OTHER;
            continue;
        }
        if(digit(ch)){
            size_t start=i;
            uint64_t number=0;
            while(digit((unsigned char)src[i])){number=number*10+(src[i]-'0');i++;col++;if(number>2147483647ULL)fail_at("UNSUPPORTED_FEATURE",sl,sc,"integer literal exceeds 2147483647");}
            if((i-start>1 && src[start]=='0') || name_start((unsigned char)src[i])||src[i]=='.')fail_at("UNSUPPORTED_FEATURE",sl,sc,"unsupported integer literal");
            addtok(TK_NUM,src+start,i-start,sl,sc,line,col);continue;
        }
        if(ch=='"'||ch=='\'')fail_at("UNSUPPORTED_FEATURE",line,col,"string and character literals are not supported");
        int bad=bad_operator(src+i);
        if(bad)fail_at("UNSUPPORTED_FEATURE",line,col,"unsupported operator '%.*s'",bad,src+i);
        if(pair_is(src+i,"<=")||pair_is(src+i,">=")||pair_is(src+i,"==")||pair_is(src+i,"!=")||pair_is(src+i,"&&")||pair_is(src+i,"||")){
            addtok(TK_OTHER,src+i,2,line,col,line,col+2);i+=2;col+=2;continue;
        }
        if(strchr("(){};,+-*/%<>!=",ch)){
            addtok(TK_OTHER,src+i,1,line,col,line,col+1);i++;col++;continue;
        }
        if(strchr("[]?:.&|^~",ch))fail_at("UNSUPPORTED_FEATURE",line,col,"unsupported symbol '%c'",ch);
        fail_at("LEXICAL_ERROR",line,col,"unexpected character 0x%02x",ch);
    }
    addtok(TK_END,"",0,line,col,line,col);
}
void dump_tokens(void){
    for(int i=0;i<token_count;i++){
        const Token *t=&tokens[i];
        printf("%s:%d:%d-%d:%d\t%s\t%s\n",source_path,t->line,t->col,t->end_line,t->end_col,
            t->kind==TK_END?"EOF":t->kind==TK_ID?"ID":t->kind==TK_NUM?"NUMBER":t->text,t->text);
    }
}
