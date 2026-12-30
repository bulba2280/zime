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

Zime: небольшой компилируемый язык с Go-подобным синтаксисом и семантикой C23.
Исходный код транспилируется в C23 и собирается системным компилятором.
Сборщика мусора, виртуальной машины и глобальных переменных нет. NeiroG (NG),
встроенный анализатор владения, автоматически вставляет очистку ресурсов C и
выделений встроенных библиотек.

Документация, установка и все примеры находятся на сайте:
[русский](https://bulba2280.github.io/zime/ru.html) |
[английский](https://bulba2280.github.io/zime/).

## Быстрый старт

```bash
curl -fsSL https://raw.githubusercontent.com/bulba2280/zime/main/install.sh | sh
zime init myapp
cd myapp
zime build
zime run
```

## Сборка

Требования: `gcc` с поддержкой `-std=c23`, `make`, `sh`.

```bash
make
```

`make` собирает `bin/zime` и `bin/zime-ng`. `make clean` удаляет `build/` и
`src/ng/build/`.

## Документация

- [Сайт документации](https://bulba2280.github.io/zime/ru.html)
- [Исходники документации](docs/)
- [Лицензия](LICENSE)

MIT.
