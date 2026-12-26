# Zime

**Languages:** English | [Русский](zime.ru.md)

Zime is a compiled programming language with Lua-flavoured syntax and C23
semantics. Source code is transpiled to C and built with the system compiler
(`gcc`, MinGW). There is no garbage collector, virtual machine, or global
variables; the programmer manages memory. The built-in NeiroG (NG) ownership
analyser can insert cleanup for C resources at compile time.

## Installation

### Install script

```bash
curl -fsSL https://raw.githubusercontent.com/bulba2280/zime/main/install.sh | sh
```

The script unpacks the repository into `~/.local/share/zime`, builds the
compiler (if `make` and `gcc` are available), and creates the symlink
`~/.local/bin/zime`.

```bash
export PATH="$HOME/.local/bin:$PATH"
zime run main.zime
```

### Building from source

Requirements: `gcc` with `-std=c23` support, `make`, `sh`. The
`vendor/flib/lib/libflib.a` library is already in the repository.

```bash
make
./bin/zime run examples/import/main.zime
```

`make` builds `bin/zime` and `bin/zime-ng`. To clean generated files:

```bash
make clean
```

`make clean` removes only the generated directories `build/` and
`src/ng/build/`.

## Command line

| Command | Purpose |
| :--- | :--- |
| `zime run [options] [file.zime] [args...]` | build and run |
| `zime build [options] [file.zime]` | build only |
| `zime check [file.zime]` | check syntax and semantics without building |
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

```lua
import "std/io"

fn main() -> i32 {
    io_println("hello, world")
    return 0
}
```

`main` returns an `i32` exit status; `return 0` means success. `main` may accept
`argc: i32, argv: str*`.

## Language

### Comments and literals

Comments have two forms: `--` to end of line and `//` to end of line. Always
leave a space after `--` (`-- comment`): in an expression, `--name` may be
parsed as a prefix decrement.

```lua
local dec: i32 = 42
local hex: i32 = 0xFF
local bin: i32 = 0b1010
local oct: i32 = 0755
local flt: f64 = 1.5e-3
local chr: char = '\n'
local text: str = "hello\tworld\n"
```

* Integers: decimal with suffixes `u`, `U`, `l`, `L`; hexadecimal with `0x`;
  binary with `0b`; octal with a leading `0`.
* Floats: `3.14`, `.5`, `1e-5`, suffix `f`.
* Strings and characters: C escapes (`\n`, `\t`, `\\`, `\"`, `\0`, `\xNN`).
* Keywords: `local fn if then else elseif while do for to until step return
  break continue end cimport import struct type declare and or not nil true
  false`.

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

A pointer is written with a trailing star: `i32*`, `char*`, `void*`, `str*`,
`Node**`. The null pointer is `nil` (generated as `nullptr`). An array suffix
goes after the name: `local a: i32[10]`. Array sizes must be constant
expressions; bounds are not checked.

### Declarations and scope

```lua
local x: i32 = 10        // type and initializer
local y = 20             // type inferred
local buf: char[64]      // uninitialised array
local p: Node* = nil     // pointer
local v: Vec2            // struct
```

Without a type, `local` requires an initializer. Arrays cannot be initialised
with a value list; assign elements by index. There are no globals: state is
passed through structs and pointers. A local lives until the end of its
`{ ... }` or `do ... end` block.

### Operators

* Arithmetic: `+`, `-`, `*`, `/`, `%`, unary `+` and `-`.
* Comparison: `<`, `<=`, `>`, `>=`, `==`, `!=`, `~=` (synonym for `!=`).
* Logical: `&&`/`and`, `||`/`or`, `!`/`not`, with short-circuit evaluation.
* Bitwise: `&`, `|`, `^`, `~`, `<<`, `>>`.
* Assignment: `=`, `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`,
  `>>=`, plus prefix and postfix `++`/`--`.
* Conditional operator: `cond ? a : b`.
* Casts: `(i32)x`, `(void*)p`, `(str)buf`.

Operator precedence, highest first:

| Precedence | Operators | Associativity |
| :--- | :--- | :--- |
| 1 | `()`, `[]`, `.`, `->`, postfix `++`, `--` | left to right |
| 2 | `!`/`not`, `~`, unary `+`, `-`, `&`, `*`, prefix `++`/`--`, `(type)` | right to left |
| 3 | `*`, `/`, `%` | left to right |
| 4 | `+`, `-` | left to right |
| 5 | `<<`, `>>` | left to right |
| 6 | `<`, `<=`, `>`, `>=` | left to right |
| 7 | `==`, `!=`, `~=` | left to right |
| 8 | `&` | left to right |
| 9 | `^` | left to right |
| 10 | `\|` | left to right |
| 11 | `&&`, `and` | left to right |
| 12 | `\|\|`, `or` | left to right |
| 13 | `?:` | right to left |
| 14 | `=` and compound assignments | right to left |

Integer division truncates the fractional part. For `f64`, use `math_fmod` from
`std/math` for the remainder.

### Control flow

Blocks may use braces or `then`/`do`/`end` keywords. Do not mix styles in one
block. Semicolons are optional.

```lua
if x < 0 {
    io_println("negative")
} elseif x == 0 {
    io_println("zero")
} else {
    io_println("positive")
}

while i < 10 {
    i++
}

for i = 0 until 10 {
    // 0..9
}
```

`end` style:

```lua
if x < 0 then
    io_println("negative")
elseif x == 0 then
    io_println("zero")
else
    io_println("positive")
end

while i < 10 do
    i++
end

for i = 0 until 10 do
    // 0..9
end
```

`until` excludes the upper bound; `to` includes it. `step` defaults to 1 and may
be negative; the loop variable may be typed:

```lua
for i = 0 to 10 step 2 { ... }
for i: i32 = 10 to 0 step -1 { ... }
```

`break` exits the loop, `continue` advances to the next iteration. There is no
`switch` or `goto`; use `if`/`elseif` or early `return`.

### Functions

```lua
fn clamp_i32(x: i32, lo: i32, hi: i32) -> i32 {
    if x < lo {
        return lo
    }
    if x > hi {
        return hi
    }
    return x
}
```

Without `-> type` a function returns `void`. An untyped parameter defaults to
`i32`, but explicit types are preferable.

To call a function defined later in the same file, declare a prototype:

```lua
import "std/io"

declare fn add(a: i32, b: i32) -> i32

fn main() -> i32 {
    io_println_i32(add(19, 23))
    return 0
}

fn add(a: i32, b: i32) -> i32 {
    return a + b
}
```

Arguments are passed by value. To modify a caller's variable, pass its address:

```lua
import "std/io"

fn swap(a: i32*, b: i32*) {
    local tmp: i32 = *a
    *a = *b
    *b = tmp
}

fn main() -> i32 {
    local x: i32 = 1
    local y: i32 = 2
    swap(&x, &y)
    io_println_i32(x)
    io_println_i32(y)
    return 0
}
```

### Modules and imports

`import "path"` includes another `.zime` file; the extension may be omitted. All
top-level declarations of the imported file become available in the current
file. Each file is imported once, so repeated and circular imports are safe.

Search order:

1. directory of the importing file;
2. current working directory;
3. Zime installation directory (`ZIME_HOME` or the directory next to
   `bin/zime`).

`examples/import/math.zime`:

```lua
fn add(a: i32, b: i32) -> i32
    return a + b
end
```

`examples/import/main.zime`:

```lua
import "math"
cimport "stdio.h"

fn main() -> i32
    printf("%d\n", add(2, 3))
    return 0
end
```

`cimport "header.h"` includes a C header (`#include <...>`) and exposes its
declarations. See "C interoperability".

### Pointers and arrays

`&` takes an address; `*` dereferences a pointer. In expressions, an array name
decays to a pointer to its first element; `a[i]` is equivalent to `*(a + i)`.

```lua
local x: i32 = 5
local p: i32* = &x
*p = *p + 1

local nums: i32[4]
nums[0] = 10
fn sum(a: i32*, n: i32) -> i32 {
    local s: i32 = 0
    for i = 0 until n {
        s += *(a + i)
    }
    return s
}
// call: sum(&nums[0], 4)
```

Pointer arithmetic steps by elements of the pointed-to type; pointer difference
is measured in elements. Pass arrays as `&a[0]`. A declaration such as
`i32[2][3]` is an array of arrays; for matrices it is often simpler to keep an
`i32*` and index as `i * cols + j`.

### Dynamic memory

C functions from `stdlib.h` are available (`malloc`, `calloc`, `realloc`,
`free`, `memset`). `sizeof` is called like a function: `sizeof(Node)`,
`sizeof(i32)`.

```lua
cimport "stdlib.h"

fn alloc_ints(n: usize) -> i32* {
    local a: i32* = (i32*)malloc(n * sizeof(i32))
    if a == nil {
        return nil
    }
    for i = 0 until (i32)n {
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
`free((void*)s)`.

Standard library functions return heap-allocated strings. Release them with the
paired function:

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

### Structs

```lua
struct Vec2 {
    x: f32
    y: f32
}

fn scale(v: Vec2*, k: f32) {
    v->x *= k
    v->y *= k
}
```

Field access uses `.` for values and `->` for pointers. Structs are passed and
returned by value; pass large structs by pointer. There are no aggregate
initializers: assign fields individually or write a constructor.

Type aliases and forward declarations:

```lua
type Byte = u8
declare struct Node

struct Node {
    value: i32
    next: Node*
}
```

`declare struct` is required for self-referential structs. There is no `union`
or bit-field syntax; use C headers and casts when needed.

A C struct whose name includes `struct` (for example `struct stat`) is used with
that prefix:

```lua
cimport "sys/stat.h"

fn file_size(path: str) -> i64 {
    local st: struct stat
    if stat(path, &st) ~= 0 {
        return -1
    }
    return (i64)st.st_size
}
```

### NeiroG annotations

A function may carry `@ng("off")` or `@ng("auto")` before `fn` or
`declare fn`:

```lua
@ng("off")
fn legacy_wrapper(p: void*) -> i32 {
    // manual memory management
    return 0
}
```

The annotation is valid only on functions. See "NeiroG".

## Standard library

Modules are imported with `import "std/<name>"`. The implementation lives in
`std/` and is written in Zime.

### std/io

| Function | Purpose |
| :--- | :--- |
| `io_write(s) -> i32` | write a string to stdout, return byte count |
| `io_print(s)`, `io_println(s)` | print a string without/with newline |
| `io_eprint(s)`, `io_eprintln(s)` | same to stderr |
| `io_print_i32`, `io_println_i32`, `io_eprintln_i32` | 32-bit integers |
| `io_print_i64`, `io_println_i64` | 64-bit integers |
| `io_print_f64`, `io_println_f64` | floats (`%g`) |
| `io_flush()` | flush stdout |
| `io_read_line() -> str` | line up to `\n`, or `nil` at EOF |
| `io_read_all() -> str` | all of stdin |
| `io_prompt(text) -> str` | print a prompt and read a line |
| `io_free(s)` | free the string |

### std/fs

The module uses `vendor/flib` and works on Linux.

| Function | Purpose |
| :--- | :--- |
| `fs_exists(path) -> bool` | path exists |
| `fs_is_file(path)`, `fs_is_dir(path)` | object type |
| `fs_size(path) -> i64` | file size or `-1` |
| `fs_read(path) -> str` | read a file (`fs_free`) |
| `fs_write(path, text)`, `fs_append(path, text)` | write/append |
| `fs_copy(src, dst)`, `fs_move(src, dst)` | copy/move |
| `fs_remove(path)`, `fs_remove_dir(path)` | remove file/directory |
| `fs_mkdir(path)`, `fs_mkdir_p(path)` | create directory/parents |
| `fs_list(path) -> str` | directory listing (`fs_free`) |
| `fs_error() -> str` | last flib error |
| `fs_free(text)` | free the string |

### std/str

| Function | Purpose |
| :--- | :--- |
| `str_len(s) -> i32` | length |
| `str_eq(a, b) -> bool` | equality (handles `nil`) |
| `str_starts_with(s, p)`, `str_ends_with(s, p)` | prefix/suffix |
| `str_contains(s, sub)`, `str_index_of(s, sub) -> i32` | substring search |
| `str_clone(s) -> str` | copy |
| `str_slice(s, start, stop) -> str` | substring `[start, stop)` |
| `str_trim(s) -> str` | trim whitespace |
| `str_to_i32/i64/f64` | parse a number |
| `str_from_i32/i64/f64` | format a number |
| `str_free(s)` | free the string |

`StrBuf`:

| Function | Purpose |
| :--- | :--- |
| `strbuf_new() -> StrBuf` | create a buffer |
| `strbuf_reserve(b, extra)` | reserve space |
| `strbuf_append(b, s)`, `strbuf_append_len(b, s, n)` | append string/chunk |
| `strbuf_append_char(b, c)` | append a character |
| `strbuf_clear(b)` | clear |
| `strbuf_str(b) -> str` | temporary pointer; do not free |
| `strbuf_finish(b) -> str` | take the string (`str_free`) |
| `strbuf_free(b)` | free the buffer |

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
| `time_now_s()`, `time_now_ms()` | Unix seconds/milliseconds |
| `time_monotonic_ms()` | monotonic milliseconds |
| `time_sleep_ms(ms)`, `time_sleep_s(seconds)` | sleep |
| `time_format(fmt) -> str` | current time via `strftime` |
| `time_format_at(ts, fmt)`, `time_format_utc_at(ts, fmt)` | format a timestamp |
| `time_iso()`, `time_date()` | `YYYY-MM-DD HH:MM:SS` and `YYYY-MM-DD` |
| `time_free(s)` | free the string |

### std/args

| Function | Purpose |
| :--- | :--- |
| `args_new(argc, argv) -> Args` | create the parser |
| `args_free(a)` | free bookkeeping data |
| `args_program(a) -> str` | program name |
| `args_count(a) -> i32` | argument count without program name |
| `args_raw(a, index) -> str` | argument by index |
| `args_flag(a, name) -> bool` | flag present (`-v`) |
| `args_option(a, name, fallback) -> str` | value of `--name val` or `--name=val` |
| `args_option_i32/i64/f64(a, name, fallback)` | numeric options |
| `args_positional_count(a)`, `args_positional(a, index)` | positional arguments |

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

`linux_capture(command)` runs a shell command and reads its stdout and stderr
concurrently, returning a `LinuxRun`:

```lua
struct LinuxRun {
    exit_code: i32
    stdout: str
    stderr: str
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

## Building

### build.zime

`zime build` reads `build.zime` from the current directory. The format is
`key "value"` lines; comments start with `--`.

| Directive | Purpose | Default |
| :--- | :--- | :--- |
| `entry` | main `.zime` file | `main.zime` |
| `out` | output binary | `build/zime_out` |
| `target` | `linux` or `windows` | `linux` |
| `compiler`, `cc` | C compiler | `gcc`; `x86_64-w64-mingw32-gcc` for `windows` |
| `std` | C standard | `c23` |
| `include` | `-I` path | - |
| `csrc` | extra `.c` file | - |
| `lib` | static library | - |
| `define` | `-D` macro | - |
| `flag`, `cflag` | compiler flag | - |
| `ldflag` | linker flag | - |
| `pkg` | `pkg-config` package | - |
| `pkgconfig` | `pkg-config` command | `pkg-config` |
| `ng` | NeiroG mode: `off`, `auto`, `strict` | `off` |

`include`, `csrc`, `lib`, `define`, `flag`, `cflag`, `ldflag`, and `pkg` may be
repeated. Unknown keys are ignored; an invalid `target` stops the build:

```text
Unknown target: plan9 (expected linux or windows)
```

Compiler argument order: compiler, `-std=...`, `-static` for Windows,
`build/out.c`, `csrc`, `-I`, `-D`, `flag`, `lib`, `pkg-config --cflags --libs`
output, `ldflag`, `-o out`. If the generated code includes `flib.h` and no
paths were set, the `vendor/flib` include path and `libflib.a` are added
automatically; `math.h` causes `-lm` to be appended.

Repository root `build.zime`:

```lua
-- Example project configuration for examples/zfetch.
entry    "examples/zfetch/main.zime"
out      "build/zfetch"
target   "linux"
compiler "gcc"
std      "c23"
include  "vendor/flib/include"
lib      "vendor/flib/lib/libflib.a"
flag     "-O2"
ng       "off"
-- For a Windows cross-build use:
-- target   "windows"
-- compiler "x86_64-w64-mingw32-gcc"
```

### Windows cross-compilation

Install MinGW-w64:

```bash
sudo apt install mingw-w64
```

Set `target "windows"` in `build.zime`:

```lua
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
`compiler "i686-w64-mingw32-gcc"` for 32-bit Windows. `zime run` for a Windows
target only builds the binary and prints
`Windows target built: ... (run it with wine)`.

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

```lua
import "std/io"
import "std/windows"

fn main() -> i32 {
    local u: WinUname = win_uname()
    io_print("machine: ")
    io_println(u.machine)
    io_print("cpus: ")
    io_println_i32(win_cpu_count())
    win_uname_free(&u)

    local r: WinRun = win_capture("echo hello")
    io_print(r.out_text)
    local code: i32 = r.exit_code
    win_run_free(&r)
    return code
}
```

## C interoperability

`cimport "stdio.h"` inserts `#include <stdio.h>` into the generated C and
exposes the header's declarations. For Zime standard library functions,
`import "std/..."` is normally enough; `cimport` is for the C API and
third-party libraries.

| Zime | C23 | Use |
| :--- | :--- | :--- |
| `str` | `const char*` | strings and literals |
| `char*` | `char*` | mutable buffers (`malloc`, `fgets`) |
| `void*` | `void*` | `malloc`, `free`, `memcpy`, `memset` |
| `usize` | `size_t` | sizes in bytes |
| `struct stat` | `struct stat` | C structs without `typedef` |
| `FILE*` | `FILE*` | `fopen`, `fgets`, `fclose` |

Common cases:

* `free((void*)s)`: casting `str` (`const char*`) to `void*` avoids a compiler
  warning.
* `malloc((usize)n)`: cast the size to `usize` and the result to the desired
  pointer type.
* In variadic functions (`execl(..., (char*)nil)`), cast `nil` to the required
  pointer type.
* For arrays, pass the address of the first element: `pipe(&fds[0])`.
* For `printf` with 64-bit integers, cast to `(long long)` and use `%lld`.
* After `cimport "errno.h"`, `errno` is read as a variable;
  `strerror(errno)` returns the error text.

Reading the first line of a file through the C API:

```lua
cimport "stdio.h"
cimport "stdlib.h"
cimport "string.h"
cimport "errno.h"

fn read_first_line(path: str) -> str {
    local f: FILE* = fopen(path, "r")
    if f == nil {
        fprintf(stderr, "open %s: %s\n", path, strerror(errno))
        return nil
    }

    local buf: char* = (char*)malloc((usize)512)
    if buf == nil {
        fclose(f)
        return nil
    }

    if fgets(buf, 512, f) == nil {
        free(buf)
        fclose(f)
        return nil
    }

    fclose(f)
    return (str)buf
}

fn main() -> i32 {
    local line: str = read_first_line("data.txt")
    if line ~= nil {
        printf("%s", line)
        free((void*)line)
    }
    return 0
}
```

## NeiroG

NeiroG (NG) is an ownership analyser for C APIs. It does not change the runtime
or add a garbage collector. At compile time NG:

1. scans C headers from `include` and `pkg` and builds function contracts;
2. saves the contracts in `ng.contracts`;
3. analyses the AST and builds a cleanup plan in `build/ng/plan.txt`;
4. the code generator adds `__attribute__((cleanup(...)))` to local variables.

### Modes

| Mode | Behaviour |
| :--- | :--- |
| `off` | NG disabled (default) |
| `auto` | scan headers, analyse, insert cleanup |
| `strict` | same as `auto`, but a contract conflict stops the build |

Set the mode with `ng "..."` in `build.zime` or `--ng=...` on the command line.
Exclude a function from analysis:

```lua
@ng("off")
fn legacy_wrapper(p: void*) -> i32 {
    return 0
}
```

Strings `"off"` and `"auto"` are supported; the annotation goes only before a
function or prototype.

### Contracts

`ng.contracts` is a text file. Comments start with `#`; cache metadata is
written as `# meta ...`.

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

```lua
entry   "main.zime"
out     "build/ng_demo"
include "include"
csrc    "demo_buf.c"
ng      "auto"
```

`examples/ng/main.zime`:

```lua
cimport "stdio.h"
cimport "demo_buf.h"

-- NG inserts demo_buf_free automatically on every exit path.
fn report(a: i32, b: i32) -> i32 {
    local buf: DemoBuf* = demo_buf_new(a, b)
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

fn main() -> i32 {
    report(5, 10)
    report(-1, 7)
    return 0
}
```

Build and run:

```bash
cd examples/ng
../../bin/zime build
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

### examples/linux

Complete source of `examples/linux/main.zime`:

```lua
import "std/args"
import "std/io"
import "std/linux"
import "std/str"

fn print_kv(key: str, value: str) {
    io_print(key)
    io_print(": ")
    if value == nil {
        io_println("(none)")
    } else {
        io_println(value)
    }
}

fn main(argc: i32, argv: str*) -> i32 {
    local a: Args = args_new(argc, argv)
    local show_env: bool = args_flag(&a, "-e")
    local command: str = args_option(&a, "--run", nil)
    local env_name: str = args_positional(&a, 0)

    local u: LinuxUname = linux_uname()
    print_kv("sysname", u.sysname)
    print_kv("hostname", u.hostname)
    print_kv("release", u.release)
    print_kv("machine", u.machine)
    linux_uname_free(&u)

    io_print("pid: ")
    io_println_i32(linux_pid())
    io_print("cpus: ")
    io_println_i32(linux_cpu_count())

    local cwd: str = linux_cwd()
    print_kv("cwd", cwd)
    linux_free(cwd)

    if show_env {
        if env_name == nil {
            env_name = "PATH"
        }
        print_kv(env_name, linux_getenv(env_name))
    }

    if command != nil {
        local result: LinuxRun = linux_capture(command)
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
        local code: i32 = result.exit_code
        linux_run_free(&result)
        args_free(&a)
        return code
    }

    args_free(&a)
    return 0
}
```

```bash
./bin/zime run examples/linux/main.zime
./bin/zime run examples/linux/main.zime -e PATH
./bin/zime run examples/linux/main.zime --run "uname -a"
```

### examples/zfetch

`examples/zfetch/main.zime` uses `cimport` with the `flib` library, pointer
arithmetic, and explicit memory release:

```lua
cimport "stdio.h"
cimport "stdlib.h"
cimport "string.h"
cimport "flib.h"

fn print_os()
    if file_Exists("/etc/os-release") then
        local data: str = read_File("/etc/os-release")
        if data ~= nil then
            local p: str = strstr(data, "PRETTY_NAME=")
            if p ~= nil then
                local start: str = p + 12
                local endp: str = strchr(start, '\n')
                printf("OS     : ")
                if endp ~= nil then
                    printf("%.*s\n", (int)(endp - start), start)
                else
                    printf("%s\n", start)
                end
            else
                printf("OS     : Linux\n")
            end
            free((void*)data)
        end
    else
        printf("OS     : Unknown\n")
    end
end

fn print_uptime()
    if file_Exists("/proc/uptime") then
        local data: str = read_File("/proc/uptime")
        if data ~= nil then
            local secs: i32 = atoi(data)
            local hours: i32 = secs / 3600
            local mins: i32 = (secs - hours * 3600) / 60
            printf("Uptime : %dh %dm\n", hours, mins)
            free((void*)data)
        end
    end
end

fn main() -> i32
    local user: str = getenv("USER")
    local shell: str = getenv("SHELL")
    local term: str = getenv("TERM")

    printf("\n")
    printf("   ______     ")
    if user ~= nil then
        printf("%s\n", user)
    else
        printf("user\n")
    end
    printf("  |___  /     -----------\n")
    printf("     / /      ")
    print_os()
    printf("    / /__     ")
    print_uptime()
    printf("   /_____|    ")
    if shell ~= nil then
        printf("Shell  : %s\n", shell)
    else
        printf("Shell  : unknown\n")
    end
    printf("              ")
    if term ~= nil then
        printf("Term   : %s\n", term)
    else
        printf("Term   : unknown\n")
    end
    printf("\n")

    return 0
end
```

```bash
./bin/zime run examples/zfetch/main.zime
./bin/zime build
./build/zfetch
```

### Other examples

| File | Section |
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
  main.zime           CLI: __check, __ast, __transpile, NG delegation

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
  util.zime           string and file helpers
  build.zime          build configuration for bin/zime-ng

bootstrap/            C seed compiler (stage 0 only)
std/                  standard library in Zime
examples/             examples
bin/                  built zime and zime-ng binaries
```

Program pipeline:

1. `src/lexer.zime` splits source into tokens.
2. `src/parser.zime` builds the AST and expands `import`.
3. With NG enabled, `bin/zime-ng` runs `zime __ast`, scans contracts, analyses
   the AST, and writes `build/ng/plan.txt`.
4. `src/codegen.zime` emits `build/out.c`, applying the NG plan.
5. The selected C compiler builds `build/out.c` and `csrc` into `out`.

Bootstrap build (`make`):

1. `build/zime-boot` is built from `bootstrap/*.c`.
2. `build/zime-boot __transpile src/main.zime build/zime_main_gen.c`.
3. `bin/zime` is built from `build/zime_main_gen.c`.
4. `bin/zime` transpiles `src/ng/main.zime` into `src/ng/build/out.c`, which
   builds `bin/zime-ng`.

Self-hosting check:

```bash
make
./bin/zime __transpile src/main.zime build/self.c
diff build/zime_main_gen.c build/self.c
```

`bin/zime` handles `__check`, `__ast`, `__transpile`, and delegates `build`,
`run`, `check`, and `ng` to `bin/zime-ng`.

## Troubleshooting

* **`No file specified and build.zime not found`**: pass a file explicitly:
  `zime run main.zime` or `zime build main.zime`.
* **`Unknown target: ...`**: `target` accepts only `linux` and `windows`.
* **Program arguments are not reaching `main`**: separate them with `--` when
  running from `build.zime`: `zime run -- --name zime`.
* **`Unknown NeiroG mode`**: valid modes are `off`, `auto`, `strict`.
* **`fopen`/`malloc` results are not cleaned up**: enable `ng "auto"` or add a
  contract to `ng.contracts`; for functions with manual memory management use
  `@ng("off")`.
* **A string is not freed**: check the paired function in the "Dynamic memory"
  table.
* **`free` warns on `str`**: cast to `void*`: `free((void*)s)`.
* **A comment `--text` is parsed as an operator**: leave a space after `--` or
  use `//`.
* **A variable named `step` fails to declare**: `step` is reserved for `for`
  loops; use another name such as `stride`.
* **Windows build basics**: install `mingw-w64`, set `target "windows"`, and
  run the `.exe` under `wine`. `std/linux`, `std/fs`, and `vendor/flib` do not
  build for Windows.
* **`bin/zime-ng` is missing**: run `make` or install with `install.sh`.
* **`std/windows` does not build on Linux**: the module needs MinGW headers
  and `target "windows"` or `build-windows.sh`.

## See also

* [README (English)](../README.md) | [README (Russian)](../README.ru.md)
* [Example sources](../examples)
* [Standard library](../std)
* [VS Code extension](../editors/vscode)
* [MIT license](../LICENSE)
