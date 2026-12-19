<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/zime-white.svg">
    <img src="assets/zime.svg" alt="zime" width="180">
  </picture>
</p>

<h1 align="center"><em>zime-lang</em></h1>

<h2 align="center"><em>A small compiled language with Lua-like syntax. It transpiles to C and is built with a native compiler.</em></h2>

<p align="center">
  <a href="README.md"><img src="https://img.shields.io/badge/English-2ea44f?style=for-the-badge" alt="English"></a>
  <a href="README.ru.md"><img src="https://img.shields.io/badge/Русский-blue?style=for-the-badge" alt="Русский"></a>
</p>

<p align="center">
  <a href="https://github.com/bulba2280/zime/releases"><img src="https://img.shields.io/badge/Download-Releases-2ea44f?style=for-the-badge" alt="Download"></a>
  <a href="https://github.com/bulba2280/zime#readme"><img src="https://img.shields.io/badge/Docs-README-blue?style=for-the-badge" alt="Docs"></a>
  <a href="https://github.com/bulba2280/zime/blob/main/LICENSE"><img src="https://img.shields.io/badge/License-MIT-yellow?style=for-the-badge" alt="License"></a>
</p>

<h1 align="center"><em>Installation</em></h1>

```
curl -fsSL https://raw.githubusercontent.com/bulba2280/zime/main/install.sh | sh
```

This downloads zime into `~/.local/share/zime` and creates `~/.local/bin/zime`.
After that you can run `.zime` files from any directory:

```
zime run main.zime
```

<h1 align="center"><em>Structure</em></h1>

```
src/            compiler sources (lexer, parser, AST, codegen)
include/        headers of the C library flib
lib/            static library libflib.a
examples/       zime examples
editors/vscode/ VS Code extension: highlighting, icon, hints, and checking
assets/         zime logo in SVG and PNG
build/          generated C and built programs
Makefile
build.zime      build configuration for the example
compile_flags.txt
install.sh      installer script
```

<h1 align="center"><em>Building</em></h1>

```
make
```

<h2 align="center"><em>Build the example from build.zime</em></h2>

```
./zime build
```

<h2 align="center"><em>Build and run</em></h2>

```
./zime run
```

<h2 align="center"><em>Run an arbitrary file</em></h2>

```
./zime run examples/zfetch.zime
```

<h2 align="center"><em>Check syntax and semantics without building</em></h2>

```
./zime check examples/zfetch.zime
```

<h1 align="center"><em>VS Code / VSCodium</em></h1>

The extension lives in `editors/vscode`:

  * TextMate grammar for `.zime` (keywords, types, functions, strings, numbers, comments `//` and `--`, directives `#...`);
  * auto-closing of brackets and quotes, indentation for `then` / `do` / `{ }` blocks;
  * `.zime` file icon for light and dark themes;
  * smart hints: autocompletion of local variables, parameters, functions, structs, fields after `.` / `->`, types, and keywords;
  * hover hints with variable types, field types, function signatures, and descriptions of built-in functions;
  * function signature hint on call;
  * code checking on open/change: syntax via `zime check` and semantic checks (unknown struct fields, wrong number of function arguments).

Extension settings:

  * `zime.executablePath`: path to the `zime` compiler (default `zime`, looked up in `PATH` or `./zime` in the project root);
  * `zime.enableDiagnostics`: enable code checking (default `true`).

Manual installation:

```
# VS Code
mkdir -p ~/.vscode/extensions/zime-lang.zime-0.1.0
cp -r editors/vscode/. ~/.vscode/extensions/zime-lang.zime-0.1.0/

# VSCodium
mkdir -p ~/.vscode-oss/extensions/zime-lang.zime-0.1.0
cp -r editors/vscode/. ~/.vscode-oss/extensions/zime-lang.zime-0.1.0/
```

After restarting the editor (or `Developer: Reload Window`), open a `.zime` file. Highlighting, the icon, hints, and checking will turn on automatically.

<h1 align="center"><em>Example</em></h1>

```
cimport "stdio.h"

fn main() -> i32 {
    local x: i32 = 5;
    local p: i32* = &x;
    *p = *p + 1;
    printf("%d\n", x);
    return 0;
}
```

<h1 align="center"><em>Imports</em></h1>

Split code into files with `import`. The path is resolved relative to the
importing file, and the `.zime` extension can be omitted:

```
import "utils.zime"
```

All top-level declarations from the imported file become available in the
current file. Each file is imported once, so duplicate and circular imports
are safe.

<h1 align="center"><em>Features</em></h1>

  * types: `i32`, `u8`, `f32`, `f64`, `str`, `bool`, pointers, arrays, structs;
  * operators: arithmetic, bitwise, comparisons, `&&`/`||`, ternary `?:`, compound assignment, `++`/`--`;
  * loops `for` (`to` inclusive, `until` exclusive, `step`), `while`;
  * branching `if / elseif / else`;
  * blocks with both `end` and `{ }`;
  * `struct`, `type`, `declare`, forward declarations;
  * `import` for other `.zime` files;
  * `#line` and comments `//`, `--`;
  * diagnostics with file, line, column, and a pointer to the error location.

<h1 align="center"><em>Cleaning</em></h1>

```
make clean
```
