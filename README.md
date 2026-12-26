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
  <a href="https://bulba2280.github.io/zime/"><img src="https://img.shields.io/badge/Docs-Website-blue?style=for-the-badge" alt="Docs"></a>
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

Documentation: [English](https://bulba2280.github.io/zime/) |
[Russian](https://bulba2280.github.io/zime/ru.html)
(sources: [English](docs/zime.en.md), [Russian](docs/zime.ru.md)).

<h1 align="center"><em>Structure</em></h1>

```
src/            compiler sources in Zime (parser/AST, lexer, codegen, NG, CLI)
bootstrap/      C seed compiler used only to build build/zime-boot
src/ng/         self-hosted NeiroG and build/CLI front-end sources in Zime
vendor/flib/    C library flib: header and static library
bin/            built zime compiler and zime-ng front-end
examples/       zime examples
std/            standard library written in zime
docs/           static documentation site in English and Russian
editors/vscode/ VS Code extension: highlighting, icon, hints, and checking
assets/         zime logo in SVG and PNG
build/          generated C and built programs
Makefile
build.zime      build configuration for the example
build-windows.sh cross-compile a Zime program to a Windows .exe with MinGW
compile_flags.txt
install.sh      installer script
```

<h1 align="center"><em>Building</em></h1>

```
make
```

<h2 align="center"><em>Build the example from build.zime</em></h2>

```
./bin/zime build
```

<h2 align="center"><em>Build and run</em></h2>

```
./bin/zime run
```

<h2 align="center"><em>Run an arbitrary file</em></h2>

```
./bin/zime run examples/zfetch/main.zime
```

<h2 align="center"><em>Program arguments</em></h2>

Arguments after the file are passed to the program. For an entry configured in
`build.zime`, put arguments after `--`:

```
./bin/zime run main.zime --name zime file.txt
./bin/zime run -- --name zime file.txt
```

`main` can receive `argc` and `argv`:

```
import "std/args"
import "std/io"

fn main(argc: i32, argv: str*) -> i32 {
    local a: Args = args_new(argc, argv)
    local name: str = args_option(&a, "--name", "world")
    io_print("hello, ")
    io_println(name)
    args_free(&a)
    return 0
}
```

<h2 align="center"><em>Check syntax and semantics without building</em></h2>

```
./bin/zime check examples/zfetch/main.zime
```

<h2 align="center"><em>Windows cross-compilation</em></h2>

Zime programs can be cross-compiled on Linux to a native Windows `.exe` with
MinGW-w64. Set `target "windows"` in `build.zime`:

```
sudo apt install mingw-w64
```

```lua
-- build.zime
entry  "main.zime"
out    "build/app"
target "windows"
```

```
./bin/zime build
wine build/app.exe
```

`target "windows"` selects `x86_64-w64-mingw32-gcc`, adds `-static` and
appends `.exe` to `out`. Override `compiler` (or `cc`) to choose another
toolchain, for example `compiler "i686-w64-mingw32-gcc"` for 32-bit Windows.
The standalone helper `./build-windows.sh main.zime app.exe` works without a
`build.zime`. `std/windows.zime` provides Win32 helpers; `std/linux`,
`std/fs` and `vendor/flib` are Linux-only.

<h2 align="center"><em>NeiroG ownership analysis</em></h2>

NeiroG (NG) adds compile-time ownership tracking for C APIs without changing
the generated C runtime. Modes are `off`, `auto` and `strict`; select one with
`ng "auto"` in `build.zime` or `--ng=...` on the command line. A function can
opt out with `@ng("off")`.

`./bin/zime build` scans headers from `build.zime` include paths and
`pkg-config` packages and stores contracts in `ng.contracts`. Rules use forms
`alloc -> free`, `borrows(n)`, `sinks(n)`, `consumes(n)` and
`returns_borrowed`. Cache metadata covers `build.zime` and scanned headers, so
`ng.contracts` refreshes when either changes.

```
./bin/zime ng scan [--build build.zime] [--out ng.contracts]
./bin/zime ng show [--file ng.contracts]
./bin/zime ng verify --file ng.contracts [func ...]
```

`verify` builds small ASan/LSan probes and marks contracts `verified` or
`conflict`. In `strict` mode a conflicting contract is a compile error.
Manual `free`, explicit ownership transfer, `consumes` and `sinks` rules are
handled conservatively.

When the name/signature heuristics do not recognize a declaration, NG falls
back to a small neural classifier (`std/neural.zime`) trained on synthetic C
signatures. Weights live in `std/neural_ng.weights`; predictions are applied
only above a confidence threshold and never override deterministic rules or
`@ng("off")` annotations. `src/ng/neural_train.zime` regenerates the weights.

A runnable ownership example is in `examples/ng/`:

```
cd examples/ng
../../bin/zime build
./build/ng_demo
```

`main.zime` never calls `demo_buf_free`, yet NG discovers the
`demo_buf_new -> demo_buf_free` contract from the header and inserts cleanup
on every exit path. The generated `build/out.c` contains
`__attribute__((cleanup(_ng_demo_buf_free)))`, so both the normal return and
the early error return release the buffer:

```
[lib] demo_buf_new(5, 10)
report: sum = 15
[lib] demo_buf_free(a=5, b=10)
[lib] demo_buf_new(-1, 7)
report: invalid input, leaving early
[lib] demo_buf_free(a=-1, b=7)
```

<h2 align="center"><em>Self-hosted compiler</em></h2>

All compiler sources live in `src/*.zime`: lexer (`lexer.zime`), parser and
AST (`parser.zime`), code generator (`codegen.zime`), NG plan/bridge helpers
(`zng_plan.zime`, `ng_ast_bridge.zime`), path resolution (`paths.zime`), and
the CLI entry point (`main.zime`). `bin/zime-ng` is built from Zime sources in
`src/ng/` (NG scanner, analyzer, verifier, build/CLI front-end and neural
fallback). `bin/zime` handles `__check`, `__ast`, `__transpile` and delegates
`build`, `run`, `check` and `ng` to `bin/zime-ng`.

The C sources in `bootstrap/` are a stage-0 seed used only to build
`build/zime-boot`, which transpiles `src/main.zime` into
`build/zime_main_gen.c`. The final `bin/zime` is compiled exclusively from
that Zime-generated C code, with no C compiler sources linked in. `make`
builds both binaries, and running the self-hosted compiler on its own source
reproduces `build/zime_main_gen.c` byte-for-byte.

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

  * `zime.executablePath`: path to the `zime` compiler (default `zime`, looked up in `PATH` or `./bin/zime` in the project root);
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

The standard library lives in `std/` next to `zime` and is imported the same
way, for example `import "std/io"`. Imports are searched relative to the
importing file, the current directory, then the zime installation directory
(or `ZIME_HOME`).

<h1 align="center"><em>Standard library</em></h1>

  * `std/io`: `io_print`, `io_println`, `io_eprint`, `io_eprintln`, typed
    `io_print_i32` / `io_println_i32` / `io_print_i64` / `io_println_i64` /
    `io_print_f64` / `io_println_f64`, `io_flush`, `io_read_line`,
    `io_read_all`, `io_prompt`, `io_free`;
  * `std/fs`: `fs_exists`, `fs_is_file`, `fs_is_dir`, `fs_size`, `fs_read`,
    `fs_write`, `fs_append`, `fs_copy`, `fs_move`, `fs_remove`,
    `fs_remove_dir`, `fs_mkdir`, `fs_mkdir_p`, `fs_list`, `fs_error`,
    `fs_free`;
  * `std/str`: `str_len`, `str_eq`, `str_clone`, `str_starts_with`,
    `str_ends_with`, `str_contains`, `str_index_of`, `str_slice`, `str_trim`,
    `str_to_i32`, `str_to_i64`, `str_to_f64`, `str_from_i32`, `str_from_i64`,
    `str_from_f64`, `StrBuf` with `strbuf_new`, `strbuf_append`,
    `strbuf_append_len`, `strbuf_append_char`, `strbuf_clear`, `strbuf_str`,
    `strbuf_finish`, `strbuf_free`, `str_free`;
  * `std/math`: `math_abs_i32`, `math_min_i32`, `math_max_i32`,
    `math_clamp_i32`, `math_abs_f64`, `math_min_f64`, `math_max_f64`,
    `math_clamp_f64`, `math_sqrt`, `math_pow`, `math_sin`, `math_cos`,
    `math_tan`, `math_asin`, `math_acos`, `math_atan`, `math_atan2`,
    `math_exp`, `math_log`, `math_log10`, `math_floor`, `math_ceil`,
    `math_round`, `math_fmod`, `math_pi`, `math_e` (`-lm` is added
    automatically);
  * `std/time`: `time_now_s`, `time_now_ms`, `time_monotonic_ms`,
    `time_sleep_ms`, `time_sleep_s`, `time_format`, `time_format_at`,
    `time_format_utc_at`, `time_iso`, `time_date`, `time_free`;
  * `std/args`: `Args` with `args_new`, `args_free`, `args_program`,
    `args_count`, `args_raw`, `args_flag`, `args_option`,
    `args_option_i32`, `args_option_i64`, `args_option_f64`,
    `args_positional_count`, `args_positional`;
  * `std/linux`: environment, system info and signals (`linux_getenv`,
    `linux_setenv`, `linux_unsetenv`, `linux_cwd`, `linux_chdir`,
    `linux_uname`, `linux_pid`, `linux_ppid`, `linux_uid`, `linux_cpu_count`,
    `linux_page_size`, `linux_error`, `linux_kill`, `linux_signal_ignore`,
    `linux_signal_default`, `linux_sigterm` / `linux_sigkill` / ...),
    descriptors and pipes (`linux_open_read`, `linux_open_write`,
    `linux_open_append`, `linux_pipe`, `linux_pipe_close`, `linux_fd_read`,
    `linux_fd_read_all`, `linux_fd_write`, `linux_fd_readable`,
    `linux_dup`, `linux_dup2`, `linux_close`), processes (`linux_fork`,
    `linux_exec`, `linux_execp`, `linux_exec_wait`, `linux_execvp_wait`, `linux_shell`,
    `linux_shell_async`, `linux_wait_pid`, `linux_capture`), and
    `LinuxRun` with `linux_run_free` for capturing stdout, stderr and the
    exit code of a shell command.

<h1 align="center"><em>Features</em></h1>

  * types: `i32`, `i64`, `u32`, `u64`, `u8`, `f32`, `f64`, `str`, `bool`, `usize`, pointers, arrays, structs;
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
