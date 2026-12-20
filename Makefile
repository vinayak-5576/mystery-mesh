CC = gcc
# MinGW.org GCC 6.3.0 supports -std=c11 (C17 is C11 + defect reports).
# On GCC 8+ or Clang, you can also pass STD=-std=c17.
STD ?= -std=c11
CFLAGS = $(STD) -Wall -Wextra -Wpedantic -Werror -Isrc/core -Ivendor/cjson -Ivendor/civetweb

# Vendor compilation flags compatible with MinGW.org GCC 6.3.0
CJSON_FLAGS = $(STD) -Wall -Wextra -Ivendor/cjson
CIVET_FLAGS = -std=gnu11 -DNO_SSL -DNO_CGI -D_TIMESPEC_DEFINED -D_WIN32_WINNT=0x0600 -include ctype.h -include limits.h -Ivendor/civetweb
WIN_LIBS = -lws2_32

CORE_SRCS = \
	src/core/case_model.c \
	src/core/case_chime.c \
	src/core/case_loader.c \
	src/core/hash.c \
	src/core/stack.c \
	src/core/expression.c \
	src/core/deduction.c \
	src/core/graph.c \
	src/core/queue.c \
	src/core/bfs.c \
	src/core/dfs.c \
	src/core/dialogue.c \
	src/core/hypothesis.c \
	src/core/stats.c \
	src/core/game.c

WEB_SRCS = \
	src/web/json_response.c \
	src/web/routes.c \
	src/web/server.c

CLI_SRC = src/cli/main.c
TEST_SRC = tests/test_main.c

.PHONY: all build test test-http run server clean

all: build test

build:
	@mkdir -p build
	$(CC) $(CJSON_FLAGS) -c vendor/cjson/cJSON.c -o build/cJSON.o
	$(CC) $(CIVET_FLAGS) -c vendor/civetweb/civetweb.c -o build/civetweb.o
	$(CC) $(CFLAGS) $(CORE_SRCS) $(CLI_SRC) build/cJSON.o -o build/mysterymesh.exe
	$(CC) $(CFLAGS) $(CORE_SRCS) $(TEST_SRC) build/cJSON.o -o build/test_runner.exe
	$(CC) $(CFLAGS) $(CORE_SRCS) $(WEB_SRCS) build/cJSON.o build/civetweb.o $(WIN_LIBS) -o build/mysterymesh_server.exe

test: build
	./build/test_runner.exe

test-http: build
	python tests/test_http_api.py

run: build
	./build/mysterymesh.exe

server: build
	./build/mysterymesh_server.exe

clean:
	@rm -rf build
