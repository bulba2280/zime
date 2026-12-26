<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/zime-white.svg">
    <img src="assets/zime.svg" alt="zime" width="180">
  </picture>
</p>

<h1 align="center"><em>zime-lang</em></h1>

<h2 align="center"><em>Исходники компилятора, тулчейна и стандартной библиотеки.</em></h2>

<p align="center">
  <a href="README.md"><img src="https://img.shields.io/badge/English-2ea44f?style=for-the-badge" alt="English"></a>
  <a href="README.ru.md"><img src="https://img.shields.io/badge/Русский-blue?style=for-the-badge" alt="Русский"></a>
</p>

<p align="center">
  <a href="https://bulba2280.github.io/zime/ru.html"><img src="https://img.shields.io/badge/Документация-Сайт-blue?style=for-the-badge" alt="Документация"></a>
  <a href="https://github.com/bulba2280/zime/blob/main/LICENSE"><img src="https://img.shields.io/badge/Лицензия-MIT-yellow?style=for-the-badge" alt="Лицензия"></a>
</p>

Zime: небольшой компилируемый язык с синтаксисом в духе Lua. Исходный код
транспилируется в C23 и собирается системным компилятором. Сборщика мусора,
виртуальной машины и глобальных переменных нет.

Документация, установка и все примеры находятся на сайте:
[русский](https://bulba2280.github.io/zime/ru.html) |
[английский](https://bulba2280.github.io/zime/). Этот репозиторий
предназначен для разработки компилятора и тулчейна.

## Требования

- `gcc` с поддержкой `-std=c23`, `make`, `sh`
- MinGW-w64 для кросс-сборки под Windows (`x86_64-w64-mingw32-gcc` или
  `ZIME_MINGW_CC`)
- Python 3 для сборки сайта документации
- `vendor/flib/lib/libflib.a` уже лежит в репозитории

## Сборка

```bash
make
./bin/zime check src/main.zime
```

`make` собирает `bin/zime` и `bin/zime-ng`. `make clean` удаляет `build/` и
`src/ng/build/`.

Проверка self-hosting:

```bash
make
./bin/zime __transpile src/main.zime build/self.c
diff build/zime_main_gen.c build/self.c
```

Сайт документации:

```bash
make docs
```

## Структура

```text
src/                  ядро компилятора на Zime
  lexer.zime          лексер
  parser.zime         парсер, AST, импорт модулей
  codegen.zime        генерация C23, атрибуты cleanup
  paths.zime          ZIME_HOME и поиск путей
  zng_plan.zime       план NG для кодогенератора
  ng_ast_bridge.zime  сериализация AST в S-выражения
  main.zime           CLI: __check, __ast, __transpile, делегирование NG

src/ng/               self-hosted сборка и фронтенд NeiroG
  main.zime           CLI build/run/check/ng
  driver.zime         сборка проекта и вызов компилятора
  config.zime         разбор build.zime и команда компиляции
  scan.zime           сканирование заголовков и эвристики контрактов
  contracts.zime      формат ng.contracts
  analyze.zime        анализ AST и план очистки
  verify.zime         ASan/LSan-пробы (ng verify)
  ast.zime            разбор AST из S-выражений
  neural_ng.zime      применение нейропредсказаний
  neural_train.zime   обучение весов
  util.zime           строковые и файловые утилиты
  build.zime          конфигурация сборки bin/zime-ng

bootstrap/            C seed-компилятор только для stage 0
std/                  стандартная библиотека на Zime
vendor/flib/          C-библиотека flib: заголовок и статический архив
editors/vscode/       расширение VS Code
docs/                 исходники и собранные файлы сайта документации
assets/               логотип Zime в SVG и PNG
bin/                  собранные бинарники zime и zime-ng
build/                сгенерированный C и артефакты сборки
Makefile
build-windows.sh      отдельный скрипт кросс-сборки под Windows
compile_flags.txt
install.sh            скрипт установки из исходников
```

## Компилятор

`bin/zime` обрабатывает `__check`, `__ast` и `__transpile`, а `build`, `run`,
`check` и `ng` делегирует в `bin/zime-ng`.

Конвейер сборки:

1. `src/lexer.zime` разбивает исходник на токены.
2. `src/parser.zime` строит AST и раскрывает `import`.
3. При включённом NeiroG `bin/zime-ng` вызывает `zime __ast`, сканирует
   заголовки, анализирует AST и пишет `build/ng/plan.txt`.
4. `src/codegen.zime` генерирует `build/out.c` и применяет план NG.
5. Выбранный C-компилятор собирает `build/out.c` и исходники проекта в
   выходной бинарник.

Сборка с нуля:

1. Из `bootstrap/*.c` собирается `build/zime-boot`.
2. `build/zime-boot __transpile src/main.zime build/zime_main_gen.c`.
3. Из `build/zime_main_gen.c` собирается `bin/zime`.
4. `bin/zime` транспилирует `src/ng/main.zime` в `src/ng/build/out.c`, из
   которого собирается `bin/zime-ng`.

## NeiroG

NeiroG (NG) анализирует владение ресурсами C API и вставляет очистку. Режимы:
`off`, `auto`, `strict`; контракты кэшируются в `ng.contracts`. Сканер,
анализатор, верификатор и интеграция со сборкой лежат в `src/ng/`.

Если эвристики по имени и сигнатуре не дают ответа, NG использует небольшой
нейроклассификатор из `std/neural.zime` с весами в `std/neural_ng.weights`.
Веса пересоздаются через `src/ng/neural_train.zime`.

## Кросс-сборка под Windows

```bash
sudo apt install mingw-w64
./build-windows.sh main.zime app.exe
./build-windows.sh main.zime app.exe -lws2_32
```

Скрипт по умолчанию вызывает `x86_64-w64-mingw32-gcc`; компилятор
переопределяется переменной `ZIME_MINGW_CC`. Для сборки через `bin/zime`
укажите `target "windows"` в `build.zime`.

## Сайт документации

Исходники лежат в `docs/zime.en.md` и `docs/zime.ru.md`. `docs/build_site.py`
собирает `docs/index.html`, `docs/ru.html` и статические файлы. Документация и
примеры публикуются на сайте. Push в `main` с изменениями в `docs/` запускает
деплой через `.github/workflows/pages.yml`.

## Поддержка редакторов

В `editors/vscode/` лежит расширение для VS Code и VSCodium с подсветкой
синтаксиса, сниппетами, автодополнением, подсказками и диагностикой.

## Лицензия

MIT. См. [LICENSE](LICENSE).
