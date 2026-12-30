# Zime for VS Code

Syntax highlighting, file icons, smart completions, hover hints, signature
help and diagnostics for `.zime` files in VS Code and VSCodium.

## Install

```sh
# VS Code
mkdir -p ~/.vscode/extensions/zime-lang.zime-0.1.0
cp -r . ~/.vscode/extensions/zime-lang.zime-0.1.0/

# VSCodium
mkdir -p ~/.vscode-oss/extensions/zime-lang.zime-0.1.0
cp -r . ~/.vscode-oss/extensions/zime-lang.zime-0.1.0/
```

Restart the editor and open a file with the `.zime` extension.

## Features

- syntax highlighting for Go-like Zime syntax: `package`, `import` and
  `import c`, `func` functions and methods, `var`, `:=`, `type Name struct`,
  aliases, `if`/`else`, `for`/`range`, `nil`/`true`/`false`, and `@ng`
  annotations;
- completions for local variables and parameters, functions, structs, aliases,
  fields and methods after `.`, keywords, built-in C and standard library
  functions, and snippets;
- hover information for variables, fields, function signatures, structs,
  aliases, keywords, C functions and standard library helpers;
- signature help while typing call arguments;
- diagnostics from the local semantic analyzer and from `zime check -`:
  unknown struct fields, wrong argument counts, parser errors and NeiroG strict
  ownership conflicts.

## Files

- `syntaxes/zime.tmLanguage.json`: TextMate grammar;
- `language-configuration.json`: brackets, comments, indentation rules;
- `icons/`: language and extension icons;
- `analyzer.js`: `.zime` parser used by completions, hover and semantic checks;
- `extension.js`: VS Code providers and diagnostics;
- `lsp-server.js`: standalone Language Server Protocol server for any editor
  that supports LSP.

## Settings

- `zime.executablePath`: path to the `zime` binary. The default `zime` looks in
  `PATH` and also checks `./bin/zime` and `./zime` in the workspace;
- `zime.enableDiagnostics`: run `zime check` on open, change and save (enabled
  by default).

## Standalone LSP server

`lsp-server.js` speaks JSON-RPC 2.0 over stdio with `Content-Length` framing
and has no npm dependencies beyond Node.js. It supports initialize/shutdown,
text document sync, completion, hover, document symbols and go-to-definition,
plus debounced `zime check` diagnostics.

```sh
node editors/vscode/lsp-server.js
```

Point an LSP-capable editor at that command for file type `zime`. Set
`ZIME_PATH` if `zime` is not on `PATH`. The server looks for `ZIME_HOME`,
`./bin/zime` and imports relative to the document and workspace.

Check the JavaScript sources without a bundler:

```sh
cd editors/vscode
npm run check
```
