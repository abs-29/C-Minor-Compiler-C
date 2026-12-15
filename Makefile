CC = gcc
CFLAGS = -std=c11 -O0 -Wall -Wextra -Wpedantic
SOURCES = src/main.c src/lexer.c src/parser.c src/semantics.c src/ir.c src/llvm.c

all: cminorcc

cminorcc: $(SOURCES) src/common.h
	$(CC) $(CFLAGS) $(SOURCES) -o cminorcc

webui: src/webui.c
	$(CC) $(CFLAGS) src/webui.c -o webui

ui: cminorcc webui
	@echo "Run ./webui and open http://127.0.0.1:8787"

web-check: ui
	bash tests/web_smoke.sh

check: cminorcc
	bash tests/run_tests.sh

clean:
	rm -f cminorcc webui *.o *.s *.ll

.PHONY: all ui web-check check clean
