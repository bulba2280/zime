<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/zime-white.svg">
    <img src="assets/zime.svg" alt="zime" width="180">
  </picture>
</p>

<h1 align="center"><em>zime-lang</em></h1>

<h2 align="center"><em>Compiler, toolchain and standard library sources.</em></h2>

<p align="center">
  <a href="README.md"><img src="https://img.shields.io/badge/English-2ea44f?style=for-the-badge" alt="English"></a>
  <a href="README.ru.md"><img src="https://img.shields.io/badge/Русский-blue?style=for-the-badge" alt="Русский"></a>
</p>

<p align="center">
  <a href="https://bulba2280.github.io/zime/"><img src="https://img.shields.io/badge/Docs-Website-blue?style=for-the-badge" alt="Docs"></a>
  <a href="https://github.com/bulba2280/zime/blob/main/LICENSE"><img src="https://img.shields.io/badge/License-MIT-yellow?style=for-the-badge" alt="License"></a>
</p>

Zime is a small compiled language with Go-like syntax and C23 semantics.
Source code is transpiled to C23 and built with the system compiler. There is
no garbage collector, virtual machine or global variables. NeiroG (NG), the
built-in ownership analyser, inserts automatic cleanup for C resources and
bundled library allocations.

Documentation, installation instructions and all examples live on the
documentation site: [English](https://bulba2280.github.io/zime/) |
[Russian](https://bulba2280.github.io/zime/ru.html).

## Quick start

```bash
curl -fsSL https://raw.githubusercontent.com/bulba2280/zime/main/install.sh | sh
zime init myapp
cd myapp
zime build
zime run
```

## Build

Requirements: `gcc` with `-std=c23` support, `make`, `sh`.

```bash
make
```

`make` builds `bin/zime` and `bin/zime-ng`. `make clean` removes `build/` and
`src/ng/build/`.

## Documentation

- [Documentation site](https://bulba2280.github.io/zime/)
- [Documentation sources](docs/)
- [License](LICENSE)

MIT.
