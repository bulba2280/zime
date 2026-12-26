<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/zime-white.svg">
    <img src="assets/zime.svg" alt="zime" width="180">
  </picture>
</p>

<h1 align="center"><em>zime-lang</em></h1>

<h2 align="center"><em>Небольшой компилируемый язык с синтаксисом в духе Lua. Транспилируется в C и собирается нативным компилятором.</em></h2>

<p align="center">
  <a href="README.md"><img src="https://img.shields.io/badge/English-2ea44f?style=for-the-badge" alt="English"></a>
  <a href="README.ru.md"><img src="https://img.shields.io/badge/Русский-blue?style=for-the-badge" alt="Русский"></a>
</p>

<p align="center">
  <a href="https://github.com/bulba2280/zime/releases"><img src="https://img.shields.io/badge/Скачать-Релизы-2ea44f?style=for-the-badge" alt="Скачать"></a>
  <a href="https://bulba2280.github.io/zime/ru.html"><img src="https://img.shields.io/badge/Документация-Сайт-blue?style=for-the-badge" alt="Документация"></a>
  <a href="https://github.com/bulba2280/zime/blob/main/LICENSE"><img src="https://img.shields.io/badge/Лицензия-MIT-yellow?style=for-the-badge" alt="Лицензия"></a>
</p>

<h1 align="center"><em>Установка</em></h1>

```
curl -fsSL https://raw.githubusercontent.com/bulba2280/zime/main/install.sh | sh
```

Скачивает zime в `~/.local/share/zime` и создаёт команду `~/.local/bin/zime`.
После этого можно запускать `.zime` из любой папки:

```
zime run main.zime
```

Документация: [русский](https://bulba2280.github.io/zime/ru.html),
[английский](https://bulba2280.github.io/zime/)
(исходники: [русский](docs/zime.ru.md), [английский](docs/zime.en.md)).

<h1 align="center"><em>Структура</em></h1>

```
src/            исходники компилятора на Zime (парсер/AST, лексер, кодоген, NG, CLI)
bootstrap/      C seed-компилятор, нужный только для сборки build/zime-boot
src/ng/         self-hosted NeiroG и build/CLI фронтенд на Zime
vendor/flib/    C-библиотека flib: заголовок и статическая библиотека
bin/            собранные компилятор zime и фронтенд zime-ng
examples/       примеры на zime
std/            стандартная библиотека на zime
docs/           статический сайт документации на русском и английском
editors/vscode/ расширение VS Code: подсветка, иконка, подсказки и проверка
assets/         логотип zime в SVG и PNG
build/          сгенерированный C и собранные программы
Makefile
build.zime      конфигурация сборки примера
build-windows.sh кросс-сборка программы на Zime в Windows .exe через MinGW
compile_flags.txt
install.sh      скрипт установки
```

<h1 align="center"><em>Сборка</em></h1>

```
make
```

<h2 align="center"><em>Собрать пример из build.zime</em></h2>

```
./bin/zime build
```

<h2 align="center"><em>Собрать и запустить</em></h2>

```
./bin/zime run
```

<h2 align="center"><em>Запустить произвольный файл</em></h2>

```
./bin/zime run examples/zfetch/main.zime
```

<h2 align="center"><em>Аргументы программы</em></h2>

Аргументы после файла передаются программе. Для точки входа из
`build.zime` аргументы указываются после `--`:

```
./bin/zime run main.zime --name zime file.txt
./bin/zime run -- --name zime file.txt
```

`main` может принимать `argc` и `argv`:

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

<h2 align="center"><em>Проверить синтаксис и семантику без сборки</em></h2>

```
./bin/zime check examples/zfetch/main.zime
```

<h2 align="center"><em>Кросс-сборка под Windows</em></h2>

Программы на Zime можно кросс-компилировать на Linux в нативный Windows
`.exe` через MinGW-w64. Укажите `target "windows"` в `build.zime`:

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

`target "windows"` выбирает `x86_64-w64-mingw32-gcc`, добавляет `-static` и
дописывает `.exe` к `out`. Другой компилятор можно задать через `compiler`
(или `cc`), например `compiler "i686-w64-mingw32-gcc"` для 32-битной
Windows. Отдельный скрипт `./build-windows.sh main.zime app.exe` работает
без `build.zime`. `std/windows.zime` даёт обёртки над Win32 API;
`std/linux`, `std/fs` и `vendor/flib` работают только под Linux.

<h2 align="center"><em>Анализ владения NeiroG</em></h2>

NeiroG (NG) добавляет compile-time анализ владения для C API, не меняя
рантайм сгенерированного C. Режимы: `off`, `auto`, `strict`; задаются через
`ng "auto"` в `build.zime` или `--ng=...` в командной строке. Функцию можно
исключить аннотацией `@ng("off")`.

`./bin/zime build` сканирует заголовки из include-путей `build.zime` и
пакетов `pkg-config`, сохраняя контракты в `ng.contracts`. Формы правил:
`alloc -> free`, `borrows(n)`, `sinks(n)`, `consumes(n)`,
`returns_borrowed`. В кэше хранится метаинформация `build.zime` и
просканированных заголовков, поэтому `ng.contracts` обновляется при их
изменении.

```
./bin/zime ng scan [--build build.zime] [--out ng.contracts]
./bin/zime ng show [--file ng.contracts]
./bin/zime ng verify --file ng.contracts [func ...]
```

`verify` собирает небольшие ASan/LSan пробы и помечает контракты как
`verified` или `conflict`. В режиме `strict` конфликтный контракт является
ошибкой компиляции. Ручной `free`, явная передача владения, `consumes` и
`sinks` обрабатываются консервативно.

Если эвристики по имени и сигнатуре не распознали объявление, NG использует
небольшой нейросетевой классификатор (`std/neural.zime`), обученный на
синтетических C-сигнатурах. Веса лежат в `std/neural_ng.weights`; предсказание
применяется только при достаточной уверенности и не переопределяет
детерминированные правила или аннотацию `@ng("off")`. Веса пересоздаются
через `src/ng/neural_train.zime`.

Наглядный пример владения лежит в `examples/ng/`:

```
cd examples/ng
../../bin/zime build
./build/ng_demo
```

В `main.zime` нет ни одного вызова `demo_buf_free`, но NG находит контракт
`demo_buf_new -> demo_buf_free` по заголовку и сам вставляет очистку на всех
путях выхода. В сгенерированном `build/out.c` появляется
`__attribute__((cleanup(_ng_demo_buf_free)))`, поэтому буфер освобождается и
при обычном возврате, и при раннем выходе по ошибке:

```
[lib] demo_buf_new(5, 10)
report: sum = 15
[lib] demo_buf_free(a=5, b=10)
[lib] demo_buf_new(-1, 7)
report: invalid input, leaving early
[lib] demo_buf_free(a=-1, b=7)
```

<h2 align="center"><em>Self-hosted компилятор</em></h2>

Все исходники компилятора лежат в `src/*.zime`: лексер (`lexer.zime`),
парсер и AST (`parser.zime`), кодогенератор (`codegen.zime`), помощники
NG-плана и моста AST (`zng_plan.zime`, `ng_ast_bridge.zime`), разрешение
путей (`paths.zime`) и CLI (`main.zime`). `bin/zime-ng` собирается из
исходников Zime в `src/ng/` (сканер, анализатор и верификатор NG,
build/CLI фронтенд и нейросетевой fallback). `bin/zime` обрабатывает
`__check`, `__ast`, `__transpile` и делегирует `build`, `run`, `check` и `ng`
в `bin/zime-ng`.

C-исходники в `bootstrap/` нужны только для сборки stage-0 компилятора
`build/zime-boot`, который транспилирует `src/main.zime` в
`build/zime_main_gen.c`. Финальный `bin/zime` компилируется исключительно из
сгенерированного из Zime C-кода, без C-исходников компилятора в линковке.
`make` собирает оба бинарника, а запуск self-hosted компилятора на
собственном исходнике побайтово воспроизводит `build/zime_main_gen.c`.

<h1 align="center"><em>VS Code / VSCodium</em></h1>

Расширение лежит в `editors/vscode`:

  * TextMate-грамматика для `.zime` (ключевые слова, типы, функции, строки, числа, комментарии `//` и `--`, директивы `#...`);
  * автозакрытие скобок и кавычек, отступы для блоков `then` / `do` / `{ }`;
  * иконка файла `.zime` для светлой и тёмной темы;
  * умные подсказки: автодополнение локальных переменных, параметров, функций, структур, полей после `.` / `->`, типов и ключевых слов;
  * hover-подсказки с типами переменных, полей, сигнатурами функций и описанием встроенных функций;
  * подсказка сигнатуры при вызове функции;
  * проверка кода при открытии/изменении: синтаксис через `zime check` и семантические проверки (неизвестные поля структур, число аргументов функций).

Настройки расширения:

  * `zime.executablePath`: путь к компилятору `zime` (по умолчанию `zime`, ищется в `PATH` или `./bin/zime` в корне проекта);
  * `zime.enableDiagnostics`: включить проверку кода (по умолчанию `true`).

Установка вручную:

```
# VS Code
mkdir -p ~/.vscode/extensions/zime-lang.zime-0.1.0
cp -r editors/vscode/. ~/.vscode/extensions/zime-lang.zime-0.1.0/

# VSCodium
mkdir -p ~/.vscode-oss/extensions/zime-lang.zime-0.1.0
cp -r editors/vscode/. ~/.vscode-oss/extensions/zime-lang.zime-0.1.0/
```

После перезапуска редактора (или `Developer: Reload Window`) открой `.zime`-файл. Подсветка, иконка, подсказки и проверка включатся сами.

<h1 align="center"><em>Пример</em></h1>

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

<h1 align="center"><em>Импорт</em></h1>

Код можно разбить на файлы с помощью `import`. Путь ищется относительно
файла, который импортирует, расширение `.zime` можно не указывать:

```
import "utils.zime"
```

Все объявления верхнего уровня из импортированного файла становятся
доступны в текущем файле. Каждый файл подключается один раз, поэтому
повторный и циклический импорт безопасны.

Стандартная библиотека лежит в `std/` рядом с `zime` и подключается так же,
например `import "std/io"`. Импорт ищется относительно импортирующего файла,
текущего каталога, а затем каталога установки zime (или `ZIME_HOME`).

<h1 align="center"><em>Стандартная библиотека</em></h1>

  * `std/io`: `io_print`, `io_println`, `io_eprint`, `io_eprintln`,
    типизированные `io_print_i32` / `io_println_i32` / `io_print_i64` /
    `io_println_i64` / `io_print_f64` / `io_println_f64`, `io_flush`,
    `io_read_line`, `io_read_all`, `io_prompt`, `io_free`;
  * `std/fs`: `fs_exists`, `fs_is_file`, `fs_is_dir`, `fs_size`, `fs_read`,
    `fs_write`, `fs_append`, `fs_copy`, `fs_move`, `fs_remove`,
    `fs_remove_dir`, `fs_mkdir`, `fs_mkdir_p`, `fs_list`, `fs_error`,
    `fs_free`;
  * `std/str`: `str_len`, `str_eq`, `str_clone`, `str_starts_with`,
    `str_ends_with`, `str_contains`, `str_index_of`, `str_slice`, `str_trim`,
    `str_to_i32`, `str_to_i64`, `str_to_f64`, `str_from_i32`, `str_from_i64`,
    `str_from_f64`, `StrBuf` с `strbuf_new`, `strbuf_append`,
    `strbuf_append_len`, `strbuf_append_char`, `strbuf_clear`, `strbuf_str`,
    `strbuf_finish`, `strbuf_free`, `str_free`;
  * `std/math`: `math_abs_i32`, `math_min_i32`, `math_max_i32`,
    `math_clamp_i32`, `math_abs_f64`, `math_min_f64`, `math_max_f64`,
    `math_clamp_f64`, `math_sqrt`, `math_pow`, `math_sin`, `math_cos`,
    `math_tan`, `math_asin`, `math_acos`, `math_atan`, `math_atan2`,
    `math_exp`, `math_log`, `math_log10`, `math_floor`, `math_ceil`,
    `math_round`, `math_fmod`, `math_pi`, `math_e` (`-lm` подключается
    автоматически);
  * `std/time`: `time_now_s`, `time_now_ms`, `time_monotonic_ms`,
    `time_sleep_ms`, `time_sleep_s`, `time_format`, `time_format_at`,
    `time_format_utc_at`, `time_iso`, `time_date`, `time_free`;
  * `std/args`: `Args` с `args_new`, `args_free`, `args_program`,
    `args_count`, `args_raw`, `args_flag`, `args_option`,
    `args_option_i32`, `args_option_i64`, `args_option_f64`,
    `args_positional_count`, `args_positional`;
  * `std/linux`: окружение, информация о системе и сигналы
    (`linux_getenv`, `linux_setenv`, `linux_unsetenv`, `linux_cwd`,
    `linux_chdir`, `linux_uname`, `linux_pid`, `linux_ppid`, `linux_uid`,
    `linux_cpu_count`, `linux_page_size`, `linux_error`, `linux_kill`,
    `linux_signal_ignore`, `linux_signal_default`, `linux_sigterm` /
    `linux_sigkill` / ...), дескрипторы и пайпы (`linux_open_read`,
    `linux_open_write`, `linux_open_append`, `linux_pipe`,
    `linux_pipe_close`, `linux_fd_read`, `linux_fd_read_all`,
    `linux_fd_write`, `linux_fd_readable`, `linux_dup`, `linux_dup2`,
    `linux_close`), процессы (`linux_fork`, `linux_exec`, `linux_execp`,
    `linux_exec_wait`, `linux_execvp_wait`, `linux_shell`,
    `linux_shell_async`, `linux_wait_pid`, `linux_capture`) и `LinuxRun` с
    `linux_run_free` для захвата stdout, stderr и кода возврата shell-команды.

<h1 align="center"><em>Возможности</em></h1>

  * типы: `i32`, `i64`, `u32`, `u64`, `u8`, `f32`, `f64`, `str`, `bool`, `usize`, указатели, массивы, структуры;
  * операторы: арифметика, битовые, сравнения, `&&`/`||`, тернарный `?:`, составное присваивание, `++`/`--`;
  * циклы `for` (`to` включительно, `until` исключительно, `step`), `while`;
  * ветвление `if / elseif / else`;
  * блоки как с `end`, так и с `{ }`;
  * `struct`, `type`, `declare`, forward-объявления;
  * `import` других `.zime` файлов;
  * `#line` и комментарии `//`, `--`;
  * диагностика с файлом, строкой, колонкой и указателем на место ошибки.

<h1 align="center"><em>Очистка</em></h1>

```
make clean
```
