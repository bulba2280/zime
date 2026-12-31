CC     = gcc
AR     = ar
CSTD  := $(shell printf 'int main(void){return 0;}\n' | $(CC) -std=c23 -x c - -o /dev/null >/dev/null 2>&1 && echo c23 || echo c2x)
CFLAGS = -std=$(CSTD) -Wall -Wextra -O2 -Ivendor/flib/include -Isrc
LIB    = vendor/flib/lib/libflib.a
FLIB_SRC = $(wildcard vendor/flib/src/*.c)
FLIB_OBJ = $(patsubst vendor/flib/src/%.c,build/flib/%.o,$(FLIB_SRC))
OUT    = bin/zime
NG_OUT = bin/zime-ng
PKG_OUT = bin/zime-pkg

.PHONY: all clean docs

# C bootstrap seed: only used to compile the Zime compiler to C.
# The final bin/zime is built exclusively from Zime sources in src/.
BOOT_SRC = bootstrap/main.c bootstrap/parser.c bootstrap/ast.c \
           bootstrap/codegen.c bootstrap/paths.c bootstrap/ng_plan.c \
           bootstrap/ng_ast_bridge.c bootstrap/lexer.c bootstrap/fs_compat.c
BOOT     = build/zime-boot

ZIME_SRC = src/main.zime src/parser.zime src/codegen.zime src/lexer.zime \
           src/paths.zime src/zng_plan.zime src/ng_ast_bridge.zime
ZMAIN_GEN = build/zime_main_gen.c

NG_ZIME_SRC = std/neural.zime src/ng/util.zime src/ng/config.zime \
              src/ng/neural_ng.zime src/ng/driver.zime \
              src/ng/contracts.zime src/ng/ast.zime src/ng/analyze.zime \
              src/ng/scan.zime src/ng/verify.zime src/ng/main.zime \
              src/ng/project.zime src/ng/update.zime src/ng/build.zime
PKG_ZIME_SRC = src/pkg.zime src/ng/config.zime src/ng/util.zime

all: $(LIB) $(OUT) $(NG_OUT) $(PKG_OUT)

build/flib/%.o: vendor/flib/src/%.c vendor/flib/include/flib.h vendor/flib/src/internal.h
	@mkdir -p build/flib
	$(CC) -std=c11 -O2 -fPIC -Ivendor/flib/include -Ivendor/flib/src -c $< -o $@

$(LIB): $(FLIB_OBJ)
	@mkdir -p vendor/flib/lib
	$(AR) rcs $@ $^

$(BOOT): $(BOOT_SRC) $(LIB)
	@mkdir -p build
	$(CC) -std=$(CSTD) -Wall -Wextra -O2 -Ivendor/flib/include -Ibootstrap $(BOOT_SRC) -o $(BOOT)

$(ZMAIN_GEN): $(BOOT) $(ZIME_SRC)
	$(BOOT) __transpile src/main.zime $(ZMAIN_GEN)

$(OUT): $(ZMAIN_GEN)
	@mkdir -p bin
	$(CC) -std=$(CSTD) -Wall -Wextra -O2 $(ZMAIN_GEN) -o $(OUT)

$(NG_OUT): $(OUT) $(NG_ZIME_SRC)
	@mkdir -p bin src/ng/build
	./bin/zime __transpile src/ng/main.zime src/ng/build/out.c
	$(CC) -std=$(CSTD) src/ng/build/out.c -lm -o $(NG_OUT)

$(PKG_OUT): $(OUT) $(PKG_ZIME_SRC)
	@mkdir -p bin build
	./bin/zime __transpile src/pkg.zime build/zime_pkg_gen.c
	$(CC) -std=$(CSTD) build/zime_pkg_gen.c -lm -o $(PKG_OUT)

clean:
	rm -rf build src/ng/build

docs:
	python3 docs/build_site.py
