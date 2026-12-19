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
  <a href="https://github.com/bulba2280/zime#readme"><img src="https://img.shields.io/badge/Документация-README-blue?style=for-the-badge" alt="Документация"></a>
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

<h1 align="center"><em>Структура</em></h1>

```
src/            исходники компилятора (лексер, парсер, AST, кодоген)
include/        заголовки C-библиотеки flib
lib/            статическая библиотека libflib.a
examples/       примеры на zime
editors/vscode/ расширение VS Code: подсветка, иконка, подсказки и проверка
assets/         логотип zime в SVG и PNG
build/          сгенерированный C и собранные программы
Makefile
build.zime      конфигурация сборки примера
compile_flags.txt
install.sh      скрипт установки
```

<h1 align="center"><em>Сборка</em></h1>

```
make
```

<h2 align="center"><em>Собрать пример из build.zime</em></h2>

```
./zime build
```

<h2 align="center"><em>Собрать и запустить</em></h2>

```
./zime run
```

<h2 align="center"><em>Запустить произвольный файл</em></h2>

```
./zime run examples/zfetch.zime
```

<h2 align="center"><em>Проверить синтаксис и семантику без сборки</em></h2>

```
./zime check examples/zfetch.zime
```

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

  * `zime.executablePath`: путь к компилятору `zime` (по умолчанию `zime`, ищется в `PATH` или `./zime` в корне проекта);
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

<h1 align="center"><em>Возможности</em></h1>

  * типы: `i32`, `u8`, `f32`, `f64`, `str`, `bool`, указатели, массивы, структуры;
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
