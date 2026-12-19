CC     = gcc
CFLAGS = -std=c23 -Wall -Wextra -O2 -Iinclude -Isrc
SRC    = src/main.c src/lexer.c src/parser.c src/ast.c src/codegen.c src/build_cfg.c
LIB    = lib/libflib.a
OUT    = zime

all: $(OUT)

$(OUT): $(SRC) $(LIB)
	$(CC) $(CFLAGS) $(SRC) $(LIB) -o $(OUT)

clean:
	rm -f $(OUT) build/out.c build/zfetch build/zime_out
