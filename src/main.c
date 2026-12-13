#define _POSIX_C_SOURCE 200809L
#include "common.h"
#include <errno.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <limits.h>

static void usage(void){
    puts("C Minor compiler (implementation: C11)\n"
         "Usage: ./cminorcc [OPTIONS] INPUT.cm [-o OUTPUT]\n"
         "       ./cminorcc --help | --version | --capabilities\n\n"
         "  --check              Lex, parse and check semantics\n"
         "  --dump-tokens        Print tokens\n"
         "  --dump-ast           Print syntax tree\n"
         "  --dump-symbols       Print resolved symbols\n"
         "  --dump-ir            Print independent student IR\n"
         "  --emit-backend-ir    Write LLVM IR (.ll) instead of assembly\n"
         "  --backend=llvm       Select LLVM llc backend (only supported backend)\n"
         "  -o PATH              Output path for .s/.ll\n"
         "  --capabilities       Report compiler language and backend\n"
         "  --version            Show compiler version\n"
         "Exit status: 0 success, 1 source/backend failure, 2 incorrect command.");
}
static void command_error(const char *message){fprintf(stderr,"error [COMMAND_ERROR]: %s\n",message);exit(2);}
static int endswith(const char *s,const char *extension){size_t n=strlen(s),m=strlen(extension);return n>=m && !strcmp(s+n-m,extension);}
static char *replace_extension(const char *path,const char *ext){
    size_t n=strlen(path),m=strlen(ext);char *out=newmem(n+m+5);strcpy(out,path);
    char *dot=strrchr(out,'.');if(dot)strcpy(dot,ext);else strcat(out,ext);return out;
}
static char *read_source(const char *filename){
    FILE *f=fopen(filename,"rb");if(!f)fail_at("IO_ERROR",1,1,"cannot open input: %s",strerror(errno));
    if(fseek(f,0,SEEK_END)!=0){fclose(f);fail_at("IO_ERROR",1,1,"cannot seek input file");}
    long size=ftell(f);if(size<0||size>MAX_SOURCE){fclose(f);fail_at("LIMIT_ERROR",1,1,"file exceeds maximum source size");}
    rewind(f);char *contents=newmem((size_t)size+1);
    if(fread(contents,1,(size_t)size,f)!=(size_t)size){fclose(f);fail_at("IO_ERROR",1,1,"cannot read input file");}
    fclose(f);
    if(memchr(contents,0,(size_t)size))fail_at("LEXICAL_ERROR",1,1,"NUL byte is not allowed in source");
    return contents;
}
static void create_temp(const char *destination,char *buf,size_t max){
    const char *slash=strrchr(destination,'/');
    if(slash){size_t n=(size_t)(slash-destination);if(n+28>=max)fail_at("IO_ERROR",1,1,"output path too long");memcpy(buf,destination,n);buf[n]='\0';}
    else {if(max<30)exit(1);strcpy(buf,".");}
    strcat(buf,"/.cminor_XXXXXX");
}
static FILE *temporary_file(const char *destination,char *path,size_t n){
    create_temp(destination,path,n);int fd=mkstemp(path);
    if(fd<0)fail_at("IO_ERROR",1,1,"cannot create temporary output in destination folder: %s",strerror(errno));
    FILE *f=fdopen(fd,"w");if(!f){close(fd);unlink(path);fail_at("IO_ERROR",1,1,"cannot open temporary output");}
    return f;
}
static void write_atomic_ir(const char *dest){
    char temporary_path[4096];FILE *f=temporary_file(dest,temporary_path,sizeof(temporary_path));
    write_llvm(f);
    if(fclose(f)!=0){unlink(temporary_path);fail_at("IO_ERROR",1,1,"writing LLVM IR failed");}
    if(rename(temporary_path,dest)!=0){int error=errno;unlink(temporary_path);fail_at("IO_ERROR",1,1,"cannot replace output: %s",strerror(error));}
}
static int run_llc(const char *source,const char *output){
    pid_t pid=fork();
    if(pid<0)return -1;
    if(pid==0){
        char *const argv[]={"llc","-O0","-mtriple=x86_64-pc-linux-gnu","-filetype=asm",(char *)source,"-o",(char *)output,NULL};
        execvp("llc",argv);
        fprintf(stderr,"error [BACKEND_ERROR]: unable to start LLVM llc: %s\n",strerror(errno));
        _exit(127);
    }
    int status=0;
    if(waitpid(pid,&status,0)<0)return -1;
    return WIFEXITED(status)?WEXITSTATUS(status):-1;
}
static void make_assembly(const char *dest){
    char irfile[4096],asmfile[4096];
    FILE *ir=temporary_file(dest,irfile,sizeof(irfile));
    write_llvm(ir);
    if(fclose(ir)!=0){unlink(irfile);fail_at("IO_ERROR",1,1,"could not write backend IR");}
    FILE *asmout=temporary_file(dest,asmfile,sizeof(asmfile));fclose(asmout);
    int exitcode=run_llc(irfile,asmfile);
    if(exitcode!=0){unlink(irfile);unlink(asmfile);fail_at("BACKEND_ERROR",1,1,"tool llc failed. command: llc -O0 -mtriple=x86_64-pc-linux-gnu -filetype=asm %s -o %s (exit status %d); check LLVM installation",irfile,asmfile,exitcode);}
    if(rename(asmfile,dest)!=0){int error=errno;unlink(irfile);unlink(asmfile);fail_at("IO_ERROR",1,1,"cannot save assembly file: %s",strerror(error));}
    unlink(irfile);
}
static int tool_exists(const char *name){
    const char *p=getenv("PATH");if(!p)return 0;char *path=copystr(p),*save=NULL;
    for(char *dir=strtok_r(path,":",&save);dir;dir=strtok_r(NULL,":",&save)){
        char file[2048];if(snprintf(file,sizeof(file),"%s/%s",dir,name)>=(int)sizeof(file))continue;
        if(access(file,X_OK)==0){free(path);return 1;}
    }
    free(path);return 0;
}
static void capabilities(void){
    printf("C Minor Compiler %s\nImplementation language: ISO C11\n",VERSION);
    printf("Course profile: SRS v1.0 (2026-10-09)\nTarget: Linux x86-64 ELF, System V AMD64 ABI\n");
    printf("Backend: LLVM llc only; installed: %s\n",tool_exists("llc")?"yes":"no");
    if(tool_exists("llc")){
        pid_t pid=fork();if(pid==0){char *const a[]={"llc","--version",NULL};execvp("llc",a);_exit(127);}
        else if(pid>0){int st;waitpid(pid,&st,0);}
    }
    puts("Types: signed 32-bit int; void function returns\n"
         "Forms: prototypes, definitions, up to 6 parameters, recursion, locals, nested scopes\n"
         "Statements: if/else, while, for, break, continue, return, blocks, expressions\n"
         "Operators: + - * / % < <= > >= == != ! && || =\n"
         "Excluded: global variables, arrays, pointers, floats, strings, ++, printf\n"
         "Preprocessing: completely disabled, including source line splicing\n"
         "Limits: 1MB input, 100000 tokens, 2048 chars/line, 16 nested blocks\n"
         "Optional language extensions: none");
}
int main(int argc,char **argv){
    const char *source=NULL,*output=NULL,*mode=NULL;
    int info=0;
    for(int i=1;i<argc;i++){
        char *a=argv[i];
        if(!strcmp(a,"-o")){if(output||i+1==argc)command_error("-o requires one path");output=argv[++i];}
        else if(!strcmp(a,"--backend=llvm")){}
        else if(!strcmp(a,"--backend")){if(i+1==argc||strcmp(argv[++i],"llvm"))command_error("only --backend=llvm is implemented");}
        else if(!strncmp(a,"--backend=",10))command_error("only LLVM is implemented");
        else if(!strcmp(a,"--help")){info=1;}
        else if(!strcmp(a,"--version")){info=2;}
        else if(!strcmp(a,"--capabilities")){info=3;}
        else if(!strcmp(a,"--check")||!strcmp(a,"--dump-tokens")||!strcmp(a,"--dump-ast")||!strcmp(a,"--dump-symbols")||!strcmp(a,"--dump-ir")||!strcmp(a,"--emit-backend-ir")){
            if(mode)command_error("only one stage mode can be specified");
            mode=a;
        }
        else if(a[0]=='-')command_error("unknown option; run --help");
        else if(source)command_error("exactly one input file is accepted");
        else source=a;
    }
    if(info){if(source||output||mode)command_error("information options cannot be mixed with file actions");
        if(info==1)usage();else if(info==2)printf("cminorcc %s\n",VERSION);else capabilities();return 0;}
    if(!source)command_error("provide exactly one .cm or .c source file");
    if(output && mode && strcmp(mode,"--emit-backend-ir"))command_error("-o can be used only with normal compilation or --emit-backend-ir");
    source_path=source;
    if(!endswith(source,".cm")&&!endswith(source,".c"))fail_at("IO_ERROR",1,1,"input file must end in .cm or .c");
    char *text=read_source(source);
    lex_source(text);
    if(mode&&!strcmp(mode,"--dump-tokens")){dump_tokens();return 0;}
    parse_source();
    if(mode&&!strcmp(mode,"--dump-ast")){dump_ast();return 0;}
    analyze_program();
    if(mode&&!strcmp(mode,"--check")){puts("Source checks passed");return 0;}
    if(mode&&!strcmp(mode,"--dump-symbols")){dump_symbols();return 0;}
    build_ir();
    if(mode&&!strcmp(mode,"--dump-ir")){dump_ir();return 0;}
    if(mode&&!strcmp(mode,"--emit-backend-ir")){
        if(output)write_atomic_ir(output);else write_llvm(stdout);
        return 0;
    }
    char *defaultname=replace_extension(source,".s");
    make_assembly(output?output:defaultname);
    printf("Assembly written to %s\n",output?output:defaultname);
    return 0;
}
