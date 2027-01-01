# Zime

**Languages:** English | [Русский](zime.ru.md)

Zime is a compiled programming language with a Go-like syntax and C23
semantics. Source code is transpiled to C and built with the system compiler
(`gcc`, MinGW, Android NDK clang). There is no garbage collector, virtual
machine, or global variables. NeiroG (NG) is the built-in ownership analyser:
it adds compile-time cleanup for C resources, understands the bundled standard
library, and can reject double releases in strict mode.

## Installation

### Install script

```bash
curl -fsSL https://raw.githubusercontent.com/bulba2280/zime/main/install.sh | sh
```

The installer is release-aware and fully written in English with coloured
status output. It:

1. detects the OS and CPU architecture;
2. resolves the latest GitHub release and downloads the matching asset
   (`zime-<version>-linux-<arch>.tar.gz`) when one exists;
3. falls back to the tagged source archive, builds it with `make` and
   `gcc`/`clang`, or uses the `main` branch when no release is available;
4. installs to `~/.local/share/zime`, or `$PREFIX/opt/zime` on Termux and
   Android, and links `zime`, `zime-ng` and `zime-pkg` into `~/.local/bin`
   (or `$PREFIX/bin`).

When stdout is a terminal, the installer can display `assets/zime.png` using
the kitty graphics protocol, iTerm2/WezTerm inline images, or `chafa`, `viu`
and `img2sixly` when available. Set `NO_COLOR=1` or `ZIME_NO_IMAGE=1` to
disable colour or the image.

```bash
export PATH="$HOME/.local/bin:$PATH"
zime run main.zime
```

Installer environment variables: `ZIME_VERSION` (release tag, default
`latest`), `ZIME_INSTALL_DIR`, `ZIME_BIN_DIR`, `ZIME_SOURCE_ONLY=1` to skip
binary release assets, and `ZIME_REPO` to use a fork. Release assets are built
by `.github/workflows/release.yml` when a `v*` tag is pushed. On Windows,
run the installer from MSYS2, Git Bash or WSL and let it build from source;
native Windows compilation of the compiler is not provided yet.

### Building from source

Requirements: `gcc` with `-std=c23` support, `make`, `sh`. The vendored flib
sources in `vendor/flib/src` are compiled by `make` for the current CPU
architecture; `vendor/flib/lib/libflib.a` is refreshed automatically. Set
`AR` if the archive tool is not `ar`.

```bash
make
./bin/zime check src/main.zime
```

`make` builds `bin/zime`, `bin/zime-ng` and `bin/zime-pkg`. To clean
generated files:

```bash
make clean
```

### Updating Zime

`zime update` replaces the installed compiler, standard library, vendored
files, documentation and assets with a GitHub release for the current Linux
architecture (`x86_64` or `aarch64`). It downloads the release archive,
verifies its `SHA256SUMS` entry, stages the new files and swaps them into the
install directory (`ZIME_HOME` when set).

```bash
zime update --check          # report whether a newer release exists
zime update                  # install the latest release
zime update --version v0.7.0 # install a specific release tag
zime update --force          # reinstall or downgrade the selected version
zime update --repo owner/repo
```

`--check` only prints the result, `--force` allows reinstalling the same
version or installing an older one, and `--repo` (or `ZIME_REPO`) selects a
fork. Existing `zime` and `zime-pkg` symlinks keep pointing at the same install
directory. On other platforms or unsupported architectures, rerun `install.sh`
or build from source.

`make clean` removes only the generated directories `build/` and
`src/ng/build/`.

## Command line

| Command | Purpose |
| :--- | :--- |
| `zime run [options] [file.zime] [args...]` | build and run |
| `zime build [options] [file.zime]` | build only |
| `zime check [file.zime]` | check syntax and semantics without building |
| `zime init [--force] [dir]` | create `main.zime` and `build.zime` |
| `zime install [--force] [--name name] <path-or-url>` | legacy: add a dependency under `vendor/` |
| `zime update [--check] [--force] [--version tag] [--repo owner/repo]` | update the compiler and standard library from a GitHub release |
| `zime pkg <command>` | package manager: `init`, `add`, `remove`, `install`, `update`, `list`, `search`, `publish` |
| `zime version` | print the compiler version |
| `zime ng scan\|show\|verify` | manage NeiroG contracts |
| `zime __check <file\|->` | internal check; `-` reads stdin |
| `zime __ast <source> <out.sexpr>` | serialise the AST |
| `zime __transpile <source> <out.c> [--plan file] [--strict]` | transpile only |

With no file argument, `build`, `run`, and `check` read `build.zime` in the
current directory. `--ng=off|auto|strict` overrides the `ng` value from
`build.zime` for one invocation.

```bash
zime run main.zime
zime build
zime run
zime check -
```

Arguments for the program follow the source file name. When running from
`build.zime`, separate them with `--`:

```bash
zime run greet.zime --name zime file.txt
zime run -- --name zime file.txt
```

Minimal program:

```zime
package main

import "std/io"

func main() i32 {
    io_println("hello, world")
    return 0
}
```

`main` returns an `i32` exit status; `return 0` means success. `main` may accept
`argc i32, argv *str`.

## Language

### Comments and literals

Comments are `//` to end of line and `/* ... */` for block comments.

```zime
var dec i32 = 42
var hex i32 = 0xFF
var bin i32 = 0b1010
var oct i32 = 0755
var flt f64 = 1.5e-3
var chr char = '\n'
var text str = "hello\tworld\n"
```

* Integers: decimal with suffixes `u`, `U`, `l`, `L`; hexadecimal with `0x`;
  binary with `0b`; octal with a leading `0`.
* Floats: `3.14`, `.5`, `1e-5`, suffix `f`.
* Strings and characters: C escapes (`\n`, `\t`, `\\`, `\"`, `\0`, `\xNN`).
* Keywords: `package import func var if else for range return break continue
  type struct nil true false`. `c` in `import c "header.h"` is contextual.
* Literals `nil`, `true`, and `false` have their usual meanings; `nil` is
  emitted as `nullptr`.

### Types

| Zime | C23 | Notes |
| :--- | :--- | :--- |
| `i32`, `i64` | `int32_t`, `int64_t` | signed integers |
| `u32`, `u64`, `u8` | `uint32_t`, `uint64_t`, `uint8_t` | unsigned integers, byte |
| `f32`, `f64` | `float`, `double` | floating point |
| `char` | `char` | character/byte |
| `bool` | `bool` | `true`, `false` |
| `str` | `const char*` | immutable NUL-terminated string |
| `usize` | `size_t` | size in bytes |
| `void` | `void` | no value |

Types use Go-like order in Zime source:

* A pointer is written with a leading star: `*i32`, `*char`, `*void`, `*str`,
  `*Node`, `**char`. The C generator emits trailing stars (`i32*`, `char*`).
* An array is written with its length before the element type:
  `[10]i32`, `[64]char`, `[2]*Node`, `[2][3]i32`. The C generator emits C
  array order (`i32 name[10]`, `Node* name[2]`, `i32 name[2][3]`).
* Array sizes must be constant expressions; bounds are not checked.
* The null pointer is `nil` (generated as `nullptr`).

### Declarations and scope

```zime
var x i32 = 10        // type and initializer
var y = 20            // type inferred
var buf [64]char      // uninitialised array
var p *Node = nil     // pointer
var v Vec2            // struct
z := x + y            // short declaration, type inferred
```

`var` declares a variable. Without a type, an initializer is required. `:=`
is a short form that declares a variable and infers its type from the
initializer. Arrays cannot be initialised with a value list; assign elements
by index. There are no globals: state is passed through structs and pointers.
A local lives until the end of its `{ ... }` block.

### Operators

* Arithmetic: `+`, `-`, `*`, `/`, `%`, unary `+` and `-`.
* Comparison: `<`, `<=`, `>`, `>=`, `==`, `!=`.
* Logical: `&&`, `||`, `!`, with short-circuit evaluation.
* Bitwise: `&`, `|`, `^`, `~`, `<<`, `>>`.
* Assignment: `=`, `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`,
  `>>=`, plus prefix and postfix `++`/`--`.
* Casts: `(i32)x`, `(*void)p`, `(str)buf`.
* Address and dereference: `&x`, `*p`.

Operator precedence, highest first:

| Precedence | Operators | Associativity |
| :--- | :--- | :--- |
| 1 | `()`, `[]`, `.`, postfix `++`, `--` | left to right |
| 2 | `!`, `~`, unary `+`, `-`, `&`, `*`, prefix `++`/`--`, `(type)` | right to left |
| 3 | `*`, `/`, `%` | left to right |
| 4 | `+`, `-` | left to right |
| 5 | `<<`, `>>` | left to right |
| 6 | `<`, `<=`, `>`, `>=` | left to right |
| 7 | `==`, `!=` | left to right |
| 8 | `&` | left to right |
| 9 | `^` | left to right |
| 10 | `\|` | left to right |
| 11 | `&&` | left to right |
| 12 | `\|\|` | left to right |
| 13 | `=` and compound assignments | right to left |

There is no conditional operator; use `if`/`else`. Integer division truncates
the fractional part. For `f64`, use `math_fmod` from `std/math` for the
remainder.

### Control flow

Blocks use braces only. Newlines or semicolons separate statements.

```zime
if x < 0 {
    io_println("negative")
} else if x == 0 {
    io_println("zero")
} else {
    io_println("positive")
}

for i := 0; i < 10; i++ {
    // 0..9
}

for x > 0 {
    x--
}
```

The three loop forms are:

* `for i := range n { ... }` counts `0, 1, ..., n-1`. The loop variable is an
  `i32`; `n` is the upper bound checked before each iteration.
* `for init; condition; post { ... }` is the general C-style loop. `init` may
  be a `var` declaration, a `:=` declaration, an expression, or empty;
  `condition` and `post` may be empty.
* `for condition { ... }` is a while-style loop. `for { ... }` loops forever.

`break` exits the loop, `continue` advances to the next iteration. There is no
`switch` or `goto`; use `if`/`else if` or early `return`.

### Function literals

Anonymous functions use `func` with a block body:

```zime
import "std/io"

func main() i32 {
    var square = func(x i32) i32 {
        return x * x
    }
    io_println_i32(square(7))
    return 0
}
```

The return type may be omitted for a `void` function literal. Function
literals are emitted as static C functions and do not capture local
variables. Declare them with `var` or `:=` so the C type is inferred; Zime
does not have a declarable function-pointer type.

### Functions

```zime
func clamp_i32(x i32, lo i32, hi i32) i32 {
    if x < lo {
        return lo
    }
    if x > hi {
        return hi
    }
    return x
}
```

Without a return type a function returns `void`. Every parameter has a type.
Functions may be defined in any order: the compiler emits prototypes
automatically, so no forward declarations are needed.

Arguments are passed by value. To modify a caller's variable, pass its address:

```zime
import "std/io"

func swap(a *i32, b *i32) {
    var tmp i32 = *a
    *a = *b
    *b = tmp
}

func main() i32 {
    var x i32 = 1
    var y i32 = 2
    swap(&x, &y)
    io_println_i32(x)
    io_println_i32(y)
    return 0
}
```

### Modules and imports

`import "path"` includes another `.zime` file; the extension may be omitted.
All top-level declarations of the imported file become available in the
current file (imports share one flat namespace). Each file is imported once,
so repeated and circular imports are safe.

Search order:

1. directory of the importing file;
2. current working directory;
3. `vendor/` and the project's `vendor/` directory;
4. Zime installation directory (`ZIME_HOME` or the directory next to
   `bin/zime`) and its `vendor/`.

A grouped import block is also accepted:

```zime
import (
    "std/io"
    "std/str"
)
```

`examples/import/math.zime`:

```zime
func add(a i32, b i32) i32 {
    return a + b
}
```

`examples/import/main.zime`:

```zime
import "math"
import c "stdio.h"

func main() i32 {
    printf("%d\n", add(2, 3))
    return 0
}
```

`import c "header.h"` includes a C header (`#include <...>`) and exposes its
declarations. See "C interoperability".

### Pointers and arrays

`&` takes an address; `*` dereferences a pointer. In expressions, an array name
decays to a pointer to its first element; `a[i]` is equivalent to
`*(a + i)`.

```zime
var x i32 = 5
var p *i32 = &x
*p = *p + 1

var nums [4]i32
nums[0] = 10

func sum(a *i32, n i32) i32 {
    var s i32 = 0
    for i := 0; i < n; i++ {
        s += *(a + i)
    }
    return s
}

// call: sum(&nums[0], 4)
```

Pointer arithmetic steps by elements of the pointed-to type; pointer
difference is measured in elements. Pass arrays as `&a[0]`. A declaration such
as `[2][3]i32` is a two-dimensional array; for matrices it is often simpler to
keep an `*i32` and index as `i * cols + j`.

### Dynamic memory

C functions from `stdlib.h` are available (`malloc`, `calloc`, `realloc`,
`free`, `memset`). `sizeof` is called like a function: `sizeof(Node)`,
`sizeof(i32)`.

```zime
import c "stdlib.h"

func alloc_ints(n usize) *i32 {
    var a *i32 = (*i32)malloc(n * sizeof(i32))
    if a == nil {
        return nil
    }
    for i := 0; i < (i32)n; i++ {
        a[i] = 0
    }
    return a
}
```

Rules:

* check for `nil` after `malloc`/`calloc`/`realloc`;
* every successful `malloc` gets exactly one `free`;
* if `realloc` returns `nil`, the old pointer still has to be freed;
* never return a pointer to a local array;
* never free the same pointer twice.

`str` is `const char*`, so an explicit cast is needed for `free`:
`free((*void)s)`.

Standard library functions return heap-allocated strings. Release them with
the paired function:

| Source | Release |
| :--- | :--- |
| `io_read_line`, `io_read_all`, `io_prompt` | `io_free` |
| `fs_read`, `fs_list` | `fs_free` |
| `str_clone`, `str_slice`, `str_trim`, `str_from_*` | `str_free` |
| `time_format*`, `time_iso`, `time_date` | `time_free` |
| `linux_cwd`, `linux_fd_read`, `linux_fd_read_all` | `linux_free` |
| `LinuxUname` fields from `linux_uname` | `linux_uname_free` |
| `linux_capture` result | `linux_run_free` |
| `win_cwd`, `win_error`, `win_fd_read`, `win_fd_read_all` | `win_free` |
| `WinUname` fields from `win_uname` | `win_uname_free` |
| `win_capture` result | `win_run_free` |
| `strbuf_new` | `strbuf_free` or `strbuf_finish` + `str_free` |

All `*_free` functions safely accept `nil`. Pointers returned by `getenv`
(`linux_getenv`, `win_getenv`), `linux_error`, and `fs_error` are owned by the
library and must not be freed.

### Structs and methods

```zime
type Vec2 struct {
    x f32
    y f32
}

func (v *Vec2) scale(k f32) {
    v.x *= k
    v.y *= k
}

func (v Vec2) sum() f32 {
    return v.x + v.y
}
```

Fields may be grouped on one line: `x, y f32`. Field access uses `.` for both
values and pointers; the compiler inserts `->` in generated C when needed and
adjusts `&`/`*` for method receivers. Structs are passed and returned by value;
pass large structs by pointer. There are no aggregate initializers: assign
fields individually or write a constructor.

Type aliases and forward declarations:

```zime
type Byte = u8
type Node struct

type Node struct {
    value i32
    next *Node
}
```

The incomplete `type Node struct` declaration is used for self-referential
structs before the full definition. There is no `union` or bit-field syntax;
use C headers and casts when needed.

A C struct whose name includes `struct` (for example `struct stat`) is used with
that prefix:

```zime
import c "sys/stat.h"

func file_size(path str) i64 {
    var st struct stat
    if stat(path, &st) != 0 {
        return -1
    }
    return (i64)st.st_size
}
```

### NeiroG annotations

A function may carry `@ng("off")` or `@ng("auto")` before `func`:

```zime
@ng("off")
func legacy_wrapper(p *void) i32 {
    // manual memory management
    return 0
}
```

The annotation is valid only on functions. See "NeiroG".

## Standard library

Modules are imported with `import "std/<name>"`. The implementation lives in
`std/` and is written in Zime. Signatures below use Zime types (`*T` for
pointers).

### std/io

| Function | Purpose |
| :--- | :--- |
| `io_write(s str) i32` | write a string to stdout, return byte count |
| `io_print(s str)`, `io_println(s str)` | print a string without/with newline |
| `io_eprint(s str)`, `io_eprintln(s str)` | same to stderr |
| `io_print_i32(x i32)`, `io_println_i32(x i32)`, `io_eprintln_i32(x i32)` | 32-bit integers |
| `io_print_i64(x i64)`, `io_println_i64(x i64)` | 64-bit integers |
| `io_print_f64(x f64)`, `io_println_f64(x f64)` | floats (`%g`) |
| `io_flush()` | flush stdout |
| `io_read_line() str` | line up to `\n`, or `nil` at EOF |
| `io_read_all() str` | all of stdin |
| `io_prompt(text str) str` | print a prompt and read a line |
| `io_free(s str)` | free the string |

### std/fs

The module uses `vendor/flib` and works on Linux.

| Function | Purpose |
| :--- | :--- |
| `fs_exists(path str) bool` | path exists |
| `fs_is_file(path str) bool`, `fs_is_dir(path str) bool` | object type |
| `fs_size(path str) i64` | file size or `-1` |
| `fs_read(path str) str` | read a file (`fs_free`) |
| `fs_write(path str, text str) bool`, `fs_append(path str, text str) bool` | write/append |
| `fs_copy(src str, dst str) bool`, `fs_move(src str, dst str) bool` | copy/move |
| `fs_remove(path str) bool`, `fs_remove_dir(path str) bool` | remove file/directory |
| `fs_mkdir(path str) bool`, `fs_mkdir_p(path str) bool` | create directory/parents |
| `fs_list(path str) str` | directory listing (`fs_free`) |
| `fs_error() str` | last flib error |
| `fs_free(text str)` | free the string |

### std/str

| Function | Purpose |
| :--- | :--- |
| `str_len(s str) i32` | length |
| `str_eq(a str, b str) bool` | equality (handles `nil`) |
| `str_starts_with(s str, p str) bool`, `str_ends_with(s str, p str) bool` | prefix/suffix |
| `str_contains(s str, sub str) bool`, `str_index_of(s str, sub str) i32` | substring search |
| `str_clone(s str) str` | copy |
| `str_slice(s str, start i32, stop i32) str` | substring `[start, stop)` |
| `str_trim(s str) str` | trim whitespace |
| `str_to_i32(s str) i32`, `str_to_i64(s str) i64`, `str_to_f64(s str) f64` | parse a number |
| `str_from_i32(x i32) str`, `str_from_i64(x i64) str`, `str_from_f64(x f64) str` | format a number |
| `str_free(s str)` | free the string |

`StrBuf`:

| Function | Purpose |
| :--- | :--- |
| `strbuf_new() StrBuf` | create a buffer |
| `strbuf_reserve(b *StrBuf, extra i32)` | reserve space |
| `strbuf_append(b *StrBuf, s str)`, `strbuf_append_len(b *StrBuf, s str, n i32)` | append string/chunk |
| `strbuf_append_char(b *StrBuf, c char)` | append a character |
| `strbuf_clear(b *StrBuf)` | clear |
| `strbuf_str(b *StrBuf) str` | temporary pointer; do not free |
| `strbuf_finish(b *StrBuf) str` | take the string (`str_free`) |
| `strbuf_free(b *StrBuf)` | free the buffer |

### std/math

Constants: `math_pi()`, `math_e()`.

Integers: `math_abs_i32`, `math_min_i32`, `math_max_i32`, `math_clamp_i32`.

Floats: `math_abs_f64`, `math_min_f64`, `math_max_f64`, `math_clamp_f64`,
`math_sqrt`, `math_pow`, `math_sin`, `math_cos`, `math_tan`, `math_asin`,
`math_acos`, `math_atan`, `math_atan2`, `math_exp`, `math_log`, `math_log10`,
`math_floor`, `math_ceil`, `math_round`, `math_fmod`.

Using the module automatically adds `-lm` to the build.

### std/time

| Function | Purpose |
| :--- | :--- |
| `time_now_s() i64`, `time_now_ms() i64` | Unix seconds/milliseconds |
| `time_monotonic_ms() i64` | monotonic milliseconds |
| `time_sleep_ms(ms i32)`, `time_sleep_s(seconds i32)` | sleep |
| `time_format(fmt str) str` | current time via `strftime` |
| `time_format_at(ts i64, fmt str) str`, `time_format_utc_at(ts i64, fmt str) str` | format a timestamp |
| `time_iso() str`, `time_date() str` | `YYYY-MM-DD HH:MM:SS` and `YYYY-MM-DD` |
| `time_free(s str)` | free the string |

### std/args

| Function | Purpose |
| :--- | :--- |
| `args_new(argc i32, argv *str) Args` | create the parser |
| `args_free(a *Args)` | free bookkeeping data |
| `args_program(a *Args) str` | program name |
| `args_count(a *Args) i32` | argument count without program name |
| `args_raw(a *Args, index i32) str` | argument by index |
| `args_flag(a *Args, name str) bool` | flag present (`-v`) |
| `args_option(a *Args, name str, fallback str) str` | value of `--name val` or `--name=val` |
| `args_option_i32`, `args_option_i64`, `args_option_f64` | numeric options |
| `args_positional_count(a *Args) i32`, `args_positional(a *Args, index i32) str` | positional arguments |

Used options and flags are excluded from positional arguments:
`args_positional` returns the remaining words that do not start with `-`.

### std/linux

Thin POSIX wrappers:

* system: `linux_pid`, `linux_ppid`, `linux_uid`, `linux_euid`, `linux_gid`,
  `linux_egid`, `linux_cpu_count`, `linux_page_size`, `linux_isatty`,
  `linux_exit`, `linux_errno`, `linux_error`;
* environment and directories: `linux_getenv`, `linux_setenv`,
  `linux_unsetenv`, `linux_cwd`, `linux_chdir`, `linux_uname`,
  `linux_uname_free`;
* signals: `linux_sigterm`, `linux_sigkill`, `linux_sigint`, `linux_sigpipe`,
  `linux_sighup`, `linux_sigusr1`, `linux_sigusr2`, `linux_sigchld`,
  `linux_sigstop`, `linux_sigcont`, `linux_signal_ignore`,
  `linux_signal_default`, `linux_kill`, `linux_raise`;
* descriptors and pipes: `linux_pipe`, `linux_pipe_close`, `linux_open_read`,
  `linux_open_write`, `linux_open_append`, `linux_close`, `linux_dup`,
  `linux_dup2`, `linux_fd_read`, `linux_fd_read_all`, `linux_fd_write`,
  `linux_fd_write_len`, `linux_fd_readable`;
* processes: `linux_fork`, `linux_exec`, `linux_execp`, `linux_exec_wait`,
  `linux_execvp_wait`, `linux_shell`, `linux_shell_async`, `linux_wait_pid`,
  `linux_capture`.

`linux_capture(command str)` runs a shell command and reads its stdout and
stderr concurrently, returning a `LinuxRun`:

```zime
type LinuxRun struct {
    exit_code i32
    stdout str
    stderr str
}
```

Release it with `linux_run_free(&r)`. Strings from `linux_cwd`,
`linux_fd_read`, and `linux_fd_read_all` are released with `linux_free`.
Pointers from `linux_getenv` and `linux_error` are owned by the library and must
not be freed; `linux_uname_free` releases the fields of `LinuxUname`.

### std/windows

Mirrors `std/linux` on top of Win32. Requires building with `target "windows"`
or `build-windows.sh`.

* types: `WinPipe`, `WinRun` (`exit_code`, `out_text`, `err_text`), `WinUname`
  (`sysname`, `hostname`, `release`, `version`, `machine`);
* system: `win_pid`, `win_ppid`, `win_cpu_count`, `win_page_size`,
  `win_isatty`, `win_exit`, `win_last_error`, `win_error`, `win_free`;
* environment and directories: `win_getenv`, `win_setenv`, `win_unsetenv`,
  `win_cwd`, `win_chdir`, `win_uname`, `win_uname_free`;
* signals: `win_sigint`, `win_sigterm`, `win_sigbreak`, `win_sigabrt`,
  `win_sigfpe`, `win_sigill`, `win_sigsegv`, `win_signal_ignore`,
  `win_signal_default`, `win_raise`, `win_kill`;
* descriptors and pipes: `win_pipe`, `win_pipe_close`, `win_open_read`,
  `win_open_write`, `win_open_append`, `win_close`, `win_dup`, `win_dup2`,
  `win_fd_read`, `win_fd_read_all`, `win_fd_write`, `win_fd_write_len`,
  `win_fd_readable`;
* processes: `win_exec`, `win_execp`, `win_shell`, `win_shell_async`,
  `win_exec_wait`, `win_execvp_wait`, `win_wait_pid`, `win_capture`,
  `win_run_free`.

`win_getenv` returns a library-owned pointer. Strings from `win_cwd`,
`win_error`, `win_fd_read`, and `win_fd_read_all` are released with `win_free`;
`win_uname_free` releases `WinUname` fields; `win_run_free` releases the result
of `win_capture`.

### std/neural

Internal neural classifier for `bin/zime-ng`; not used directly by programs.
Weights live in `std/neural_ng.weights`.

### std/json

A strict JSON parser and serializer with a small DOM. `Json` nodes have a
`kind`, and `json_type(j)` returns `"null"`, `"bool"`, `"number"`, `"string"`,
`"array"`, `"object"` or `"null"` for `nil`.

| Function | Purpose |
| :--- | :--- |
| `json_parse(text str) *Json` | parse a complete JSON document, `nil` on error |
| `json_parse_ex(text str, err *char, err_size i32) *Json` | parse and write `line N column M: ...` to `err` |
| `json_stringify(j *Json) str` | serialize a tree (release with `free`) |
| `json_free(j *Json)` | release a tree and all children |
| `json_type(j *Json) str` | type name |
| `json_get(object *Json, key str) *Json` | borrowed member lookup |
| `json_get_index(array *Json, index i32) *Json` | borrowed element lookup |
| `json_new_null() *Json`, `json_new_bool(v bool) *Json`, `json_new_number(v f64) *Json` | scalar constructors |
| `json_new_string(s str) *Json`, `json_new_array() *Json`, `json_new_object() *Json` | constructors |
| `json_array_push(array *Json, value *Json) bool` | append, taking ownership of `value` |
| `json_object_set(object *Json, key str, value *Json) bool` | insert or replace, taking ownership of `value` |
| `json_object_index(object *Json, key str) i32` | member index or `-1` |

The parser handles RFC 8259 escapes, `\uXXXX` and surrogate pairs, rejects
trailing input, raw control characters and invalid numbers, and limits nesting
to 128 levels so hostile input cannot exhaust the C stack. Duplicate object keys
keep the last value. The parser allocates each node and string separately;
`json_free` releases the whole tree. `json_array_push` and `json_object_set`
always take ownership of `value`: on failure they release it themselves, so do
not free it again. NG marks the value argument of both functions as a sink and
cancels automatic cleanup after the call. NG knows `json_parse`, `json_parse_ex`
and the `json_new_*` family as allocations released by `json_free`.

```zime
import "std/io"
import "std/json"

func main() i32 {
    var err [128]char
    var root *Json = json_parse_ex("{\"name\":\"zime\",\"items\":[1,2]}", &err[0], 128)
    if root == nil {
        io_eprintln((str)&err[0])
        return 1
    }
    io_println(json_get(root, "name").string)
    var text str = json_stringify(root)
    io_println(text)
    free((*void)text)
    json_free(root)
    return 0
}
```

### std/browser

Helpers for opening URLs and handling browser-facing strings. All string
results are heap copies and can be released with `browser_free` (or `free`).

| Function | Purpose |
| :--- | :--- |
| `browser_open(url str) bool` | open a URL in the default browser (`xdg-open`, `termux-open`, `open`, or `cmd /C start`) |
| `browser_open_file(path str) bool` | open a local file through `browser_open` |
| `browser_url_encode(text str) str` | percent-encode a query component |
| `browser_url_decode(text str) str` | decode `%XX` and `+` |
| `browser_html_escape(text str) str` | escape `&`, `<`, `>`, `"`, `'` |
| `browser_query_value(url str, key str) str` | decoded value of a query parameter, or `nil` |
| `browser_free(text str)` | free a returned string |

`browser_open` single-quotes the URL on POSIX systems and rejects quotes,
newlines and `%` on Windows before calling `system`. The function starts the
browser asynchronously where possible and reports whether the launch command
was accepted; it does not wait for the browser to load the page.

### std/path

Portable path string helpers. Returned strings are heap copies; release them
with `path_free` (which calls `free`).

| Function | Purpose |
| :--- | :--- |
| `path_join(a str, b str) str` | join components with `/`, keeping an absolute `b` |
| `path_basename(p str) str` | final component |
| `path_dirname(p str) str` | parent directory |
| `path_extension(p str) str` | extension including the dot |
| `path_stem(p str) str` | basename without extension |
| `path_normalize(p str) str` | collapse `.`, `..` and repeated separators |
| `path_is_absolute(p str) bool` | leading `/` or `C:/`/`C:\` |
| `path_free(s str)` | release a returned string |

Both `/` and `\` are treated as separators by the lexical helpers. NG treats
the allocating functions as `free`-managed.

### std/env

Environment and working-directory helpers. `env_get` returns a pointer owned
by the C environment; do not free it. `env_cwd` returns a heap string released
with `env_free`. `env_home` returns `HOME` or `USERPROFILE` without copying.

| Function | Purpose |
| :--- | :--- |
| `env_get(name str) str` | read a variable, `nil` when missing |
| `env_has(name str) bool` | check whether a variable exists |
| `env_set(name str, value str) bool` | set/overwrite (on Windows via `_putenv_s`) |
| `env_unset(name str) bool` | remove a variable |
| `env_cwd() str`, `env_chdir(path str) bool` | working directory |
| `env_home() str` | home directory |
| `env_free(s str)` | release `env_cwd` |

### std/collections

Small dynamic containers with explicit lifetimes:

* `IntVec`: `intvec_init`, `intvec_free`, `intvec_push`, `intvec_get`,
  `intvec_set`, `intvec_contains`;
* `StrVec`: `strvec_init`, `strvec_free`, `strvec_push`, `strvec_get`,
  `strvec_contains`, `strvec_join` (returns a heap string);
* `StrMap`: `strmap_init`, `strmap_free`, `strmap_put`, `strmap_get`,
  `strmap_has` (open-addressing string map; keys and values are copied).

```zime
import "std/collections"

func main() i32 {
    var words StrVec
    strvec_init(&words)
    strvec_push(&words, "zime")
    strvec_push(&words, "ng")
    var joined str = strvec_join(&words, ", ")
    // use joined, then release with free((*void)joined)
    free((*void)joined)
    strvec_free(&words)
    return 0
}
```

`intvec_get` returns `0` and `strvec_get` returns `nil` for an out-of-range
index. `strvec_push` copies the string, `strvec_free` releases all copies, and
`strmap_free` releases all keys and values.

## Building

### Projects and dependencies

`zime init` creates a ready-to-build project:

```bash
zime init myapp
cd myapp
zime build
zime run
```

It writes `main.zime` with a `Hello from Zime` entry point and a `build.zime`
with `entry "main.zime"`, `out "build/app"`, `version "0.1.0"`, `target
"linux"`, `std "c23"` and `ng "auto"`. Existing files are protected unless
`--force` is passed.

`zime install` adds a local directory or Git repository as a project
dependency:

```bash
zime install ../mylib
zime install https://github.com/example/mylib.git --name mylib
```

Files are copied or cloned into `vendor/<name>`, and `dep "<name>"` is
appended to `build.zime`. Remote Git installs use `--depth 1`; a `--force` flag
replaces an existing `vendor/<name>`. The name must be a plain directory name
(letters, digits, `_`, `-`, `.`; `..` is rejected).

During `zime build` each declared dependency is checked for existence. If it
has `include/`, that directory is added as `-Ivendor/<name>/include`; `.c` files
under the dependency (up to two directory levels, skipping `build`, `tests`,
`examples` and hidden directories) are compiled automatically. Zime modules in
a dependency can be imported as `import "<name>/<file>"`: the importer's
directory, the current directory and `vendor/` are searched.

```text
# build.zime
entry       "main.zime"
out         "build/app"
dep         "mylib"
prebuild    "sh tools/generate.sh"
postbuild   "sh tools/sign.sh"
```

`prebuild` (alias `script`) runs before code generation; `postbuild` runs after
the C compiler succeeds. Both receive the shell command exactly as written.

### Packages and zime pkg

Zime has a Git-based package manager shipped as the separate `bin/zime-pkg`
binary; the `zime pkg ...` command launches it. A package is a
Git repository with a `build.zime` manifest; versions are Git tags such as
`v1.2.3`. Packages may ship Zime modules, C sources, `include/` headers and
static archives under `lib/` (`.a` files in `lib/` are linked automatically).

```bash
zime pkg init mylib          # create a package manifest and starter project
zime pkg add math            # resolve "math" from the package index
zime pkg add 'math@^1.0.0'   # semver constraint
zime pkg add ../local-lib --name local-lib
zime pkg add https://github.com/user/lib --version '^2.1.0'
zime pkg install             # restore dependencies from zime.lock
zime pkg update [name...]    # refresh selected packages (or all)
zime pkg list
zime pkg search math
zime pkg remove math
zime pkg publish             # validate and emit an index entry
```

| Command | Purpose |
| :--- | :--- |
| `zime pkg init [--force] [--name name] [dir]` | initialise `build.zime` metadata, creating a starter project if needed |
| `zime pkg add <name[@constraint]>` | add an indexed package and update `build.zime`, `zime.lock`, `vendor/` |
| `zime pkg add [--name name] [--version constraint] <git-url-or-path>` | add a package directly from a Git URL or local path |
| `zime pkg remove <name>` | remove a direct dependency and prune unreachable packages |
| `zime pkg install` | resolve missing packages, verify locked checksums and restore `vendor/` |
| `zime pkg update [name...]` | ignore the lock for selected packages and resolve the newest matching version |
| `zime pkg list` | show direct dependencies, lock versions and whether `vendor/` matches the lock |
| `zime pkg search [query]` | search the package index by name or description |
| `zime pkg publish` | validate a package and print/write its index entry |

Dependencies are declared in `build.zime` as
`dep "name" "constraint" ["git-url-or-path"]`. The third value is optional:
when omitted, the source is looked up in the package index. Constraints support
`*`/`latest`, exact versions, `^`, `~`, and `>`/`>=`/`<`/`<=` comparisons. If a
constraint is not semver (for example `main` or a commit hash), it is treated as
an explicit Git ref. Local directories are copied into `vendor/<name>`; local
Git repositories and remote URLs are cloned and exported at the selected tag or
commit.

The default index is
`https://raw.githubusercontent.com/bulba2280/zime-packages/main/index.json`.
Override it with `ZIME_PKG_INDEX` (a URL or local file path). The index is JSON:

```json
{
  "packages": [
    {
      "name": "math",
      "repo": "https://github.com/example/zime-math",
      "version": "1.2.0",
      "description": "Small math helpers"
    }
  ]
}
```

`zime.lock` is JSON as well. Every resolved package records its name, version,
source, Git commit, a SHA-256 checksum of the source tree (excluding `.git`) and
the names of its dependencies. `zime pkg install` reuses a matching `vendor/`
directory or reinstalls from the locked commit and checks the checksum; a
mismatch stops the install. `zime pkg update` resolves new tags and writes a new
lock. Dependencies of dependencies are installed recursively into `vendor/`,
and cycles are rejected. The build includes `vendor/<name>/include`,
compiles dependency `.c` files and links `vendor/<name>/lib/*.a` transitively.
`pkg` entries from dependency manifests are merged into the consumer's
pkg-config flags.

Package publication is tag-driven. `zime pkg publish` checks that the working
tree is clean, that `name` is a stable semver and that either `v<version>` or
`<version>` exists at `HEAD` (use `--create-tag` to create `v<version>`), then
validates the manifest and source files. It prints the JSON entry to put into
the `bulba2280/zime-packages` index; `--out file` writes the entry, and
`--index-dir <checkout>` updates the local index checkout's `index.json` so it
can be committed and opened as a pull request. Push the package tag before
submitting the index change.

The older `zime install` command remains available for quick ad-hoc installs;
it copies or clones into `vendor/<name>` and appends `dep "<name>"` without
resolution or a lock file.

### build.zime

`zime build` reads `build.zime` from the current directory. The format is
`key "value"` lines; comments start with `#` (or `//`).

| Directive | Purpose | Default |
| :--- | :--- | :--- |
| `entry` | main `.zime` file | `main.zime` |
| `out` | output binary | `build/zime_out` |
| `name` | package name used by `zime pkg` | - |
| `version` | project/package version string | `0.1.0` |
| `description` | project/package description | - |
| `license` | package license identifier | - |
| `repo`, `repository` | public repository URL for `zime pkg publish` | Git `origin` |
| `target` | `linux`, `windows` or `android` | `linux` |
| `compiler`, `cc` | C compiler | `gcc`; `x86_64-w64-mingw32-gcc` for `windows`; `ANDROID_CC` or `aarch64-linux-android-clang` for `android` |
| `std` | C standard | `c23` |
| `dep`, `dependency` | `dep "name" "constraint" ["source"]`; installed under `vendor/` | - |
| `prebuild`, `script` | shell command run before the build | - |
| `postbuild` | shell command run after a successful build | - |
| `include` | `-I` path | - |
| `csrc` | extra `.c` file | - |
| `lib` | static library | - |
| `define` | `-D` macro | - |
| `flag`, `cflag` | compiler flag | - |
| `ldflag` | linker flag | - |
| `pkg` | `pkg-config` package | - |
| `pkgconfig` | `pkg-config` command | `pkg-config` |
| `ng` | NeiroG mode: `off`, `auto`, `strict` | `off` |

`include`, `csrc`, `dep`, `lib`, `define`, `flag`, `cflag`, `ldflag`, and
`pkg` may be repeated. Unknown keys are ignored; an invalid `target` stops the
build:

```text
Unknown target: plan9 (expected linux, windows or android)
```

Compiler argument order: compiler, `-std=...`, `-static` for Windows,
`-fPIE` for Android, `build/out.c`, `csrc` (including discovered dependency
sources), `-I`, `-D`, `flag`, `lib`, `pkg-config --cflags --libs` output,
`ldflag`, `-pie` for Android, `-o out`. If the generated code includes
`flib.h` and no paths were set, the `vendor/flib` include path and
`libflib.a` are added automatically; `math.h` causes `-lm` to be appended.

Example `build.zime`:

```text
# Example project configuration.
entry    "main.zime"
out      "build/app"
target   "linux"
compiler "gcc"
std      "c23"
include  "vendor/flib/include"
lib      "vendor/flib/lib/libflib.a"
flag     "-O2"
ng       "off"
# For a Windows cross-build use:
# target   "windows"
# compiler "x86_64-w64-mingw32-gcc"
# For Android use target "android" and optionally ANDROID_CC.
```

### Windows cross-compilation

Install MinGW-w64:

```bash
sudo apt install mingw-w64
```

Set `target "windows"` in `build.zime`:

```text
entry  "main.zime"
out    "build/app"
target "windows"
```

```bash
./bin/zime build
wine build/app.exe
```

For `target "windows"` the builder:

* selects `x86_64-w64-mingw32-gcc` unless `compiler`/`cc` is set;
* adds `-static` unless it is already in `flag` or `ldflag`;
* appends `.exe` to `out`.

Override the compiler explicitly, for example
`compiler "i686-w64-mingw32-gcc"` for 32-bit Windows. This path requires
MinGW-w64 on the build host and is not exercised by the default Linux build.
`zime run` for a Windows target only builds the binary, prints
`Windows target built: ... (run it with wine)` and returns status 1 because
nothing was executed.

Without `build.zime`, use the standalone helper:

```bash
./build-windows.sh main.zime app.exe
./build-windows.sh main.zime app.exe -lws2_32
```

`build-windows.sh` invokes `x86_64-w64-mingw32-gcc` (override with
`ZIME_MINGW_CC`) with `-std=c23 -O2 -static`, transpiling the source into a
temporary directory. If no `.exe` name is given, it is derived from the source
name.

Example Windows program:

```zime
import "std/io"
import "std/windows"

func main() i32 {
    var u WinUname = win_uname()
    io_print("machine: ")
    io_println(u.machine)
    io_print("cpus: ")
    io_println_i32(win_cpu_count())
    win_uname_free(&u)

    var r WinRun = win_capture("echo hello")
    io_print(r.out_text)
    var code i32 = r.exit_code
    win_run_free(&r)
    return code
}
```

### Android cross-compilation

Android support uses the NDK Clang driver. Set `target "android"` in
`build.zime` and point `ANDROID_CC` at an NDK compiler, or put
`aarch64-linux-android-clang` on `PATH`:

```bash
export ANDROID_NDK_HOME="$HOME/Android/Sdk/ndk/27.0.12077973"
export ANDROID_CC="$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android26-clang"
zime build
adb push build/app /data/local/tmp/zime-app
adb shell chmod +x /data/local/tmp/zime-app
adb shell /data/local/tmp/zime-app
```

The Android target adds `-fPIE` and `-pie` unless those flags are already
set. This path requires an Android NDK on the build host and is not exercised
by the default Linux build. `zime run` builds the binary, prints an `adb` hint instead of trying to
execute an ARM binary on the build host, and returns status 1 because nothing
was executed. Pure Zime programs and C dependencies that compile with Bionic
work with this path; `std/linux`, `std/fs` and `vendor/flib` still target
desktop Linux and are not part of the Android support yet.

## C interoperability

`import c "stdio.h"` inserts `#include <stdio.h>` into the generated C and
exposes the header's declarations. For Zime standard library functions,
`import "std/..."` is normally enough; `import c` is for the C API and
third-party libraries.

| Zime | C23 | Use |
| :--- | :--- | :--- |
| `str` | `const char*` | strings and literals |
| `*char` | `char*` | mutable buffers (`malloc`, `fgets`) |
| `*void` | `void*` | `malloc`, `free`, `memcpy`, `memset` |
| `usize` | `size_t` | sizes in bytes |
| `struct stat` | `struct stat` | C structs without `typedef` |
| `*FILE` | `FILE*` | `fopen`, `fgets`, `fclose` |

Common cases:

* `free((*void)s)`: casting `str` (`const char*`) to `*void` avoids a compiler
  warning.
* `malloc((usize)n)`: cast the size to `usize` and the result to the desired
  pointer type, for example `var p *char = (*char)malloc(...)`.
* In variadic functions (`execl(..., (*char)nil)`), cast `nil` to the required
  pointer type.
* For arrays, pass the address of the first element: `pipe(&fds[0])`.
* For `printf` with 64-bit integers, cast to `(i64)` or `(long long)` and use
  `%lld`.
* After `import c "errno.h"`, `errno` is read as a variable;
  `strerror(errno)` returns the error text.

Reading the first line of a file through the C API:

```zime
import c "stdio.h"
import c "stdlib.h"
import c "string.h"
import c "errno.h"

func read_first_line(path str) str {
    var f *FILE = fopen(path, "r")
    if f == nil {
        fprintf(stderr, "open %s: %s\n", path, strerror(errno))
        return nil
    }

    var buf *char = (*char)malloc((usize)512)
    if buf == nil {
        fclose(f)
        return nil
    }

    if fgets(buf, 512, f) == nil {
        free((*void)buf)
        fclose(f)
        return nil
    }

    fclose(f)
    return (str)buf
}

func main() i32 {
    var line str = read_first_line("data.txt")
    if line != nil {
        printf("%s", line)
        free((*void)line)
    }
    return 0
}
```

## NeiroG

NeiroG (NG) is the ownership and cleanup engine of Zime. It does not change
the runtime or add a garbage collector: it makes C resource cleanup safe and
mostly automatic at compile time. NG is enabled with `ng "auto"` or
`ng "strict"` in `build.zime`, or with `--ng=auto|strict` on the command line.
At compile time NG:

1. scans C headers from `include`, `pkg` and dependency directories and builds
   function contracts;
2. merges built-in contracts for C/POSIX APIs, GLib/GTK/Cairo/JavaScriptCore,
   and the bundled `std/json`, `std/path`, `std/env`, `std/browser`,
   `std/str`, `std/io` and `std/collections` helpers;
3. saves the contracts in `ng.contracts`;
4. analyses the AST, tracks ownership transfer and builds a cleanup plan in
   `build/ng/plan.txt`;
5. the code generator adds `__attribute__((cleanup(...)))` to local variables
   and disables double cleanup after ownership transfer;
6. in `strict` mode NG rejects a second release of the same owned local.

In short, a local variable holding a resource from a known producer is cleaned
up on every exit path of the block, including early returns. Passing the
variable to `free`, `fclose`, `json_free` or another consumer cancels the
automatic cleanup and is treated as an explicit release.

### Modes

| Mode | Behaviour |
| :--- | :--- |
| `off` | NG disabled (default) |
| `auto` | scan headers, analyse, insert cleanup; explicit releases disable cleanup |
| `strict` | same as `auto`, plus conflict and double-release checks stop the build |

Set the mode with `ng "..."` in `build.zime` or `--ng=...` on the command line.
Exclude a function from analysis:

```zime
@ng("off")
func legacy_wrapper(p *void) i32 {
    return 0
}
```

Strings `"off"` and `"auto"` are supported; the annotation goes only before a
function. Functions without a return type omit the return annotation.

### Contracts

`ng.contracts` is a text file. Comments start with `#`; cache metadata is
written as `# meta ...`. The `->` in this file format is part of the contract
syntax, not Zime source code.

```text
malloc = alloc -> free, nullable
fopen = alloc -> fclose, nullable
fclose = consumes(0)
free = consumes(0)
gtk_container_add = sinks(1)
strlen = borrows(0)
strstr = returns_borrowed, borrows(0)
```

| Form | Meaning |
| :--- | :--- |
| `alloc -> free_fn, nullable` | returns a new resource released by `free_fn`; result may be `nil` |
| `consumes(n)` | takes ownership of argument `n` |
| `sinks(n)` | absorbs argument `n` (for example, a container) |
| `borrows(n)` | only reads argument `n` |
| `returns_borrowed` | result is borrowed and must not be freed |

Several rules for one function are comma-separated. `nullable` may be combined
with `returns_borrowed`/`borrows`/`sinks` for functions that may return `nil`.
Rules can be appended by hand; NG loads them on the next run.

Built-in allocations include the `malloc`/`calloc`/`realloc` family,
`strdup`/`strndup`, `fopen`/`popen`/`opendir`/`dlopen`, the GLib and Cairo
constructors, and the bundled library functions. For example `path_join`,
`str_clone`, `time_iso`, `browser_url_encode` and `json_stringify` are released
with `free`; `json_parse`, `json_parse_ex` and `json_new_*` are released with
`json_free`. A local such as `var p str = path_join("a", "b")` gets automatic
cleanup in `auto` mode, and `path_free(p)` or `free((*void)p)` cancels it.
Calling a consumer twice on the same local is reported as
`NeiroG strict: '<name>' is released more than once`.

### Commands and cache

```bash
zime ng scan   [--build build.zime] [--out ng.contracts] [--if-needed]
zime ng show   [--file ng.contracts]
zime ng verify [--file ng.contracts] [--quiet] [function ...]
```

* `scan` scans headers and writes `ng.contracts`. If the file is fresh
  (`build_mtime`, `headers_mtime`, `headers_hash`, `header_count` match),
  scanning is skipped; `--if-needed` enables this check explicitly.
* `show` prints contracts in human-readable form.
* `verify` builds ASan/LSan probes for the selected functions and marks each
  contract `verified` or `conflict`. In `strict` mode a conflict stops the
  build.

Metadata at the top of `ng.contracts`:

```text
# zime ng contracts
# meta build_mtime 1798273275453428657
# meta headers_mtime 1798273275450950302
# meta headers_hash 4286556760818272695
# meta header_count 990
```

`verify` stores the status on the contract line (`# verified` or `# conflict`).

### Neural fallback

When name and signature heuristics are not confident, NG asks a small neural
classifier. It predicts a category (`alloc` with a likely free function, `sink`,
`borrow`, `consume`, or unknown).

* weights: `std/neural_ng.weights`; implementation: `std/neural.zime`;
* training: `src/ng/neural_train.zime`;
* predictions are applied only above `0.80` confidence;
* deterministic rules and `@ng("off")` always take priority.

The network runs only during analysis and never enters generated C.

### Limitations

* NG is conservative: manual `free`, explicit ownership transfer, `consumes`,
  and `sinks` are handled carefully to avoid double frees.
* Automatic cleanup targets local pointer variables. Arrays, cyclic structures,
  and ownership inside structs are not analysed deeply.
* Use-after-release that does not pass the value to another consumer is not
  detected by the current strict pass; ASan/LSan remain useful for that.
* Function literals are analysed as generated C functions; resource ownership
  across a function-literal boundary is not tracked.
* If a function manages memory itself, disable analysis with `@ng("off")` or
  use `ng "off"` for the project.

### Example: examples/ng

`examples/ng/include/demo_buf.h`:

```c
#ifndef DEMO_BUF_H
#define DEMO_BUF_H

typedef struct DemoBuf DemoBuf;

DemoBuf *demo_buf_new(int a, int b);
void demo_buf_free(DemoBuf *buf);
int demo_buf_sum(const DemoBuf *buf);

#endif
```

`examples/ng/demo_buf.c`:

```c
#include "demo_buf.h"
#include <stdio.h>
#include <stdlib.h>

struct DemoBuf {
    int a;
    int b;
};

DemoBuf *demo_buf_new(int a, int b) {
    DemoBuf *buf = calloc(1, sizeof(DemoBuf));
    if (buf == NULL) {
        return NULL;
    }
    buf->a = a;
    buf->b = b;
    printf("[lib] demo_buf_new(%d, %d)\n", a, b);
    return buf;
}

void demo_buf_free(DemoBuf *buf) {
    if (buf == NULL) {
        return;
    }
    printf("[lib] demo_buf_free(a=%d, b=%d)\n", buf->a, buf->b);
    free(buf);
}

int demo_buf_sum(const DemoBuf *buf) {
    if (buf == NULL) {
        return 0;
    }
    return buf->a + buf->b;
}
```

`examples/ng/build.zime`:

```text
entry   "main.zime"
out     "build/ng_demo"
include "include"
csrc    "demo_buf.c"
ng      "auto"
```

`examples/ng/main.zime`:

```zime
import c "stdio.h"
import c "demo_buf.h"

// NG inserts demo_buf_free automatically on every exit path.
func report(a i32, b i32) i32 {
    var buf *DemoBuf = demo_buf_new(a, b)
    if buf == nil {
        printf("allocation failed\n")
        return 1
    }
    if a < 0 || b < 0 {
        printf("report: invalid input, leaving early\n")
        return 1
    }
    printf("report: sum = %d\n", demo_buf_sum(buf))
    return 0
}

func main() i32 {
    report(5, 10)
    report(-1, 7)
    return 0
}
```

Build and run:

```bash
zime build
./build/ng_demo
```

Output:

```text
[lib] demo_buf_new(5, 10)
report: sum = 15
[lib] demo_buf_free(a=5, b=10)
[lib] demo_buf_new(-1, 7)
report: invalid input, leaving early
[lib] demo_buf_free(a=-1, b=7)
```

NG prints the inferred rules:

```text
demo_buf_new = alloc -> demo_buf_free, nullable
demo_buf_free = consumes(0)
demo_buf_push = sinks(0)
```

The generated `build/out.c` contains a helper and a `cleanup` attribute:

```c
static inline void _ng_demo_buf_free(void *slot_ptr) {
    void *value = nullptr;
    __builtin_memcpy(&value, slot_ptr, sizeof(value));
    if (value != nullptr) {
        demo_buf_free(value);
    }
}
```

```c
DemoBuf* buf __attribute__((cleanup(_ng_demo_buf_free))) = demo_buf_new(a, b);
```

The analysis plan `build/ng/plan.txt`:

```text
cleanup report buf demo_buf_free
```

Check it:

```bash
grep -n "cleanup(_ng_demo_buf_free)" build/out.c
cat build/ng/plan.txt
```

`main.zime` has no calls to `demo_buf_free`, yet the buffer is released both on
the normal return from `report(5, 10)` and on the early return in
`report(-1, 7)`.

## Examples

All examples are hosted on this page; the repository contains only the
compiler, toolchain and standard library sources.

### examples/linux

Complete source of `examples/linux/main.zime`:

```zime
package main

import "std/args"
import "std/io"
import "std/linux"
import "std/str"

func print_kv(key str, value str) {
    io_print(key)
    io_print(": ")
    if value == nil {
        io_println("(none)")
    } else {
        io_println(value)
    }
}

func main(argc i32, argv *str) i32 {
    var a Args = args_new(argc, argv)
    var show_env bool = args_flag(&a, "-e")
    var command str = args_option(&a, "--run", nil)
    var env_name str = args_positional(&a, 0)

    var u LinuxUname = linux_uname()
    print_kv("sysname", u.sysname)
    print_kv("hostname", u.hostname)
    print_kv("release", u.release)
    print_kv("machine", u.machine)
    linux_uname_free(&u)

    io_print("pid: ")
    io_println_i32(linux_pid())
    io_print("cpus: ")
    io_println_i32(linux_cpu_count())

    var cwd str = linux_cwd()
    print_kv("cwd", cwd)
    linux_free(cwd)

    if show_env {
        if env_name == nil {
            env_name = "PATH"
        }
        print_kv(env_name, linux_getenv(env_name))
    }

    if command != nil {
        var result LinuxRun = linux_capture(command)
        io_print("exit: ")
        io_println_i32(result.exit_code)
        if result.stdout != nil && str_len(result.stdout) > 0 {
            io_println("stdout:")
            io_print(result.stdout)
        }
        if result.stderr != nil && str_len(result.stderr) > 0 {
            io_println("stderr:")
            io_print(result.stderr)
        }
        var code i32 = result.exit_code
        linux_run_free(&result)
        args_free(&a)
        return code
    }

    args_free(&a)
    return 0
}
```

```bash
zime run main.zime
zime run main.zime -e PATH
zime run main.zime --run "uname -a"
```

### examples/zfetch

`examples/zfetch/main.zime` uses `import c` with the `flib` library, pointer
arithmetic, and explicit memory release:

```zime
package main

import c "stdio.h"
import c "stdlib.h"
import c "string.h"
import c "flib.h"

func print_os() {
    if file_Exists("/etc/os-release") {
        var data str = read_File("/etc/os-release")
        if data != nil {
            var p str = strstr(data, "PRETTY_NAME=")
            if p != nil {
                var start str = p + 12
                var endp str = strchr(start, '\n')
                printf("OS     : ")
                if endp != nil {
                    printf("%.*s\n", (i32)(endp - start), start)
                } else {
                    printf("%s\n", start)
                }
            } else {
                printf("OS     : Linux\n")
            }
            free((*void)data)
        }
    } else {
        printf("OS     : Unknown\n")
    }
}

func print_uptime() {
    if file_Exists("/proc/uptime") {
        var data str = read_File("/proc/uptime")
        if data != nil {
            var secs i32 = atoi(data)
            var hours i32 = secs / 3600
            var mins i32 = (secs - hours * 3600) / 60
            printf("Uptime : %dh %dm\n", hours, mins)
            free((*void)data)
        }
    }
}

func main() i32 {
    var user str = getenv("USER")
    var shell str = getenv("SHELL")
    var term str = getenv("TERM")

    printf("\n")
    printf("   ______     ")
    if user != nil {
        printf("%s\n", user)
    } else {
        printf("user\n")
    }
    printf("  |___  /     -----------\n")
    printf("     / /      ")
    print_os()
    printf("    / /__     ")
    print_uptime()
    printf("   /_____|    ")
    if shell != nil {
        printf("Shell  : %s\n", shell)
    } else {
        printf("Shell  : unknown\n")
    }
    printf("              ")
    if term != nil {
        printf("Term   : %s\n", term)
    } else {
        printf("Term   : unknown\n")
    }
    printf("\n")

    return 0
}
```

```bash
zime run main.zime
```

### Other examples

| Example | Section |
| :--- | :--- |
| `examples/import/main.zime`, `examples/import/math.zime` | "Modules and imports" |
| `examples/linux/main.zime` | "Examples: examples/linux" |
| `examples/zfetch/main.zime` | "Examples: examples/zfetch" |
| `examples/ng/main.zime`, `build.zime`, `include/demo_buf.h`, `demo_buf.c` | "NeiroG: examples/ng" |
| `build.zime` | "Building: build.zime" |

## Compiler internals

```text
src/                  compiler core in Zime
  lexer.zime          lexer
  parser.zime         parser, AST, module imports
  codegen.zime        C23 code generation, cleanup attributes
  paths.zime          ZIME_HOME and path resolution
  zng_plan.zime       NG plan representation for codegen
  ng_ast_bridge.zime  AST serialisation to S-expressions
  main.zime           CLI: __check, __ast, __transpile, tool delegation
  pkg.zime            zime pkg package manager, lock file and index

src/ng/               self-hosted build and NG front end
  main.zime           build/run/check/ng CLI
  driver.zime         project build, compiler invocation
  config.zime         build.zime parser and compiler command
  scan.zime           header scanning and contract heuristics
  contracts.zime      ng.contracts format
  analyze.zime        AST analysis and cleanup plan
  verify.zime         ASan/LSan probes (ng verify)
  ast.zime            S-expression AST parser
  neural_ng.zime      applying neural predictions
  neural_train.zime   weight training
  project.zime        zime init, legacy zime install and zime version
  update.zime         zime update self-updater
  util.zime           string and file helpers
  build.zime          build configuration for bin/zime-ng

bootstrap/            C seed compiler (stage 0 only)
std/                  standard library in Zime
  json.zime           JSON parser and serializer
  browser.zime        URL and browser helpers
  path.zime           path helpers
  env.zime            environment helpers
  collections.zime    IntVec, StrVec and StrMap
editors/vscode/       VS Code extension and standalone lsp-server.js
.github/workflows/    documentation deploy and release packaging
bin/                  built zime, zime-ng and zime-pkg binaries
```

Program pipeline:

1. `src/lexer.zime` splits source into tokens.
2. `src/parser.zime` builds the AST and expands `import`.
3. With NG enabled, `bin/zime-ng` runs `zime __ast`, scans contracts, analyses
   the AST, and writes `build/ng/plan.txt`.
4. `src/codegen.zime` emits `build/out.c`, applying the NG plan and writing
   `#line` directives so C compiler errors point back to the `.zime` source.
5. The selected C compiler builds `build/out.c`, explicit `csrc`, discovered
   dependency sources and extra libraries into `out`.

Bootstrap build (`make`):

1. `build/zime-boot` is built from `bootstrap/*.c`.
2. `build/zime-boot __transpile src/main.zime build/zime_main_gen.c`.
3. `bin/zime` is built from `build/zime_main_gen.c`.
4. `bin/zime` transpiles `src/ng/main.zime` into `src/ng/build/out.c`, which
   builds `bin/zime-ng`.
5. `bin/zime` transpiles `src/pkg.zime` into `build/zime_pkg_gen.c`, which
   builds `bin/zime-pkg`.

Self-hosting check:

```bash
make
./bin/zime __transpile src/main.zime build/self.c
diff -u build/zime_main_gen.c build/self.c
```

The compiler produced by the C seed does not emit `#line` markers, while the
self-hosted compiler does; the two generated C files therefore differ only in
`#line` directives and compile to equivalent programs.

`bin/zime` handles `__check`, `__ast`, `__transpile`, delegates `build`, `run`,
`check`, and `ng` to `bin/zime-ng`, and delegates `pkg` to `bin/zime-pkg`.

## Troubleshooting

* **`No file specified and build.zime not found`**: pass a file explicitly:
  `zime run main.zime` or `zime build main.zime`.
* **`Unknown target: ...`**: `target` accepts only `linux`, `windows` and
  `android`.
* **Program arguments are not reaching `main`**: separate them with `--` when
  running from `build.zime`: `zime run -- --name zime`.
* **`Unknown NeiroG mode`**: valid modes are `off`, `auto`, `strict`.
* **`fopen`/`malloc` results are not cleaned up**: enable `ng "auto"` or add a
  contract to `ng.contracts`; for functions with manual memory management use
  `@ng("off")`.
* **A string is not freed**: check the paired function in the "Dynamic memory"
  table.
* **`free` warns on `str`**: cast to `*void`: `free((*void)s)`.
* **Pointer or array type syntax**: Zime writes `*T` and `[N]T` in source;
  the C order (`T*`, `T name[N]`) is only used in generated C and C headers.
* **Old-style keywords fail to parse**: this release uses `func`, `var`,
  `:=`, `else if`, braces, and `import c`; `fn`, `local`, `cimport`,
  `then`/`end`, and `->` are no longer Zime source syntax.
* **`bin/zime-ng` or `bin/zime-pkg` is missing**: run `make` or install with
  `install.sh`.
* **`std/windows` does not build on Linux**: the module needs MinGW headers
  and `target "windows"` or `build-windows.sh`.
* **Windows build basics**: install `mingw-w64`, set `target "windows"`, and
  run the `.exe` under `wine`. `std/linux`, `std/fs`, and `vendor/flib` do not
  build for Windows.
* **Android build fails**: install the NDK, set `ANDROID_CC` to the target
  Clang wrapper (for example `aarch64-linux-android26-clang`), and keep
  `target "android"` in `build.zime`. `zime run` only builds for Android; use
  `adb push` to run the binary.
* **A missing dependency is reported**: run `zime pkg install` for a locked
  project, or `zime pkg add <name>` / `zime pkg add <path-or-url>` to declare a
  new dependency. The legacy `zime install` command still exists.
* **A C error points at generated code**: the generated file contains `#line`
  markers, so most diagnostics show the original `.zime` line; when in doubt,
  inspect `build/out.c` at the line reported by the compiler.

## See also

* [README (English)](../README.md) | [README (Russian)](../README.ru.md)
* [Standard library](../std)
* [VS Code extension](../editors/vscode)
* [MIT license](../LICENSE)
