CC = gcc
CFLAGS = -std=c11 -O0 -Wall -Wextra -Wpedantic
SOURCES = src/main.c src/lexer.c src/parser.c src/semantics.c src/ir.c src/llvm.c

all: cminorcc

cminorcc: $(SOURCES) src/common.h
	$(CC) $(CFLAGS) $(SOURCES) -o cminorcc

check: cminorcc
	bash tests/run_tests.sh

clean:
	rm -f cminorcc *.o *.s *.ll

.PHONY: all check clean
