CC     = gcc
CFLAGS = -std=c23 -Wall -Wextra -O2 -Ivendor/flib/include -Isrc
SRC    = src/main.c src/lexer.c src/parser.c src/ast.c src/codegen.c src/build_cfg.c src/paths.c
LIB    = vendor/flib/lib/libflib.a
OUT    = bin/zime

all: $(OUT)

$(OUT): $(SRC) $(LIB)
	@mkdir -p bin
	$(CC) $(CFLAGS) $(SRC) $(LIB) -o $(OUT)

clean:
	rm -rf build
