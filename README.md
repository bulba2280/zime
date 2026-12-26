<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/zime-white.svg">
    <img src="assets/zime.svg" alt="zime" width="180">
  </picture>
</p>

<h1 align="center"><em>zime-lang</em></h1>

<h2 align="center"><em>Compiler, toolchain and standard library sources.</em></h2>

<p align="center">
  <a href="README.md"><img src="https://img.shields.io/badge/English-2ea44f?style=for-the-badge" alt="English"></a>
  <a href="README.ru.md"><img src="https://img.shields.io/badge/Русский-blue?style=for-the-badge" alt="Русский"></a>
</p>

<p align="center">
  <a href="https://bulba2280.github.io/zime/"><img src="https://img.shields.io/badge/Docs-Website-blue?style=for-the-badge" alt="Docs"></a>
  <a href="https://github.com/bulba2280/zime/blob/main/LICENSE"><img src="https://img.shields.io/badge/License-MIT-yellow?style=for-the-badge" alt="License"></a>
</p>

Zime is a small compiled language with Lua-like syntax. Source code is
transpiled to C23 and built with the system compiler. The language has no
garbage collector, virtual machine or global variables.

User documentation, installation instructions and all examples live on the
documentation site: [English](https://bulba2280.github.io/zime/) |
[Russian](https://bulba2280.github.io/zime/ru.html). This repository is for
compiler and toolchain development.

## Requirements

- `gcc` with `-std=c23` support, `make`, `sh`
- MinGW-w64 for Windows cross-compilation (`x86_64-w64-mingw32-gcc` or
  `ZIME_MINGW_CC`)
- Python 3 for building the documentation site
- `vendor/flib/lib/libflib.a` is already present in the repository

## Build

```bash
make
./bin/zime check src/main.zime
```

`make` builds `bin/zime` and `bin/zime-ng`. `make clean` removes `build/` and
`src/ng/build/`.

Self-hosting check:

```bash
make
./bin/zime __transpile src/main.zime build/self.c
diff build/zime_main_gen.c build/self.c
```

Documentation site:

```bash
make docs
```

## Layout

```text
src/                  compiler core in Zime
  lexer.zime          lexer
  parser.zime         parser, AST, module imports
  codegen.zime        C23 code generation, cleanup attributes
  paths.zime          ZIME_HOME and path resolution
  zng_plan.zime       NG plan for codegen
  ng_ast_bridge.zime  AST serialisation to S-expressions
  main.zime           CLI: __check, __ast, __transpile, NG delegation

src/ng/               self-hosted build and NeiroG front end
  main.zime           build/run/check/ng CLI
  driver.zime         project build and compiler invocation
  config.zime         build.zime parser and compiler command
  scan.zime           header scanning and contract heuristics
  contracts.zime      ng.contracts format
  analyze.zime        AST analysis and cleanup plan
  verify.zime         ASan/LSan probes (ng verify)
  ast.zime            S-expression AST parser
  neural_ng.zime      neural prediction fallback
  neural_train.zime   weight training
  util.zime           string and file helpers
  build.zime          build configuration for bin/zime-ng

bootstrap/            C seed compiler used only for stage 0
std/                  standard library in Zime
vendor/flib/          C library flib: header and static archive
editors/vscode/       VS Code extension
docs/                 documentation site sources and generated files
assets/               Zime logo in SVG and PNG
bin/                  built zime and zime-ng binaries
build/                generated C and build artifacts
Makefile
build-windows.sh      standalone Windows cross-build helper
compile_flags.txt
install.sh            source installer
```

## Compiler

`bin/zime` handles `__check`, `__ast` and `__transpile` and delegates `build`,
`run`, `check` and `ng` to `bin/zime-ng`.

Build pipeline:

1. `src/lexer.zime` splits source into tokens.
2. `src/parser.zime` builds the AST and expands `import`.
3. When NeiroG is enabled, `bin/zime-ng` runs `zime __ast`, scans headers,
   analyses the AST and writes `build/ng/plan.txt`.
4. `src/codegen.zime` generates `build/out.c` and applies the NG plan.
5. The selected C compiler builds `build/out.c` and project sources into the
   output binary.

Bootstrap pipeline:

1. `build/zime-boot` is built from `bootstrap/*.c`.
2. `build/zime-boot __transpile src/main.zime build/zime_main_gen.c`.
3. `bin/zime` is built from `build/zime_main_gen.c`.
4. `bin/zime` transpiles `src/ng/main.zime` into `src/ng/build/out.c`, which
   builds `bin/zime-ng`.

## NeiroG

NeiroG (NG) is an ownership analysis and cleanup insertion stage for C APIs.
Modes are `off`, `auto` and `strict`; contracts are cached in `ng.contracts`.
The scanner, analyzer, verifier and build integration live in `src/ng/`.

When name and signature heuristics are not conclusive, NG uses a small neural
classifier from `std/neural.zime` with weights in `std/neural_ng.weights`.
Retrain the weights with `src/ng/neural_train.zime`.

## Windows cross-compilation

```bash
sudo apt install mingw-w64
./build-windows.sh main.zime app.exe
./build-windows.sh main.zime app.exe -lws2_32
```

The script uses `x86_64-w64-mingw32-gcc` by default; override it with
`ZIME_MINGW_CC`. Set `target "windows"` in `build.zime` to build through
`bin/zime` instead.

## Documentation site

Sources are `docs/zime.en.md` and `docs/zime.ru.md`. `docs/build_site.py`
generates `docs/index.html`, `docs/ru.html` and their static assets. Examples
and user documentation are kept on the site. Pushes to `main` touching
`docs/` deploy the site with `.github/workflows/pages.yml`.

## Editor support

`editors/vscode/` contains the VS Code and VSCodium extension with syntax
highlighting, snippets, completion, hover hints and diagnostics.

## License

MIT. See [LICENSE](LICENSE).
