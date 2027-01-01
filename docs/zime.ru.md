# Zime

**Языки:** [English](zime.en.md) | Русский

Zime: компилируемый язык программирования с Go-подобным синтаксисом и
семантикой C23. Исходный код транспилируется в C и собирается системным
компилятором (`gcc`, MinGW, Android NDK clang). Сборщика мусора, виртуальной
машины и глобальных переменных нет. NeiroG (NG) это встроенный анализатор
владения: он добавляет очистку ресурсов C на этапе компиляции, понимает
встроенную стандартную библиотеку и в строгом режиме умеет отклонять повторное
освобождение.

## Установка

### Готовый скрипт

```bash
curl -fsSL https://raw.githubusercontent.com/bulba2280/zime/main/install.sh | sh
```

Установщик учитывает релизы, полностью написан на английском и выводит цветной
статус. Он:

1. определяет ОС и архитектуру процессора;
2. находит последний релиз GitHub и скачивает подходящий файл
   (`zime-<версия>-linux-<арх>.tar.gz`), если он существует;
3. при отсутствии файла релиза переходит к сборке из архива исходников тега,
   используя `make` и `gcc`/`clang`, или к ветке `main`, если релиза нет;
4. устанавливает в `~/.local/share/zime` или `$PREFIX/opt/zime` в Termux и
   Android, а ссылки `zime`, `zime-ng` и `zime-pkg` создаёт в `~/.local/bin`
   (или `$PREFIX/bin`).

Если stdout является терминалом, установщик может показать `assets/zime.png`
через протокол графики kitty, inline-изображения iTerm2/WezTerm или утилиты
`chafa`, `viu` и `img2sixly`, когда они доступны. Задайте `NO_COLOR=1` или
`ZIME_NO_IMAGE=1`, чтобы отключить цвет или изображение.

```bash
export PATH="$HOME/.local/bin:$PATH"
zime run main.zime
```

Переменные окружения установщика: `ZIME_VERSION` (тег релиза, по умолчанию
`latest`), `ZIME_INSTALL_DIR`, `ZIME_BIN_DIR`, `ZIME_SOURCE_ONLY=1` (пропустить
бинарные файлы релиза) и `ZIME_REPO` (использовать форк). Файлы релиза
собираются `.github/workflows/release.yml` при отправке тега `v*`. В Windows
запускайте установщик из MSYS2, Git Bash или WSL и разрешите сборку из
исходников; нативная сборка самого компилятора под Windows пока не
предоставляется.

### Сборка из исходников

Требования: `gcc` с поддержкой C23/C2x, `make`, `sh`. Исходники flib в
`vendor/flib/src` собираются через `make` под текущую архитектуру CPU;
`vendor/flib/lib/libflib.a` обновляется автоматически. Если архивный сборщик
называется не `ar`, задайте `AR`.

```bash
make
./bin/zime check src/main.zime
```

`make` собирает `bin/zime`, `bin/zime-ng` и `bin/zime-pkg`. Чтобы удалить
сгенерированные файлы:

```bash
make clean
```

### Обновление Zime

`zime update` заменяет установленные компилятор, стандартную библиотеку,
каталог `vendor`, документацию и ресурсы архивом релиза GitHub для текущей
архитектуры Linux (`x86_64` или `aarch64`). Команда скачивает архив релиза,
проверяет его запись в `SHA256SUMS`, подготавливает новые файлы во временном
каталоге и заменяет ими файлы в каталоге установки (`ZIME_HOME`, если задан).

```bash
zime update --check          # проверить наличие нового релиза
zime update                  # установить последний релиз
zime update --version v0.7.0 # установить указанный тег релиза
zime update --force          # переустановить или откатить выбранную версию
zime update --repo owner/repo
```

`--check` только печатает результат, `--force` разрешает переустановку той же
версии или установку более старой, а `--repo` (или `ZIME_REPO`) выбирает форк.
Существующие символические ссылки `zime` и `zime-pkg` продолжают указывать на
тот же каталог установки. На других платформах и неподдерживаемых архитектурах
перезапустите `install.sh` или соберите проект из исходников.

`make clean` удаляет только сгенерированные каталоги `build/` и
`src/ng/build/`.

## Командная строка

| Команда | Назначение |
| :--- | :--- |
| `zime run [опции] [файл.zime] [аргументы...]` | собрать и запустить |
| `zime build [опции] [файл.zime]` | только собрать |
| `zime check [файл.zime]` | проверить синтаксис и семантику без сборки |
| `zime init [--force] [каталог]` | создать `main.zime` и `build.zime` |
| `zime install [--force] [--name имя] <путь-или-url>` | устаревший способ: добавить зависимость в `vendor/` |
| `zime update [--check] [--force] [--version тег] [--repo владелец/репо]` | обновить компилятор и стандартную библиотеку из релиза GitHub |
| `zime pkg <команда>` | пакетный менеджер: `init`, `add`, `remove`, `install`, `update`, `list`, `search`, `publish` |
| `zime version` | вывести версию компилятора |
| `zime ng scan\|show\|verify` | управлять контрактами NeiroG |
| `zime __check <файл\|->` | внутренняя проверка; `-` читает stdin |
| `zime __ast <источник> <out.sexpr>` | сериализовать AST |
| `zime __transpile <источник> <out.c> [--plan файл] [--strict]` | только транспиляция |

Без аргумента файла `build`, `run` и `check` читают `build.zime` в текущем
каталоге. `--ng=off|auto|strict` переопределяет значение `ng` из `build.zime`
на один запуск.

```bash
zime run main.zime
zime build
zime run
zime check -
```

Аргументы программы идут после имени исходного файла. При запуске из
`build.zime` отделяйте их через `--`:

```bash
zime run greet.zime --name zime file.txt
zime run -- --name zime file.txt
```

Минимальная программа:

```zime
package main

import "std/io"

func main() i32 {
    io_println("hello, world")
    return 0
}
```

`main` возвращает `i32` (код возврата процесса); `return 0` означает успех.
`main` может принимать `argc i32, argv *str`.

## Язык

### Комментарии и литералы

Комментарии: `//` до конца строки и `/* ... */` для блочных комментариев.

```zime
var dec i32 = 42
var hex i32 = 0xFF
var bin i32 = 0b1010
var oct i32 = 0755
var flt f64 = 1.5e-3
var chr char = '\n'
var text str = "hello\tworld\n"
```

* Целые: десятичные с суффиксами `u`, `U`, `l`, `L`; шестнадцатеричные с `0x`;
  двоичные с `0b`; восьмеричные с ведущим `0`.
* Вещественные: `3.14`, `.5`, `1e-5`, суффикс `f`.
* Строки и символы: экранирование как в C (`\n`, `\t`, `\\`, `\"`, `\0`,
  `\xNN`).
* Ключевые слова: `package import func var if else for range return break
  continue type struct nil true false`. Слово `c` в `import c "заголовок.h"`
  контекстное.
* Литералы `nil`, `true` и `false` имеют обычный смысл; `nil` превращается в
  `nullptr`.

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

Типы записываются в Go-порядке:

* Указатель обозначается звёздочкой перед типом: `*i32`, `*char`, `*void`,
  `*str`, `*Node`, `**char`. Генератор C выводит звёздочки после типа (`i32*`,
  `char*`).
* Массив объявляется длиной перед типом элемента: `[10]i32`, `[64]char`,
  `[2]*Node`, `[2][3]i32`. Генератор C выводит порядок C
  (`i32 name[10]`, `Node* name[2]`, `i32 name[2][3]`).
* Размер массива должен быть константным выражением; границы не проверяются.
* Нулевой указатель: `nil` (в C генерируется `nullptr`).

### Объявления и области видимости

```zime
var x i32 = 10        // type and initializer
var y = 20            // type inferred
var buf [64]char      // uninitialised array
var p *Node = nil     // pointer
var v Vec2            // struct
z := x + y            // short declaration, type inferred
```

`var` объявляет переменную. Без типа требуется инициализатор. `:=` это краткая
форма, которая объявляет переменную и выводит её тип из инициализатора.
Массивы нельзя инициализировать списком значений; присваивайте элементы по
индексу. Глобальных переменных нет: состояние передаётся через структуры и
указатели. Переменная живёт до конца своего блока `{ ... }`.

### Операторы

* Арифметика: `+`, `-`, `*`, `/`, `%`, унарные `+` и `-`.
* Сравнения: `<`, `<=`, `>`, `>=`, `==`, `!=`.
* Логика: `&&`, `||`, `!`; вычисление с коротким замыканием.
* Битовые: `&`, `|`, `^`, `~`, `<<`, `>>`.
* Присваивание: `=`, `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`,
  `>>=`, а также префиксные и постфиксные `++`/`--`.
* Приведение: `(i32)x`, `(*void)p`, `(str)buf`.
* Адрес и разыменование: `&x`, `*p`.

Приоритет операторов (от высшего к низшему):

| Приоритет | Операторы | Ассоциативность |
| :--- | :--- | :--- |
| 1 | `()`, `[]`, `.`, постфиксные `++`, `--` | слева направо |
| 2 | `!`, `~`, унарные `+`, `-`, `&`, `*`, префиксные `++`/`--`, `(тип)` | справа налево |
| 3 | `*`, `/`, `%` | слева направо |
| 4 | `+`, `-` | слева направо |
| 5 | `<<`, `>>` | слева направо |
| 6 | `<`, `<=`, `>`, `>=` | слева направо |
| 7 | `==`, `!=` | слева направо |
| 8 | `&` | слева направо |
| 9 | `^` | слева направо |
| 10 | `\|` | слева направо |
| 11 | `&&` | слева направо |
| 12 | `\|\|` | слева направо |
| 13 | `=` и составные присваивания | справа налево |

Условного оператора нет; используйте `if`/`else`. Целочисленное деление
отбрасывает дробную часть. Для `f64` остаток берётся через `math_fmod` из
`std/math`.

### Управление потоком

Блоки оформляются только фигурными скобками. Инструкции разделяются переводами
строк или точкой с запятой.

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

Есть три формы цикла:

* `for i := range n { ... }` перебирает `0, 1, ..., n-1`. Переменная цикла
  имеет тип `i32`; `n` задаёт верхнюю границу, проверяемую перед каждой
  итерацией.
* `for init; condition; post { ... }` это общий цикл в стиле C. `init` может
  быть объявлением `var`, объявлением `:=`, выражением или пустым;
  `condition` и `post` могут быть пустыми.
* `for condition { ... }` это цикл в стиле while. `for { ... }` зацикливается
  навсегда.

`break` выходит из цикла, `continue` переходит к следующей итерации.
`switch` и `goto` отсутствуют; используйте `if`/`else if` или ранний `return`.

### Функциональные литералы

Анонимные функции записываются через `func` с телом в виде блока:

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

Тип результата можно опустить для функции `void`. Функциональные литералы
превращаются в статические C-функции и не захватывают локальные переменные.
Объявляйте их через `var` или `:=`, чтобы C-тип был выведен; отдельного
объявляемого типа указателя на функцию в Zime нет.

### Функции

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

Без типа результата функция возвращает `void`. Каждый параметр имеет тип.
Функции можно определять в любом порядке: компилятор сам выводит прототипы,
поэтому предварительные объявления не нужны.

Аргументы передаются по значению. Чтобы изменить переменную вызывающего кода,
передайте её адрес:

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

### Модули и импорт

`import "путь"` подключает другой `.zime`-файл; расширение можно не указывать.
Все объявления верхнего уровня импортированного файла становятся доступны в
текущем (импорты используют единое плоское пространство имён). Каждый файл
подключается один раз, поэтому повторный и циклический импорт безопасны.

Порядок поиска:

1. каталог импортирующего файла;
2. текущий рабочий каталог;
3. `vendor/` и каталог `vendor/` проекта;
4. каталог установки Zime (`ZIME_HOME` или каталог рядом с `bin/zime`) и его
   `vendor/`.

Также принимается группа импортов:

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

`import c "заголовок.h"` подключает C-заголовок (`#include <...>`) и открывает
его объявления. См. раздел "Взаимодействие с C".

### Указатели и массивы

`&` берёт адрес, `*` разыменовывает указатель. В выражении имя массива
превращается в указатель на первый элемент; `a[i]` эквивалентно `*(a + i)`.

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

Указатель сдвигается на элементы своего типа, разность указателей измеряется
в элементах. При передаче массива в функцию передавайте `&a[0]`. Объявление
вроде `[2][3]i32` задаёт двумерный массив; для матриц часто проще хранить
`*i32` и считать индекс как `i * cols + j`.

### Динамическая память

Доступны функции C из `stdlib.h` (`malloc`, `calloc`, `realloc`, `free`,
`memset`). `sizeof` вызывается как функция: `sizeof(Node)`, `sizeof(i32)`.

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

Правила:

* проверяйте `nil` после `malloc`/`calloc`/`realloc`;
* каждому успешному `malloc` соответствует ровно один `free`;
* если `realloc` вернул `nil`, старый указатель всё ещё нужно освободить;
* не возвращайте указатель на локальный массив;
* не освобождайте один указатель дважды.

`str` соответствует `const char*`, поэтому для `free` нужен явный каст:
`free((*void)s)`.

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

### Структуры и методы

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

Поля можно группировать в одной строке: `x, y f32`. Доступ к полям идёт через
`.` и для значений, и для указателей; компилятор при необходимости вставляет
`->` в сгенерированный C и сам добавляет/убирает `&`/`*` для получателей
методов. Структуры передаются и возвращаются по значению; большие структуры
передавайте по указателю. Агрегатных инициализаторов нет: присваивайте поля по
одному или пишите конструктор.

Псевдонимы типов и предварительные объявления:

```zime
type Byte = u8
type Node struct

type Node struct {
    value i32
    next *Node
}
```

Неполное объявление `type Node struct` используется для самоссылающихся
структур перед полным определением. Синтаксиса `union` и битовых полей нет;
используйте C-заголовки и приведения, когда это нужно.

Структура C, имя которой содержит `struct` (например, `struct stat`),
используется с этим префиксом:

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

### Аннотации NeiroG

Перед `func` можно поставить `@ng("off")` или `@ng("auto")`:

```zime
@ng("off")
func legacy_wrapper(p *void) i32 {
    // manual memory management
    return 0
}
```

Аннотация допустима только на функциях. См. раздел "NeiroG".
## Стандартная библиотека

Модули подключаются через `import "std/<имя>"`. Реализация лежит в `std/` и
написана на Zime. Ниже сигнатуры записаны типами Zime (`*T` для указателей).

### std/io

| Функция | Назначение |
| :--- | :--- |
| `io_write(s str) i32` | записать строку в stdout, вернуть число байт |
| `io_print(s str)`, `io_println(s str)` | вывод строки без/с переводом строки |
| `io_eprint(s str)`, `io_eprintln(s str)` | то же в stderr |
| `io_print_i32(x i32)`, `io_println_i32(x i32)`, `io_eprintln_i32(x i32)` | целые `i32` |
| `io_print_i64(x i64)`, `io_println_i64(x i64)` | целые `i64` |
| `io_print_f64(x f64)`, `io_println_f64(x f64)` | вещественные (`%g`) |
| `io_flush()` | сбросить stdout |
| `io_read_line() str` | строка до `\n` или `nil` в конце ввода |
| `io_read_all() str` | весь stdin |
| `io_prompt(text str) str` | напечатать подсказку и прочитать строку |
| `io_free(s str)` | освободить строку |

### std/fs

Модуль опирается на `vendor/flib` и работает на Linux.

| Функция | Назначение |
| :--- | :--- |
| `fs_exists(path str) bool` | путь существует |
| `fs_is_file(path str) bool`, `fs_is_dir(path str) bool` | тип объекта |
| `fs_size(path str) i64` | размер файла или `-1` |
| `fs_read(path str) str` | прочитать файл (`fs_free`) |
| `fs_write(path str, text str) bool`, `fs_append(path str, text str) bool` | записать/дописать |
| `fs_copy(src str, dst str) bool`, `fs_move(src str, dst str) bool` | копировать/переместить |
| `fs_remove(path str) bool`, `fs_remove_dir(path str) bool` | удалить файл/каталог |
| `fs_mkdir(path str) bool`, `fs_mkdir_p(path str) bool` | создать каталог/родительские |
| `fs_list(path str) str` | список каталога (`fs_free`) |
| `fs_error() str` | последняя ошибка flib |
| `fs_free(text str)` | освободить строку |

### std/str

| Функция | Назначение |
| :--- | :--- |
| `str_len(s str) i32` | длина |
| `str_eq(a str, b str) bool` | сравнение (учитывает `nil`) |
| `str_starts_with(s str, p str) bool`, `str_ends_with(s str, p str) bool` | префикс/суффикс |
| `str_contains(s str, sub str) bool`, `str_index_of(s str, sub str) i32` | поиск подстроки |
| `str_clone(s str) str` | копия |
| `str_slice(s str, start i32, stop i32) str` | подстрока `[start, stop)` |
| `str_trim(s str) str` | обрезать пробельные символы |
| `str_to_i32(s str) i32`, `str_to_i64(s str) i64`, `str_to_f64(s str) f64` | разобрать число |
| `str_from_i32(x i32) str`, `str_from_i64(x i64) str`, `str_from_f64(x f64) str` | число в строку |
| `str_free(s str)` | освободить строку |

`StrBuf`:

| Функция | Назначение |
| :--- | :--- |
| `strbuf_new() StrBuf` | создать буфер |
| `strbuf_reserve(b *StrBuf, extra i32)` | зарезервировать место |
| `strbuf_append(b *StrBuf, s str)`, `strbuf_append_len(b *StrBuf, s str, n i32)` | дописать строку/фрагмент |
| `strbuf_append_char(b *StrBuf, c char)` | дописать символ |
| `strbuf_clear(b *StrBuf)` | очистить |
| `strbuf_str(b *StrBuf) str` | временный указатель, не освобождать |
| `strbuf_finish(b *StrBuf) str` | забрать строку (`str_free`) |
| `strbuf_free(b *StrBuf)` | освободить буфер |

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
| `time_now_s() i64`, `time_now_ms() i64` | время Unix в секундах/миллисекундах |
| `time_monotonic_ms() i64` | монотонные миллисекунды |
| `time_sleep_ms(ms i32)`, `time_sleep_s(seconds i32)` | пауза |
| `time_format(fmt str) str` | текущее время по шаблону `strftime` |
| `time_format_at(ts i64, fmt str) str`, `time_format_utc_at(ts i64, fmt str) str` | форматирование метки времени |
| `time_iso() str`, `time_date() str` | `YYYY-MM-DD HH:MM:SS` и `YYYY-MM-DD` |
| `time_free(s str)` | освободить строку |

### std/args

| Функция | Назначение |
| :--- | :--- |
| `args_new(argc i32, argv *str) Args` | создать разборщик |
| `args_free(a *Args)` | освободить служебные данные |
| `args_program(a *Args) str` | имя программы |
| `args_count(a *Args) i32` | число аргументов без имени программы |
| `args_raw(a *Args, index i32) str` | аргумент по индексу |
| `args_flag(a *Args, name str) bool` | наличие флага (`-v`) |
| `args_option(a *Args, name str, fallback str) str` | значение `--name val` или `--name=val` |
| `args_option_i32`, `args_option_i64`, `args_option_f64` | числовые опции |
| `args_positional_count(a *Args) i32`, `args_positional(a *Args, index i32) str` | позиционные аргументы |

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

`linux_capture(command str)` запускает shell-команду и одновременно читает её
stdout и stderr, возвращая `LinuxRun`:

```zime
type LinuxRun struct {
    exit_code i32
    stdout str
    stderr str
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
`win_free`; поля `WinUname` освобождает `win_uname_free`, результат
`win_capture` освобождает `win_run_free`.

### std/neural

Внутренний нейроклассификатор для `bin/zime-ng`; напрямую в программах не
используется. Веса лежат в `std/neural_ng.weights`.

### std/json

Строгий JSON-парсер и сериализатор с небольшим DOM. У узла `Json` есть поле
`kind`, а `json_type(j)` возвращает `"null"`, `"bool"`, `"number"`, `"string"`,
`"array"`, `"object"` или `"null"` для `nil`.

| Функция | Назначение |
| :--- | :--- |
| `json_parse(text str) *Json` | разобрать полный JSON-документ, `nil` при ошибке |
| `json_parse_ex(text str, err *char, err_size i32) *Json` | разобрать и записать `line N column M: ...` в `err` |
| `json_stringify(j *Json) str` | сериализовать дерево (освобождать через `free`) |
| `json_free(j *Json)` | освободить дерево и всех потомков |
| `json_type(j *Json) str` | имя типа |
| `json_get(object *Json, key str) *Json` | заимствованный указатель на член объекта |
| `json_get_index(array *Json, index i32) *Json` | заимствованный указатель на элемент массива |
| `json_new_null() *Json`, `json_new_bool(v bool) *Json`, `json_new_number(v f64) *Json` | скалярные конструкторы |
| `json_new_string(s str) *Json`, `json_new_array() *Json`, `json_new_object() *Json` | конструкторы |
| `json_array_push(array *Json, value *Json) bool` | добавить элемент, владение переходит к массиву |
| `json_object_set(object *Json, key str, value *Json) bool` | вставить или заменить, владение переходит к объекту |
| `json_object_index(object *Json, key str) i32` | индекс члена или `-1` |

Парсер поддерживает экранирование RFC 8259, `\uXXXX` и суррогатные пары,
отклоняет лишние данные после значения, неэкранированные управляющие символы и
некорректные числа, а также ограничивает вложенность 128 уровнями, чтобы
вредоносный ввод не переполнил стек C. При повторяющихся ключах объекта
остаётся последнее значение. Парсер выделяет каждый узел и строку отдельно;
`json_free` освобождает всё дерево. `json_array_push` и `json_object_set`
всегда забирают владение `value`: при ошибке они сами освобождают значение,
поэтому повторно освобождать его нельзя. NG помечает аргумент значения этих
функций как sink и отменяет автоматическую очистку после вызова. NG знает, что
`json_parse`, `json_parse_ex` и семейство `json_new_*` выделяют память,
освобождаемую через `json_free`.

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

Помощники для открытия URL и обработки строк, связанных с браузером. Все
функции, возвращающие строку, возвращают копию в куче; освобождайте её через
`browser_free` или `free`.

| Функция | Назначение |
| :--- | :--- |
| `browser_open(url str) bool` | открыть URL в браузере по умолчанию (`xdg-open`, `termux-open`, `open` или `cmd /C start`) |
| `browser_open_file(path str) bool` | открыть локальный файл через `browser_open` |
| `browser_url_encode(text str) str` | процентное кодирование компонента запроса |
| `browser_url_decode(text str) str` | декодировать `%XX` и `+` |
| `browser_html_escape(text str) str` | экранировать `&`, `<`, `>`, `"`, `'` |
| `browser_query_value(url str, key str) str` | декодированное значение параметра запроса или `nil` |
| `browser_free(text str)` | освободить возвращённую строку |

В POSIX-системах `browser_open` заключает URL в одинарные кавычки, а в Windows
отклоняет кавычки, переводы строк и `%` перед вызовом `system`. Где возможно,
браузер запускается асинхронно; функция сообщает, что команда запуска
принята, и не ждёт загрузки страницы.

### std/path

Переносимые строковые помощники для путей. Возвращённые строки лежат в куче;
освобождайте их через `path_free` (внутри вызывается `free`).

| Функция | Назначение |
| :--- | :--- |
| `path_join(a str, b str) str` | соединить компоненты через `/`, абсолютный `b` сохраняется |
| `path_basename(p str) str` | последний компонент |
| `path_dirname(p str) str` | родительский каталог |
| `path_extension(p str) str` | расширение вместе с точкой |
| `path_stem(p str) str` | имя файла без расширения |
| `path_normalize(p str) str` | свернуть `.`, `..` и повторяющиеся разделители |
| `path_is_absolute(p str) bool` | начинается с `/` или `C:/`/`C:\` |
| `path_free(s str)` | освободить полученную строку |

Лексические помощники считают разделителями и `/`, и `\`. NG воспринимает
выделяющие функции как освобождаемые через `free`.

### std/env

Работа с окружением и текущим каталогом. `env_get` возвращает указатель,
принадлежащий окружению C; освобождать его нельзя. `env_cwd` возвращает
строку в куче, освобождаемую через `env_free`. `env_home` возвращает `HOME`
или `USERPROFILE` без копирования.

| Функция | Назначение |
| :--- | :--- |
| `env_get(name str) str` | прочитать переменную, `nil` если её нет |
| `env_has(name str) bool` | проверить наличие переменной |
| `env_set(name str, value str) bool` | установить или перезаписать (в Windows через `_putenv_s`) |
| `env_unset(name str) bool` | удалить переменную |
| `env_cwd() str`, `env_chdir(path str) bool` | текущий каталог |
| `env_home() str` | домашний каталог |
| `env_free(s str)` | освободить результат `env_cwd` |

### std/collections

Небольшие динамические контейнеры с явным временем жизни:

* `IntVec`: `intvec_init`, `intvec_free`, `intvec_push`, `intvec_get`,
  `intvec_set`, `intvec_contains`;
* `StrVec`: `strvec_init`, `strvec_free`, `strvec_push`, `strvec_get`,
  `strvec_contains`, `strvec_join` (возвращает строку в куче);
* `StrMap`: `strmap_init`, `strmap_free`, `strmap_put`, `strmap_get`,
  `strmap_has` (хеш-таблица со строками; ключи и значения копируются).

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

`intvec_get` возвращает `0`, а `strvec_get` возвращает `nil` при выходе
индекса за границы. `strvec_push` копирует строку, `strvec_free` освобождает
все копии, `strmap_free` освобождает все ключи и значения.

## Сборка

### Проекты и зависимости

`zime init` создаёт готовый к сборке проект:

```bash
zime init myapp
cd myapp
zime build
zime run
```

Он записывает `main.zime` с точкой входа, печатающей `Hello from Zime`, и
`build.zime` с `entry "main.zime"`, `out "build/app"`, `version "0.1.0"`,
`target "linux"`, `std "c23"` и `ng "auto"`. Существующие файлы защищены, если
не передан `--force`.

`zime install` добавляет локальный каталог или Git-репозиторий как
зависимость проекта:

```bash
zime install ../mylib
zime install https://github.com/example/mylib.git --name mylib
```

Файлы копируются или клонируются в `vendor/<имя>`, а в `build.zime`
дописывается `dep "<имя>"`. Для удалённых Git-установок используется
`--depth 1`; флаг `--force` заменяет существующий `vendor/<имя>`. Имя должно
быть обычным именем каталога (буквы, цифры, `_`, `-`, `.`; `..` запрещено).

Во время `zime build` для каждой объявленной зависимости проверяется наличие
каталога. Если у неё есть `include/`, этот каталог добавляется как
`-Ivendor/<имя>/include`; `.c`-файлы внутри зависимости (до двух уровней
вложенности, исключая `build`, `tests`, `examples` и скрытые каталоги)
компилируются автоматически. Модули Zime из зависимости можно подключать как
`import "<имя>/<файл>"`: поиск ведётся в каталоге импортирующего файла, текущем
каталоге и `vendor/`.

```text
# build.zime
entry       "main.zime"
out         "build/app"
dep         "mylib"
prebuild    "sh tools/generate.sh"
postbuild   "sh tools/sign.sh"
```

`prebuild` (псевдоним `script`) выполняется до генерации кода; `postbuild`
выполняется после успешного вызова C-компилятора. Оба получают shell-команду
ровно в том виде, как она записана.

### Пакеты и zime pkg

Git-ориентированный пакетный менеджер поставляется отдельным бинарником
`bin/zime-pkg`; команда `zime pkg ...` запускает его. Пакет — это
Git-репозиторий с манифестом `build.zime`; версии задаются Git-тегами вроде
`v1.2.3`. Пакет может содержать Zime-модули, C-исходники, заголовки в
`include/` и статические библиотеки в `lib/` (файлы `.a` из `lib/`
подключаются к линковке автоматически).

```bash
zime pkg init mylib          # создать манифест пакета и стартовый проект
zime pkg add math            # найти "math" в индексе пакетов
zime pkg add 'math@^1.0.0'   # semver-ограничение
zime pkg add ../local-lib --name local-lib
zime pkg add https://github.com/user/lib --version '^2.1.0'
zime pkg install             # восстановить зависимости по zime.lock
zime pkg update [имя...]     # обновить выбранные пакеты (или все)
zime pkg list
zime pkg search math
zime pkg remove math
zime pkg publish             # проверить пакет и вывести запись индекса
```

| Команда | Назначение |
| :--- | :--- |
| `zime pkg init [--force] [--name имя] [каталог]` | инициализировать метаданные `build.zime`, при необходимости создав стартовый проект |
| `zime pkg add <имя[@ограничение]>` | добавить пакет из индекса и обновить `build.zime`, `zime.lock`, `vendor/` |
| `zime pkg add [--name имя] [--version ограничение] <git-url-или-путь>` | добавить пакет напрямую из Git URL или локального пути |
| `zime pkg remove <имя>` | удалить прямую зависимость и вычистить недостижимые пакеты |
| `zime pkg install` | доустановить недостающие пакеты, проверить контрольные суммы и восстановить `vendor/` |
| `zime pkg update [имя...]` | игнорировать lock для выбранных пакетов и выбрать новейшую подходящую версию |
| `zime pkg list` | показать прямые зависимости, версии из lock и совпадение `vendor/` с lock |
| `zime pkg search [запрос]` | искать в индексе по имени или описанию |
| `zime pkg publish` | проверить пакет и вывести/записать запись для индекса |

Зависимости объявляются в `build.zime` строкой
`dep "имя" "ограничение" ["git-url-или-путь"]`. Третий аргумент необязателен:
если его нет, источник ищется в индексе пакетов. Ограничения поддерживают
`*`/`latest`, точные версии, `^`, `~` и сравнения `>`/`>=`/`<`/`<=`. Если
ограничение не является semver (например, `main` или хеш коммита), оно
считается явной Git-ссылкой. Локальные каталоги копируются в `vendor/<имя>`;
локальные Git-репозитории и удалённые URL клонируются и переключаются на
выбранный тег или коммит.

Индекс по умолчанию:
`https://raw.githubusercontent.com/bulba2280/zime-packages/main/index.json`.
Его можно переопределить через `ZIME_PKG_INDEX` (URL или локальный путь).
Формат индекса — JSON:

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

`zime.lock` тоже JSON. Для каждого пакета в нём записаны имя, версия,
источник, Git-коммит, SHA-256-контрольная сумма дерева исходников (без `.git`)
и имена зависимостей. `zime pkg install` переиспользует подходящий `vendor/`
или переустанавливает пакет с зафиксированного коммита и проверяет сумму;
несовпадение останавливает установку. `zime pkg update` заново выбирает теги
и перезаписывает lock. Зависимости зависимостей устанавливаются рекурсивно в
`vendor/`, циклы отклоняются. Сборка транзитивно добавляет
`vendor/<имя>/include`, компилирует `.c`-файлы зависимостей и линкует
`vendor/<имя>/lib/*.a`. Директивы `pkg` из манифестов зависимостей
объединяются с pkg-config флагами собираемого проекта.

Публикация привязана к тегам. `zime pkg publish` проверяет, что рабочее
дерево чистое, `name` — стабильная semver-версия, а `v<версия>` или
`<версия>` указывает на `HEAD` (`--create-tag` создаёт `v<версия>`), затем
проверяет манифест и исходники. Команда печатает JSON-запись для индекса
`bulba2280/zime-packages`; `--out файл` сохраняет запись, а
`--index-dir <каталог-индекса>` обновляет `index.json` в локальном клоне
индекса, чтобы его можно было закоммитить и открыть pull request. Перед
отправкой изменения индекса запушьте тег пакета.

Старая команда `zime install` осталась для быстрой установки без версий и
lock-файла: она копирует или клонирует пакет в `vendor/<имя>` и дописывает
`dep "<имя>"`.

### build.zime

`zime build` читает `build.zime` из текущего каталога. Формат: строки
`ключ "значение"`; комментарии начинаются с `#` (или `//`).

| Директива | Назначение | Значение по умолчанию |
| :--- | :--- | :--- |
| `entry` | главный `.zime`-файл | `main.zime` |
| `out` | выходной бинарник | `build/zime_out` |
| `name` | имя пакета для `zime pkg` | - |
| `version` | строка версии проекта/пакета | `0.1.0` |
| `description` | описание проекта/пакета | - |
| `license` | идентификатор лицензии пакета | - |
| `repo`, `repository` | URL публичного репозитория для `zime pkg publish` | Git `origin` |
| `target` | `linux`, `windows` или `android` | `linux` |
| `compiler`, `cc` | C-компилятор | `gcc`; `x86_64-w64-mingw32-gcc` для `windows`; `ANDROID_CC` или `aarch64-linux-android-clang` для `android` |
| `std` | стандарт C | `c23` |
| `dep`, `dependency` | `dep "имя" "ограничение" ["источник"]`; устанавливается в `vendor/` | - |
| `prebuild`, `script` | shell-команда перед сборкой | - |
| `postbuild` | shell-команда после успешной сборки | - |
| `include` | путь `-I` | - |
| `csrc` | дополнительный `.c`-файл | - |
| `lib` | статическая библиотека | - |
| `define` | макрос `-D` | - |
| `flag`, `cflag` | флаг компилятора | - |
| `ldflag` | флаг компоновщика | - |
| `pkg` | пакет `pkg-config` | - |
| `pkgconfig` | команда `pkg-config` | `pkg-config` |
| `ng` | режим NeiroG: `off`, `auto`, `strict` | `off` |

`include`, `csrc`, `dep`, `lib`, `define`, `flag`, `cflag`, `ldflag` и `pkg`
можно повторять. Неизвестные ключи игнорируются; недопустимый `target`
останавливает сборку:

```text
Unknown target: plan9 (expected linux, windows or android)
```

Порядок аргументов компилятора: компилятор, `-std=...`, `-static` для Windows,
`-fPIE` для Android, `build/out.c`, `csrc` (включая найденные исходники
зависимостей), `-I`, `-D`, `flag`, `lib`, вывод `pkg-config --cflags --libs`,
`ldflag`, `-pie` для Android, `-o out`. Если сгенерированный код включает
`flib.h` и пути не заданы, автоматически добавляются include-путь `vendor/flib`
и `libflib.a`; `math.h` приводит к добавлению `-lm`.

Пример `build.zime`:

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

### Кросс-сборка для Windows

Установите MinGW-w64:

```bash
sudo apt install mingw-w64
```

Укажите `target "windows"` в `build.zime`:

```text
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
* добавляет `-static`, если его ещё нет в `flag` или `ldflag`;
* дописывает `.exe` к `out`.

Переопределить компилятор можно явно, например
`compiler "i686-w64-mingw32-gcc"` для 32-битного Windows. Для этого пути нужен
MinGW-w64 на машине сборки; обычная сборка под Linux его не проверяет.
`zime run` для цели Windows только собирает бинарник, печатает
`Windows target built: ... (run it with wine)` и возвращает статус 1, потому
что исполнение не выполняется.

Без `build.zime` используйте отдельный скрипт:

```bash
./build-windows.sh main.zime app.exe
./build-windows.sh main.zime app.exe -lws2_32
```

`build-windows.sh` вызывает `x86_64-w64-mingw32-gcc` (переопределяется
`ZIME_MINGW_CC`) с `-std=c23 -O2 -static`, транспилируя исходник во временный
каталог. Если имя `.exe` не указано, оно берётся из имени исходника.

Пример программы для Windows:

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

### Кросс-сборка для Android

Поддержка Android использует драйвер Clang из NDK. Укажите `target "android"`
в `build.zime` и либо задайте `ANDROID_CC` как путь к компилятору NDK, либо
добавьте `aarch64-linux-android-clang` в `PATH`:

```bash
export ANDROID_NDK_HOME="$HOME/Android/Sdk/ndk/27.0.12077973"
export ANDROID_CC="$ANDROID_NDK_HOME/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android26-clang"
zime build
adb push build/app /data/local/tmp/zime-app
adb shell chmod +x /data/local/tmp/zime-app
adb shell /data/local/tmp/zime-app
```

Цель Android добавляет `-fPIE` и `-pie`, если эти флаги ещё не заданы.
Для этого пути нужен Android NDK на машине сборки; обычная сборка под Linux
его не проверяет. `zime run` собирает бинарник, печатает подсказку про `adb` вместо попытки
запустить ARM-бинарник на машине сборки, и возвращает статус 1, потому что
исполнение не выполнялось. С этой схемой работают чистые программы Zime и
C-зависимости, собираемые Bionic; `std/linux`, `std/fs` и `vendor/flib` пока
ориентированы на настольный Linux и не входят в поддержку Android.

## Взаимодействие с C

`import c "stdio.h"` вставляет `#include <stdio.h>` в сгенерированный C и
открывает объявления заголовка. Для функций стандартной библиотеки Zime
обычно достаточно `import "std/..."`; `import c` нужен для C API и сторонних
библиотек.

| Zime | C23 | Использование |
| :--- | :--- | :--- |
| `str` | `const char*` | строки и литералы |
| `*char` | `char*` | изменяемые буферы (`malloc`, `fgets`) |
| `*void` | `void*` | `malloc`, `free`, `memcpy`, `memset` |
| `usize` | `size_t` | размеры в байтах |
| `struct stat` | `struct stat` | C-структуры без `typedef` |
| `*FILE` | `FILE*` | `fopen`, `fgets`, `fclose` |

Частые случаи:

* `free((*void)s)`: приведение `str` (`const char*`) к `*void` избавляет от
  предупреждения компилятора.
* `malloc((usize)n)`: приводите размер к `usize`, а результат к нужному типу
  указателя, например `var p *char = (*char)malloc(...)`.
* В вариативных функциях (`execl(..., (*char)nil)`) приводите `nil` к нужному
  типу указателя.
* Для массивов передавайте адрес первого элемента: `pipe(&fds[0])`.
* Для `printf` с 64-битными целыми приводите к `(i64)` или `(long long)` и
  используйте `%lld`.
* После `import c "errno.h"` переменная `errno` читается как переменная;
  `strerror(errno)` возвращает текст ошибки.

Чтение первой строки файла через C API:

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

NeiroG (NG) это движок владения и очистки Zime. Он не меняет среду выполнения
и не добавляет сборщик мусора: он делает очистку C-ресурсов безопасной и почти
автоматической на этапе компиляции. NG включается через `ng "auto"` или
`ng "strict"` в `build.zime`, либо через `--ng=auto|strict` в командной строке.
На этапе компиляции NG:

1. сканирует C-заголовки из `include`, `pkg` и каталогов зависимостей и
   строит контракты функций;
2. объединяет встроенные контракты для C/POSIX API, GLib/GTK/Cairo/JavaScriptCore
   и встроенных помощников `std/json`, `std/path`, `std/env`, `std/browser`,
   `std/str`, `std/io` и `std/collections`;
3. сохраняет контракты в `ng.contracts`;
4. анализирует AST, отслеживает передачу владения и строит план очистки в
   `build/ng/plan.txt`;
5. генератор кода добавляет `__attribute__((cleanup(...)))` локальным
   переменным и отключает двойную очистку после передачи владения;
6. в режиме `strict` NG отклоняет повторное освобождение одной владеющей
   локальной переменной.

Коротко: локальная переменная с ресурсом от известного производителя
очищается на всех выходах из блока, включая ранние `return`. Передача
переменной в `free`, `fclose`, `json_free` или другой потребитель отменяет
автоматическую очистку и считается явным освобождением.

### Режимы

| Режим | Поведение |
| :--- | :--- |
| `off` | NG отключён (по умолчанию) |
| `auto` | сканировать заголовки, анализировать, вставлять очистку; явное освобождение отключает очистку |
| `strict` | как `auto`, плюс проверки конфликтов и повторного освобождения останавливают сборку |

Режим задаётся через `ng "..."` в `build.zime` или `--ng=...` в командной
строке. Чтобы исключить функцию из анализа:

```zime
@ng("off")
func legacy_wrapper(p *void) i32 {
    return 0
}
```

Поддерживаются строки `"off"` и `"auto"`; аннотация ставится только перед
функцией. Для функций без типа результата возвращаемую аннотацию не пишут.

### Контракты

`ng.contracts` это текстовый файл. Комментарии начинаются с `#`; метаданные
кэша записываются как `# meta ...`. Символ `->` в этом формате часть синтаксиса
контрактов, а не исходного кода Zime.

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
| `alloc -> free_fn, nullable` | возвращает новый ресурс, освобождаемый через `free_fn`; результат может быть `nil` |
| `consumes(n)` | забирает владение аргументом `n` |
| `sinks(n)` | поглощает аргумент `n` (например, контейнер) |
| `borrows(n)` | только читает аргумент `n` |
| `returns_borrowed` | результат заимствован и не должен освобождаться |

Несколько правил одной функции разделяются запятыми. `nullable` можно
сочетать с `returns_borrowed`/`borrows`/`sinks` для функций, которые могут
вернуть `nil`. Правила можно дописывать вручную; NG загрузит их при следующем
запуске.

Встроенные выделения включают семейство `malloc`/`calloc`/`realloc`,
`strdup`/`strndup`, `fopen`/`popen`/`opendir`/`dlopen`, конструкторы GLib и
Cairo, а также функции встроенной библиотеки. Например, `path_join`,
`str_clone`, `time_iso`, `browser_url_encode` и `json_stringify` освобождаются
через `free`; `json_parse`, `json_parse_ex` и `json_new_*` освобождаются через
`json_free`. Локальная переменная вроде `var p str = path_join("a", "b")`
получает автоматическую очистку в режиме `auto`, а `path_free(p)` или
`free((*void)p)` её отменяет. Повторный вызов потребителя для одной
переменной выдаёт `NeiroG strict: '<имя>' is released more than once`.

### Команды и кэш

```bash
zime ng scan   [--build build.zime] [--out ng.contracts] [--if-needed]
zime ng show   [--file ng.contracts]
zime ng verify [--file ng.contracts] [--quiet] [function ...]
```

* `scan` сканирует заголовки и пишет `ng.contracts`. Если файл свежий
  (`build_mtime`, `headers_mtime`, `headers_hash`, `header_count`
  совпадают), сканирование пропускается; `--if-needed` включает эту проверку
  явно.
* `show` печатает контракты в читаемом виде.
* `verify` строит ASan/LSan-пробы для выбранных функций и помечает каждый
  контракт как `verified` или `conflict`. В режиме `strict` конфликт
  останавливает сборку.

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

Когда эвристики по имени и сигнатуре неуверенны, NG спрашивает небольшой
нейроклассификатор. Он предсказывает категорию (`alloc` с вероятной функцией
освобождения, `sink`, `borrow`, `consume` или неизвестно).

* веса: `std/neural_ng.weights`; реализация: `std/neural.zime`;
* обучение: `src/ng/neural_train.zime`;
* предсказания применяются только при уверенности выше `0.80`;
* детерминированные правила и `@ng("off")` всегда имеют приоритет.

Нейросеть работает только на этапе анализа и не попадает в сгенерированный C.

### Ограничения

* NG консервативен: ручной `free`, явная передача владения, `consumes` и
  `sinks` обрабатываются осторожно, чтобы не вставить двойное освобождение.
* Автоматическая очистка рассчитана на локальные переменные-указатели.
  Массивы, циклические структуры и владение внутри структур глубоко не
  анализируются.
* Использование ресурса после освобождения, если значение не передаётся
  другому потребителю, текущая строгая проверка не обнаруживает; для таких
  ошибок по-прежнему полезны ASan/LSan.
* Функциональные литералы анализируются как сгенерированные C-функции;
  владение ресурсами через границу литерала не отслеживается.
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

Сборка и запуск:

```bash
zime build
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

NG печатает выведенные правила:

```text
demo_buf_new = alloc -> demo_buf_free, nullable
demo_buf_free = consumes(0)
demo_buf_push = sinks(0)
```

Сгенерированный `build/out.c` содержит помощник и атрибут `cleanup`:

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
возврате из `report(5, 10)`, и при раннем возврате в `report(-1, 7)`.

## Примеры

Все примеры размещены на этой странице; в репозитории лежат только компилятор,
тулчейн и исходники стандартной библиотеки.

### examples/linux

Полный исходник `examples/linux/main.zime`:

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

`examples/zfetch/main.zime` использует `import c` с библиотекой `flib`,
арифметику указателей и явное освобождение памяти:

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

### Остальные примеры

| Пример | Раздел |
| :--- | :--- |
| `examples/import/main.zime`, `examples/import/math.zime` | "Модули и импорт" |
| `examples/linux/main.zime` | "Примеры: examples/linux" |
| `examples/zfetch/main.zime` | "Примеры: examples/zfetch" |
| `examples/ng/main.zime`, `build.zime`, `include/demo_buf.h`, `demo_buf.c` | "NeiroG: examples/ng" |
| `build.zime` | "Сборка: build.zime" |

## Устройство компилятора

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

Конвейер программы:

1. `src/lexer.zime` разбивает исходник на токены.
2. `src/parser.zime` строит AST и раскрывает `import`.
3. При включённом NG `bin/zime-ng` выполняет `zime __ast`, сканирует
   контракты, анализирует AST и пишет `build/ng/plan.txt`.
4. `src/codegen.zime` генерирует `build/out.c`, применяет план NG и пишет
   директивы `#line`, чтобы ошибки C-компилятора указывали на `.zime`-исходник.
5. Выбранный C-компилятор собирает `build/out.c`, явные `csrc`, найденные
   исходники зависимостей и дополнительные библиотеки в `out`.

Сборка через bootstrap (`make`):

1. `build/zime-boot` собирается из `bootstrap/*.c`.
2. `build/zime-boot __transpile src/main.zime build/zime_main_gen.c`.
3. `bin/zime` собирается из `build/zime_main_gen.c`.
4. `bin/zime` транспилирует `src/ng/main.zime` в `src/ng/build/out.c`, из
   которого собирается `bin/zime-ng`.
5. `bin/zime` транспилирует `src/pkg.zime` в `build/zime_pkg_gen.c`, из
   которого собирается `bin/zime-pkg`.

Проверка self-hosting:

```bash
make
./bin/zime __transpile src/main.zime build/self.c
diff -u build/zime_main_gen.c build/self.c
```

Компилятор из C seed не выводит маркеры `#line`, а self-hosted компилятор
выводит; поэтому два сгенерированных C-файла различаются только директивами
`#line` и собираются в эквивалентные программы.

`bin/zime` обрабатывает `__check`, `__ast`, `__transpile`, делегирует
`build`, `run`, `check` и `ng` в `bin/zime-ng`, а `pkg` — в `bin/zime-pkg`.

## Решение проблем

* **`No file specified and build.zime not found`**: передайте файл явно:
  `zime run main.zime` или `zime build main.zime`.
* **`Unknown target: ...`**: `target` принимает только `linux`, `windows` и
  `android`.
* **Аргументы программы не доходят до `main`**: отделяйте их через `--` при
  запуске из `build.zime`: `zime run -- --name zime`.
* **`Unknown NeiroG mode`**: допустимые режимы: `off`, `auto`, `strict`.
* **Результаты `fopen`/`malloc` не очищаются**: включите `ng "auto"` или
  добавьте контракт в `ng.contracts`; для функций с ручным управлением памятью
  используйте `@ng("off")`.
* **Строка не освобождается**: проверьте парную функцию в таблице
  "Динамическая память".
* **`free` предупреждает на `str`**: приведите к `*void`: `free((*void)s)`.
* **Синтаксис указателей и массивов**: Zime пишет `*T` и `[N]T` в исходнике;
  порядок C (`T*`, `T name[N]`) используется только в сгенерированном C и
  C-заголовках.
* **Старые ключевые слова не разбираются**: этот выпуск использует `func`,
  `var`, `:=`, `else if`, фигурные скобки и `import c`; `fn`, `local`,
  `cimport`, `then`/`end` и `->` больше не являются синтаксисом Zime.
* **`bin/zime-ng` или `bin/zime-pkg` отсутствует**: выполните `make` или
  установите через `install.sh`.
* **`std/windows` не собирается на Linux**: модулю нужны заголовки MinGW и
  `target "windows"` или `build-windows.sh`.
* **Основы сборки под Windows**: установите `mingw-w64`, задайте
  `target "windows"` и запускайте `.exe` через `wine`. `std/linux`, `std/fs` и
  `vendor/flib` не собираются под Windows.
* **Сборка под Android не удаётся**: установите NDK, задайте `ANDROID_CC` как
  обёртку Clang для целевой платформы (например,
  `aarch64-linux-android26-clang`) и оставьте `target "android"` в
  `build.zime`. `zime run` только собирает под Android; для запуска
  используйте `adb push`.
* **Сообщается об отсутствующей зависимости**: выполните `zime pkg install`
  для проекта с lock-файлом или `zime pkg add <имя>` /
  `zime pkg add <путь-или-url>`, чтобы объявить новую зависимость. Старая
  команда `zime install` по-прежнему доступна.
* **Ошибка C указывает на сгенерированный код**: сгенерированный файл содержит
  маркеры `#line`, поэтому большинство диагностик показывает исходную строку
  `.zime`; при сомнениях смотрите `build/out.c` в строке, указанной
  компилятором.

## См. также

* [README (English)](../README.md) | [README (Russian)](../README.ru.md)
* [Стандартная библиотека](../std)
* [Расширение VS Code](../editors/vscode)
* [Лицензия MIT](../LICENSE)
