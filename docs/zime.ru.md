# Zime

**Языки:** [English](zime.en.md) | Русский

Zime: компилируемый язык программирования с синтаксисом в духе Lua и
семантикой C23. Исходный код транспилируется в C и собирается системным
компилятором (`gcc`, MinGW). Сборщика мусора, виртуальной машины и глобальных
переменных нет; памятью управляет программа. Встроенный анализатор владения
NeiroG (NG) умеет добавлять очистку ресурсов C на этапе компиляции.

## Установка

### Готовый скрипт

```bash
curl -fsSL https://raw.githubusercontent.com/bulba2280/zime/main/install.sh | sh
```

Скрипт распаковывает репозиторий в `~/.local/share/zime`, собирает компилятор
(если есть `make` и `gcc`) и создаёт симлинк `~/.local/bin/zime`.

```bash
export PATH="$HOME/.local/bin:$PATH"
zime run main.zime
```

### Сборка из исходников

Требования: `gcc` с поддержкой `-std=c23`, `make`, `sh`. Библиотека
`vendor/flib/lib/libflib.a` уже лежит в репозитории.

```bash
make
./bin/zime run examples/import/main.zime
```

`make` собирает `bin/zime` и `bin/zime-ng`. Очистка:

```bash
make clean
```

`make clean` удаляет только генерируемые каталоги `build/` и `src/ng/build/`.

## Командная строка

| Команда | Назначение |
| :--- | :--- |
| `zime run [опции] [файл.zime] [аргументы...]` | собрать и запустить |
| `zime build [опции] [файл.zime]` | только собрать |
| `zime check [файл.zime]` | проверить синтаксис и семантику без сборки |
| `zime ng scan\|show\|verify` | работа с контрактами NeiroG |
| `zime __check <файл\|->` | внутренняя проверка; `-` читает stdin |
| `zime __ast <исходник> <out.sexpr>` | сериализовать AST |
| `zime __transpile <исходник> <out.c> [--plan файл] [--strict]` | только транспиляция |

Если файл не указан, `build`, `run` и `check` читают `build.zime` из текущего
каталога. Опция `--ng=off|auto|strict` перекрывает значение `ng` из
`build.zime` на один запуск.

```bash
zime run main.zime
zime build
zime run
zime check -
```

Аргументы запускаемой программы указываются после имени файла. При запуске
через `build.zime` их отделяет `--`:

```bash
zime run greet.zime --name zime file.txt
zime run -- --name zime file.txt
```

Минимальная программа:

```lua
import "std/io"

fn main() -> i32 {
    io_println("hello, world")
    return 0
}
```

`main` возвращает `i32` (код возврата процесса). `return 0` означает успех.
`main` может принимать `argc: i32, argv: str*`.

## Язык

### Комментарии и литералы

Комментарии бывают двух видов: `--` до конца строки и `//` до конца строки.
После `--` ставьте пробел (`-- комментарий`): `--имя` в выражении лексер может
разобрать как префиксный декремент.

```lua
local dec: i32 = 42
local hex: i32 = 0xFF
local bin: i32 = 0b1010
local oct: i32 = 0755
local flt: f64 = 1.5e-3
local chr: char = '\n'
local text: str = "hello\tworld\n"
```

* Целые: декада с суффиксами `u`, `U`, `l`, `L`, шестнадцатеричные `0x`,
  двоичные `0b`, восьмеричные с ведущим `0`.
* Вещественные: `3.14`, `.5`, `1e-5`, суффикс `f`.
* Строки и символы: экранирование как в C (`\n`, `\t`, `\\`, `\"`, `\0`,
  `\xNN`).
* Ключевые слова: `local fn if then else elseif while do for to until step
  return break continue end cimport import struct type declare and or not nil
  true false`.

### Типы

| Zime | C23 | Примечание |
| :--- | :--- | :--- |
| `i32`, `i64` | `int32_t`, `int64_t` | знаковые целые |
| `u32`, `u64`, `u8` | `uint32_t`, `uint64_t`, `uint8_t` | беззнаковые целые, байт |
| `f32`, `f64` | `float`, `double` | вещественные |
| `char` | `char` | символ/байт |
| `bool` | `bool` | `true`, `false` |
| `str` | `const char*` | неизменяемая строка с завершающим `\0` |
| `usize` | `size_t` | размер в байтах |
| `void` | `void` | отсутствие значения |

Указатель записывается звёздочкой после типа: `i32*`, `char*`, `void*`,
`str*`, `Node**`. Нулевой указатель: `nil` (в C генерируется `nullptr`).
Массив объявляется после имени: `local a: i32[10]`. Размер массива должен быть
константным выражением; границы не проверяются.

### Объявления и области видимости

```lua
local x: i32 = 10        // тип и инициализатор
local y = 20             // тип выводится
local buf: char[64]      // массив без инициализации
local p: Node* = nil     // указатель
local v: Vec2            // структура
```

Без типа `local` требует инициализатор. Массивы не инициализируются списком; заполняйте элементы по индексам. Глобальных переменных нет: состояние
передаётся через структуры и указатели. Переменная живёт до конца блока
`{ ... }` или `do ... end`.

### Операторы

* Арифметика: `+`, `-`, `*`, `/`, `%`, унарные `+` и `-`.
* Сравнения: `<`, `<=`, `>`, `>=`, `==`, `!=`, `~=` (синоним `!=`).
* Логика: `&&`/`and`, `||`/`or`, `!`/`not`; вычисление с коротким замыканием.
* Битовые: `&`, `|`, `^`, `~`, `<<`, `>>`.
* Присваивание: `=`, `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`,
  `>>=`, а также префиксные и постфиксные `++`/`--`.
* Тернарный оператор: `cond ? a : b`.
* Приведение типа: `(i32)x`, `(void*)p`, `(str)buf`.

Приоритет операторов (от высшего к низшему):

| Приоритет | Операторы | Ассоциативность |
| :--- | :--- | :--- |
| 1 | `()`, `[]`, `.`, `->`, постфиксные `++`, `--` | слева направо |
| 2 | `!`/`not`, `~`, унарные `+`, `-`, `&`, `*`, префиксные `++`/`--`, `(тип)` | справа налево |
| 3 | `*`, `/`, `%` | слева направо |
| 4 | `+`, `-` | слева направо |
| 5 | `<<`, `>>` | слева направо |
| 6 | `<`, `<=`, `>`, `>=` | слева направо |
| 7 | `==`, `!=`, `~=` | слева направо |
| 8 | `&` | слева направо |
| 9 | `^` | слева направо |
| 10 | `\|` | слева направо |
| 11 | `&&`, `and` | слева направо |
| 12 | `\|\|`, `or` | слева направо |
| 13 | `?:` | справа налево |
| 14 | `=` и составные присваивания | справа налево |

Целочисленное деление отбрасывает дробную часть. Для `f64` остаток берётся
через `math_fmod` из `std/math`.

### Управление потоком

Блоки можно оформлять двумя способами: фигурными скобками или словами
`then`/`do`/`end`. Смешивать стили в одном блоке нельзя. Точка с запятой
необязательна.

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

В стиле `end`:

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

`until` исключает верхнюю границу, `to` включает её. Шаг задаётся `step`
(по умолчанию 1) и может быть отрицательным; переменная цикла может иметь
тип:

```lua
for i = 0 to 10 step 2 { ... }
for i: i32 = 10 to 0 step -1 { ... }
```

`break` прерывает цикл, `continue` переходит к следующей итерации. `switch` и
`goto` отсутствуют; используйте `if`/`elseif` или ранний `return`.

### Функции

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

Без `-> тип` функция возвращает `void`. Параметр без типа считается `i32`,
но явные типы предпочтительны.

Функцию, определённую ниже в том же файле, нужно предварительно объявить:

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

Аргументы передаются по значению. Чтобы изменить переменную вызывающего кода,
передайте её адрес:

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

### Модули и импорт

`import "путь"` подключает другой `.zime`-файл; расширение можно не указывать.
Все объявления верхнего уровня импортированного файла становятся доступны в
текущем. Повторный и циклический импорт безопасны: файл подключается один раз.

Поиск идёт в таком порядке:

1. каталог импортирующего файла;
2. текущий рабочий каталог;
3. каталог установки Zime (`ZIME_HOME` или каталог рядом с `bin/zime`).

Пример `examples/import/math.zime`:

```lua
fn add(a: i32, b: i32) -> i32
    return a + b
end
```

Пример `examples/import/main.zime`:

```lua
import "math"
cimport "stdio.h"

fn main() -> i32
    printf("%d\n", add(2, 3))
    return 0
end
```

`cimport "заголовок.h"` подключает C-заголовок (`#include <...>`) и открывает
его объявления. См. раздел «Взаимодействие с C».

### Указатели и массивы

`&` берёт адрес, `*` разыменовывает указатель. В выражении имя массива
превращается в указатель на первый элемент; `a[i]` эквивалентно `*(a + i)`.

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
// вызов: sum(&nums[0], 4)
```

Указатель сдвигается на элементы своего типа, разность указателей измеряется
в элементах. При передаче массива в функцию передавайте `&a[0]`. Массивы
объявлений вроде `i32[2][3]` являются массивом массивов; для матриц проще
хранить `i32*` и считать индекс как `i * cols + j`.

### Динамическая память

Доступны функции C из `stdlib.h` (`malloc`, `calloc`, `realloc`, `free`,
`memset`). `sizeof` вызывается как функция: `sizeof(Node)`, `sizeof(i32)`.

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

Правила:

* проверяйте `nil` после `malloc`/`calloc`/`realloc`;
* каждому успешному `malloc` соответствует один `free`;
* если `realloc` вернул `nil`, старый указатель нужно освободить;
* не возвращайте указатель на локальный массив;
* не освобождайте один указатель дважды.

Тип `str` соответствует `const char*`, поэтому для `free` нужен явный каст:
`free((void*)s)`.

Функции стандартной библиотеки возвращают строки в куче. Освобождайте их
парной функцией:

| Источник | Освобождение |
| :--- | :--- |
| `io_read_line`, `io_read_all`, `io_prompt` | `io_free` |
| `fs_read`, `fs_list` | `fs_free` |
| `str_clone`, `str_slice`, `str_trim`, `str_from_*` | `str_free` |
| `time_format*`, `time_iso`, `time_date` | `time_free` |
| `linux_cwd`, `linux_fd_read`, `linux_fd_read_all` | `linux_free` |
| поля `LinuxUname` из `linux_uname` | `linux_uname_free` |
| результат `linux_capture` | `linux_run_free` |
| `win_cwd`, `win_error`, `win_fd_read`, `win_fd_read_all` | `win_free` |
| поля `WinUname` из `win_uname` | `win_uname_free` |
| результат `win_capture` | `win_run_free` |
| `strbuf_new` | `strbuf_free` или `strbuf_finish` + `str_free` |

Все `*_free` безопасно принимают `nil`. Указатели, возвращённые `getenv`
(`linux_getenv`, `win_getenv`), `linux_error` и `fs_error`, принадлежат
библиотеке и не освобождаются.

### Структуры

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

Доступ к полю значения: `.`; к полю указателя: `->`. Структуры передаются
и возвращаются по значению; большие структуры передавайте по указателю.
Агрегатных инициализаторов нет: поля присваиваются по одному или в
конструкторе.

Псевдонимы типов и предварительные объявления:

```lua
type Byte = u8
declare struct Node

struct Node {
    value: i32
    next: Node*
}
```

`declare struct` нужен для самоссылающихся структур. `union` и битовых полей в
языке нет; используйте C-заголовки и приведение типов.

Структура из C-заголовка, имя которой содержит `struct` (например,
`struct stat`), используется с этим префиксом:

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

### Аннотации NeiroG

Перед `fn` или `declare fn` можно поставить `@ng("off")` или `@ng("auto")`:

```lua
@ng("off")
fn legacy_wrapper(p: void*) -> i32 {
    // ручное управление памятью
    return 0
}
```

Аннотация допустима только на функциях. Подробности в разделе «NeiroG».

## Стандартная библиотека

Модули подключаются через `import "std/<имя>"`. Реализация лежит в `std/` и
написана на Zime.

### std/io

| Функция | Назначение |
| :--- | :--- |
| `io_write(s) -> i32` | записать строку в stdout, вернуть число байт |
| `io_print(s)`, `io_println(s)` | вывод строки без/с переводом строки |
| `io_eprint(s)`, `io_eprintln(s)` | то же в stderr |
| `io_print_i32`, `io_println_i32`, `io_eprintln_i32` | целые `i32` |
| `io_print_i64`, `io_println_i64` | целые `i64` |
| `io_print_f64`, `io_println_f64` | вещественные (`%g`) |
| `io_flush()` | сбросить stdout |
| `io_read_line() -> str` | строка до `\n`, `nil` в конце ввода |
| `io_read_all() -> str` | весь stdin |
| `io_prompt(text) -> str` | напечатать подсказку и прочитать строку |
| `io_free(s)` | освободить строку |

### std/fs

Модуль опирается на `vendor/flib` и работает на Linux.

| Функция | Назначение |
| :--- | :--- |
| `fs_exists(path) -> bool` | путь существует |
| `fs_is_file(path)`, `fs_is_dir(path)` | тип объекта |
| `fs_size(path) -> i64` | размер файла или `-1` |
| `fs_read(path) -> str` | прочитать файл (`fs_free`) |
| `fs_write(path, text)`, `fs_append(path, text)` | записать/дописать |
| `fs_copy(src, dst)`, `fs_move(src, dst)` | копировать/переместить |
| `fs_remove(path)`, `fs_remove_dir(path)` | удалить файл/каталог |
| `fs_mkdir(path)`, `fs_mkdir_p(path)` | создать каталог/родительские |
| `fs_list(path) -> str` | список каталога (`fs_free`) |
| `fs_error() -> str` | последняя ошибка flib |
| `fs_free(text)` | освободить строку |

### std/str

| Функция | Назначение |
| :--- | :--- |
| `str_len(s) -> i32` | длина |
| `str_eq(a, b) -> bool` | сравнение (учитывает `nil`) |
| `str_starts_with(s, p)`, `str_ends_with(s, p)` | префикс/суффикс |
| `str_contains(s, sub)`, `str_index_of(s, sub) -> i32` | поиск подстроки |
| `str_clone(s) -> str` | копия |
| `str_slice(s, start, stop) -> str` | подстрока `[start, stop)` |
| `str_trim(s) -> str` | обрезать пробельные символы |
| `str_to_i32/i64/f64` | разобрать число |
| `str_from_i32/i64/f64` | число в строку |
| `str_free(s)` | освободить строку |

`StrBuf`:

| Функция | Назначение |
| :--- | :--- |
| `strbuf_new() -> StrBuf` | создать буфер |
| `strbuf_reserve(b, extra)` | зарезервировать место |
| `strbuf_append(b, s)`, `strbuf_append_len(b, s, n)` | дописать строку/фрагмент |
| `strbuf_append_char(b, c)` | дописать символ |
| `strbuf_clear(b)` | очистить |
| `strbuf_str(b) -> str` | временный указатель, не освобождать |
| `strbuf_finish(b) -> str` | забрать строку (`str_free`) |
| `strbuf_free(b)` | освободить буфер |

### std/math

Константы: `math_pi()`, `math_e()`.

Целые: `math_abs_i32`, `math_min_i32`, `math_max_i32`, `math_clamp_i32`.

Вещественные: `math_abs_f64`, `math_min_f64`, `math_max_f64`,
`math_clamp_f64`, `math_sqrt`, `math_pow`, `math_sin`, `math_cos`, `math_tan`,
`math_asin`, `math_acos`, `math_atan`, `math_atan2`, `math_exp`, `math_log`,
`math_log10`, `math_floor`, `math_ceil`, `math_round`, `math_fmod`.

При использовании модуля сборщик автоматически добавляет `-lm`.

### std/time

| Функция | Назначение |
| :--- | :--- |
| `time_now_s()`, `time_now_ms()` | время Unix в секундах/миллисекундах |
| `time_monotonic_ms()` | монотонные миллисекунды |
| `time_sleep_ms(ms)`, `time_sleep_s(seconds)` | пауза |
| `time_format(fmt) -> str` | текущее время по шаблону `strftime` |
| `time_format_at(ts, fmt)`, `time_format_utc_at(ts, fmt)` | форматирование метки времени |
| `time_iso()`, `time_date()` | `YYYY-MM-DD HH:MM:SS` и `YYYY-MM-DD` |
| `time_free(s)` | освободить строку |

### std/args

| Функция | Назначение |
| :--- | :--- |
| `args_new(argc, argv) -> Args` | создать разборщик |
| `args_free(a)` | освободить служебные данные |
| `args_program(a) -> str` | имя программы |
| `args_count(a) -> i32` | число аргументов без имени программы |
| `args_raw(a, index) -> str` | аргумент по индексу |
| `args_flag(a, name) -> bool` | наличие флага (`-v`) |
| `args_option(a, name, fallback) -> str` | значение `--name val` или `--name=val` |
| `args_option_i32/i64/f64(a, name, fallback)` | числовые опции |
| `args_positional_count(a)`, `args_positional(a, index)` | позиционные аргументы |

Использованные опции и флаги исключаются из позиционных аргументов:
`args_positional` возвращает оставшиеся слова, не начинающиеся с `-`.

### std/linux

Тонкие обёртки над POSIX:

* система: `linux_pid`, `linux_ppid`, `linux_uid`, `linux_euid`, `linux_gid`,
  `linux_egid`, `linux_cpu_count`, `linux_page_size`, `linux_isatty`,
  `linux_exit`, `linux_errno`, `linux_error`;
* окружение и каталоги: `linux_getenv`, `linux_setenv`, `linux_unsetenv`,
  `linux_cwd`, `linux_chdir`, `linux_uname`, `linux_uname_free`;
* сигналы: `linux_sigterm`, `linux_sigkill`, `linux_sigint`, `linux_sigpipe`,
  `linux_sighup`, `linux_sigusr1`, `linux_sigusr2`, `linux_sigchld`,
  `linux_sigstop`, `linux_sigcont`, `linux_signal_ignore`,
  `linux_signal_default`, `linux_kill`, `linux_raise`;
* дескрипторы и каналы: `linux_pipe`, `linux_pipe_close`, `linux_open_read`,
  `linux_open_write`, `linux_open_append`, `linux_close`, `linux_dup`,
  `linux_dup2`, `linux_fd_read`, `linux_fd_read_all`, `linux_fd_write`,
  `linux_fd_write_len`, `linux_fd_readable`;
* процессы: `linux_fork`, `linux_exec`, `linux_execp`, `linux_exec_wait`,
  `linux_execvp_wait`, `linux_shell`, `linux_shell_async`, `linux_wait_pid`,
  `linux_capture`.

`linux_capture(command)` запускает shell-команду и одновременно читает её
stdout и stderr, возвращая `LinuxRun`:

```lua
struct LinuxRun {
    exit_code: i32
    stdout: str
    stderr: str
}
```

Освобождайте через `linux_run_free(&r)`. Строки, полученные из `linux_cwd`,
`linux_fd_read` и `linux_fd_read_all`, освобождаются через `linux_free`.
Указатели из `linux_getenv` и `linux_error` принадлежат библиотеке и не
освобождаются; поля `LinuxUname` освобождает `linux_uname_free`.

### std/windows

Аналогичен `std/linux`, но использует Win32 API. Требует сборки с
`target "windows"` или `build-windows.sh`.

* типы: `WinPipe`, `WinRun` (`exit_code`, `out_text`, `err_text`), `WinUname`
  (`sysname`, `hostname`, `release`, `version`, `machine`);
* система: `win_pid`, `win_ppid`, `win_cpu_count`, `win_page_size`,
  `win_isatty`, `win_exit`, `win_last_error`, `win_error`, `win_free`;
* окружение и каталоги: `win_getenv`, `win_setenv`, `win_unsetenv`, `win_cwd`,
  `win_chdir`, `win_uname`, `win_uname_free`;
* сигналы: `win_sigint`, `win_sigterm`, `win_sigbreak`, `win_sigabrt`,
  `win_sigfpe`, `win_sigill`, `win_sigsegv`, `win_signal_ignore`,
  `win_signal_default`, `win_raise`, `win_kill`;
* дескрипторы и каналы: `win_pipe`, `win_pipe_close`, `win_open_read`,
  `win_open_write`, `win_open_append`, `win_close`, `win_dup`, `win_dup2`,
  `win_fd_read`, `win_fd_read_all`, `win_fd_write`, `win_fd_write_len`,
  `win_fd_readable`;
* процессы: `win_exec`, `win_execp`, `win_shell`, `win_shell_async`,
  `win_exec_wait`, `win_execvp_wait`, `win_wait_pid`, `win_capture`,
  `win_run_free`.

`win_getenv` возвращает указатель, принадлежащий библиотеке. Строки из
`win_cwd`, `win_error`, `win_fd_read` и `win_fd_read_all` освобождаются через
`win_free`; поля `WinUname` освобождает `win_uname_free`, результат `win_capture`
освобождает `win_run_free`.

### std/neural

Внутренний нейроклассификатор для `bin/zime-ng`; напрямую в программах не
используется. Веса лежат в `std/neural_ng.weights`.

## Сборка

### build.zime

`zime build` читает `build.zime` из текущего каталога. Формат: строки
`ключ "значение"`, комментарии начинаются с `--`.

| Директива | Назначение | По умолчанию |
| :--- | :--- | :--- |
| `entry` | главный `.zime`-файл | `main.zime` |
| `out` | путь к бинарнику | `build/zime_out` |
| `target` | `linux` или `windows` | `linux` |
| `compiler`, `cc` | C-компилятор | `gcc`; для `windows`: `x86_64-w64-mingw32-gcc` |
| `std` | стандарт C | `c23` |
| `include` | путь `-I` | - |
| `csrc` | дополнительный `.c`-файл | - |
| `lib` | статическая библиотека | - |
| `define` | макрос `-D` | - |
| `flag`, `cflag` | флаг компилятора | - |
| `ldflag` | флаг линковки | - |
| `pkg` | пакет `pkg-config` | - |
| `pkgconfig` | команда `pkg-config` | `pkg-config` |
| `ng` | режим NeiroG: `off`, `auto`, `strict` | `off` |

`include`, `csrc`, `lib`, `define`, `flag`, `cflag`, `ldflag` и `pkg` можно
указывать несколько раз. Неизвестные ключи игнорируются; неверный `target`
останавливает сборку:

```text
Unknown target: plan9 (expected linux or windows)
```

Порядок аргументов компилятора: компилятор, `-std=...`, `-static` для Windows,
`build/out.c`, `csrc`, `-I`, `-D`, `flag`, `lib`, вывод `pkg-config --cflags
--libs`, `ldflag`, `-o out`. При наличии `flib.h` в сгенерированном коде
автоматически добавляются путь и `libflib.a` из `vendor/flib`, если они не
заданы; при наличии `math.h` добавляется `-lm`.

Корневой `build.zime` репозитория:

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

### Кросс-сборка для Windows

Установите MinGW-w64:

```bash
sudo apt install mingw-w64
```

Укажите `target "windows"` в `build.zime`:

```lua
entry  "main.zime"
out    "build/app"
target "windows"
```

```bash
./bin/zime build
wine build/app.exe
```

Для `target "windows"` сборщик:

* выбирает `x86_64-w64-mingw32-gcc`, если `compiler`/`cc` не задан;
* добавляет `-static`, если его нет в `flag` или `ldflag`;
* дописывает `.exe` к `out`.

Другой компилятор задаётся явно, например
`compiler "i686-w64-mingw32-gcc"` для 32-битной Windows. `zime run` для
Windows-цели только собирает бинарник и выводит
`Windows target built: ... (run it with wine)`.

Без `build.zime` используется отдельный скрипт:

```bash
./build-windows.sh main.zime app.exe
./build-windows.sh main.zime app.exe -lws2_32
```

`build-windows.sh` вызывает `x86_64-w64-mingw32-gcc` (переопределяется
переменной `ZIME_MINGW_CC`) с `-std=c23 -O2 -static`, транспилируя исходник во
временный каталог. Если имя `.exe` не указано, оно выводится из имени
исходника.

Пример программы для Windows:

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

## Взаимодействие с C

`cimport "stdio.h"` вставляет `#include <stdio.h>` в сгенерированный C и
открывает объявления заголовка. Для функций стандартной библиотеки Zime
обычно достаточно `import "std/..."`; `cimport` нужен для C API и сторонних
библиотек.

| Zime | C23 | Использование |
| :--- | :--- | :--- |
| `str` | `const char*` | строки и литералы |
| `char*` | `char*` | изменяемые буферы (`malloc`, `fgets`) |
| `void*` | `void*` | `malloc`, `free`, `memcpy`, `memset` |
| `usize` | `size_t` | размеры в байтах |
| `struct stat` | `struct stat` | C-структуры без `typedef` |
| `FILE*` | `FILE*` | `fopen`, `fgets`, `fclose` |

Частые случаи:

* `free((void*)s)`: для `str` (`const char*`) каст к `void*` убирает
  предупреждение компилятора.
* `malloc((usize)n)`: приводите размер к `usize`, результат к нужному типу
  указателя.
* В variadic-функциях (`execl(..., (char*)nil)`) приводите `nil` к нужному
  типу указателя.
* Для массива передавайте адрес первого элемента: `pipe(&fds[0])`.
* Для `printf` с 64-битными целыми используйте `(long long)` и `%lld`.
* `errno` после `cimport "errno.h"` читается как переменная;
  `strerror(errno)` возвращает текст ошибки.

Чтение первой строки файла через C API:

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

NeiroG (NG) это анализатор владения для C API. Он не меняет рантайм и не
добавляет сборщик мусора. На этапе компиляции NG:

1. сканирует C-заголовки из `include` и `pkg` и строит контракты функций;
2. сохраняет контракты в `ng.contracts`;
3. анализирует AST и строит план очистки `build/ng/plan.txt`;
4. кодогенератор добавляет локальным переменным атрибут
   `__attribute__((cleanup(...)))`.

### Режимы

| Режим | Поведение |
| :--- | :--- |
| `off` | NG выключен (по умолчанию) |
| `auto` | скан заголовков, анализ и вставка очистки |
| `strict` | то же, но конфликт контрактов останавливает сборку |

Режим задаётся `ng "..."` в `build.zime` или `--ng=...` в командной строке.
Функцию можно исключить из анализа:

```lua
@ng("off")
fn legacy_wrapper(p: void*) -> i32 {
    return 0
}
```

Поддерживаются строки `"off"` и `"auto"`; аннотация ставится только перед
функцией или прототипом.

### Контракты

Файл `ng.contracts` имеет текстовый формат. Комментарии начинаются с `#`; метаданные кэша
записываются строками `# meta ...`.

```text
malloc = alloc -> free, nullable
fopen = alloc -> fclose, nullable
fclose = consumes(0)
free = consumes(0)
gtk_container_add = sinks(1)
strlen = borrows(0)
strstr = returns_borrowed, borrows(0)
```

| Форма | Значение |
| :--- | :--- |
| `alloc -> free_fn, nullable` | возвращает новый ресурс; освобождается `free_fn`; результат может быть `nil` |
| `consumes(n)` | забирает владение аргументом `n` |
| `sinks(n)` | поглощает аргумент `n` (например, контейнер) |
| `borrows(n)` | только читает аргумент `n` |
| `returns_borrowed` | результат заимствован и не освобождается |

Несколько правил для одной функции перечисляются через запятую. `nullable`
можно указывать вместе с `returns_borrowed`/`borrows`/`sinks`, если функция
возвращает `nil`. Правила можно дописывать вручную; NG загружает их при
следующем запуске.

### Команды и кэш

```bash
zime ng scan   [--build build.zime] [--out ng.contracts] [--if-needed]
zime ng show   [--file ng.contracts]
zime ng verify [--file ng.contracts] [--quiet] [функция ...]
```

* `scan` сканирует заголовки и записывает `ng.contracts`. Если файл свежий
  (совпадают `build_mtime`, `headers_mtime`, `headers_hash`,
  `header_count`), сканирование пропускается; `--if-needed` включает эту
  проверку явно.
* `show` печатает контракты в читаемом виде.
* `verify` собирает ASan/LSan-пробы для выбранных функций и помечает контракт
  `verified` или `conflict`. В режиме `strict` конфликт останавливает сборку.

Метаданные в начале `ng.contracts`:

```text
# zime ng contracts
# meta build_mtime 1798273275453428657
# meta headers_mtime 1798273275450950302
# meta headers_hash 4286556760818272695
# meta header_count 990
```

`verify` сохраняет статус в строке контракта (`# verified` или `# conflict`).

### Нейросетевой fallback

Если эвристики по имени и сигнатуре не дали ответа, NG использует небольшой
нейроклассификатор. Он предсказывает категорию (`alloc` с вероятной
free-функцией, `sink`, `borrow`, `consume` или «неизвестно»).

* веса: `std/neural_ng.weights`, реализация: `std/neural.zime`;
* обучение: `src/ng/neural_train.zime`;
* предсказание применяется только при уверенности выше `0.80`;
* детерминированные правила и `@ng("off")` всегда имеют приоритет.

Нейросеть работает только на этапе анализа и не попадает в сгенерированный C.

### Ограничения

* NG консервативен: ручной `free`, явная передача владения, `consumes` и
  `sinks` обрабатываются осторожно, чтобы не вставить двойное освобождение.
* Автоматическая очистка рассчитана на локальные переменные-указатели.
  Массивы, циклические структуры и владение внутри структур глубоко не
  анализируются.
* Если функция управляет памятью сама, отключите анализ через `@ng("off")` или
  `ng "off"` для всего проекта.

### Пример: examples/ng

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

Сборка и запуск:

```bash
cd examples/ng
../../bin/zime build
./build/ng_demo
```

Вывод:

```text
[lib] demo_buf_new(5, 10)
report: sum = 15
[lib] demo_buf_free(a=5, b=10)
[lib] demo_buf_new(-1, 7)
report: invalid input, leaving early
[lib] demo_buf_free(a=-1, b=7)
```

NG выводит правила по имени и сигнатуре:

```text
demo_buf_new = alloc -> demo_buf_free, nullable
demo_buf_free = consumes(0)
demo_buf_push = sinks(0)
```

В сгенерированном `build/out.c` появляются вспомогательная функция и атрибут `cleanup`:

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

План анализа `build/ng/plan.txt`:

```text
cleanup report buf demo_buf_free
```

Проверка:

```bash
grep -n "cleanup(_ng_demo_buf_free)" build/out.c
cat build/ng/plan.txt
```

В `main.zime` нет вызовов `demo_buf_free`, но буфер освобождается и при обычном
возврате `report(5, 10)`, и при раннем возврате в `report(-1, 7)`.

## Примеры

### examples/linux

Полный исходник `examples/linux/main.zime`:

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

`examples/zfetch/main.zime` использует `cimport` библиотеки `flib`, указательную
арифметику и явное освобождение памяти:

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

### Остальные примеры

| Файл | Раздел |
| :--- | :--- |
| `examples/import/main.zime`, `examples/import/math.zime` | «Модули и импорт» |
| `examples/linux/main.zime` | «Примеры: examples/linux» |
| `examples/zfetch/main.zime` | «Примеры: examples/zfetch» |
| `examples/ng/main.zime`, `build.zime`, `include/demo_buf.h`, `demo_buf.c` | «NeiroG: examples/ng» |
| `build.zime` | «Сборка: build.zime» |

## Устройство компилятора

```text
src/                  ядро компилятора на Zime
  lexer.zime          лексер
  parser.zime         парсер, AST, импорт модулей
  codegen.zime        генерация C23, атрибуты cleanup
  paths.zime          поиск ZIME_HOME и путей
  zng_plan.zime       план NG для кодогенератора
  ng_ast_bridge.zime  сериализация AST в S-выражения
  main.zime           CLI: __check, __ast, __transpile и делегирование в NG

src/ng/               self-hosted фронтенд сборки и NG
  main.zime           CLI build/run/check/ng
  driver.zime         сборка проекта, вызовы компилятора
  config.zime         разбор build.zime и команда компиляции
  scan.zime           сканирование заголовков и эвристики контрактов
  contracts.zime      формат ng.contracts
  analyze.zime        анализ AST и план очистки
  verify.zime         ASan/LSan-пробы (ng verify)
  ast.zime            разбор S-выражений AST
  neural_ng.zime      применение нейропредсказаний
  neural_train.zime   обучение весов
  util.zime           строковые и файловые утилиты
  build.zime          конфигурация сборки bin/zime-ng

bootstrap/            C seed компилятора (только stage 0)
std/                  стандартная библиотека на Zime
examples/             примеры
bin/                  собранные zime и zime-ng
```

Путь программы:

1. `src/lexer.zime` разбивает исходник на токены.
2. `src/parser.zime` строит AST и раскрывает `import`.
3. При включённом NG `bin/zime-ng` вызывает `zime __ast`, сканирует контракты,
   анализирует AST и пишет `build/ng/plan.txt`.
4. `src/codegen.zime` генерирует `build/out.c`, применяя план NG.
5. Выбранный C-компилятор собирает `build/out.c` и `csrc` в `out`.

Сборка с нуля (`make`):

1. Из `bootstrap/*.c` собирается `build/zime-boot`.
2. `build/zime-boot __transpile src/main.zime build/zime_main_gen.c`.
3. Из `build/zime_main_gen.c` собирается `bin/zime`.
4. `bin/zime` транспилирует `src/ng/main.zime` в `src/ng/build/out.c`, из него
   собирается `bin/zime-ng`.

Проверка self-hosting:

```bash
make
./bin/zime __transpile src/main.zime build/self.c
diff build/zime_main_gen.c build/self.c
```

`bin/zime` обрабатывает `__check`, `__ast`, `__transpile` и делегирует
`build`, `run`, `check`, `ng` в `bin/zime-ng`.

## Решение проблем

* **`No file specified and build.zime not found`**: передайте файл явно:
  `zime run main.zime` или `zime build main.zime`.
* **`Unknown target: ...`**: в `target` допустимы только `linux` и `windows`.
* **Аргументы программы не доходят до `main`**: при запуске через
  `build.zime` отделите их от команды: `zime run -- --name zime`.
* **`Unknown NeiroG mode`**: допустимы `off`, `auto`, `strict`.
* **`fopen`/`malloc` без очистки**: включите `ng "auto"` или задайте контракт
  в `ng.contracts`; для функций с ручным управлением памятью используйте
  `@ng("off")`.
* **Строка не освобождается**: проверьте парную функцию в таблице раздела
  «Динамическая память».
* **`free` на `str` предупреждает**: приводите к `void*`:
  `free((void*)s)`.
* **Комментарий `--текст` разобран как оператор**: после `--` нужен пробел
  или используйте `//`.
* **Переменная `step` не объявляется**: `step` зарезервировано для циклов
  `for`; используйте другое имя, например `stride`.
* **Минимум для Windows**: установите `mingw-w64`, задайте
  `target "windows"` и запускайте `.exe` через `wine`. `std/linux`, `std/fs`
  и `vendor/flib` не собираются под Windows.
* **`bin/zime-ng` отсутствует**: выполните `make` или установите компилятор
  скриптом `install.sh`.
* **`std/windows` не собирается под Linux**: модуль требует MinGW-заголовков
  и `target "windows"` или `build-windows.sh`.

## См. также

* [README (русский)](../README.ru.md) | [README (English)](../README.md)
* [Исходники примеров](../examples)
* [Стандартная библиотека](../std)
* [Расширение VS Code](../editors/vscode)
* [Лицензия MIT](../LICENSE)
