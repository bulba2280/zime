#!/usr/bin/env node
'use strict';

// Standalone Language Server Protocol server for Zime.
// Transport: JSON-RPC 2.0 over stdio with Content-Length headers.

const cp = require('child_process');
const fs = require('fs');
const path = require('path');
const analyzer = require('./analyzer');

const KEYWORDS = [...analyzer.KEYWORDS];

const KEYWORD_DOCS = {
    package: 'Optional package clause at the top of a file. Imports and declarations share one flat namespace.',
    import: 'Import a Zime module or, with `import c`, a C header.',
    func: 'Declare a function or method. Return type follows the parameter list.',
    var: 'Declare a variable. The type may be omitted when an initializer is present.',
    if: 'Conditional statement. Braces are required; else if and else are optional.',
    else: 'Fallback branch of an if statement.',
    for: 'Loop: `for i := range n`, `for init; cond; post`, or `for cond`.',
    range: 'Iterate over 0..n-1 in `for i := range n`. The loop variable is i32.',
    return: 'Return from the current function.',
    break: 'Exit the nearest loop.',
    continue: 'Skip to the next loop iteration.',
    type: 'Declare a struct, a forward struct declaration, or a type alias.',
    struct: 'Declare a structure type after `type Name struct`.',
    nil: 'Null pointer value, emitted as nullptr.',
    true: 'Boolean true.',
    false: 'Boolean false.'
};

const TYPE_DOCS = {
    i32: '32-bit signed integer.',
    i64: '64-bit signed integer.',
    u32: '32-bit unsigned integer.',
    u64: '64-bit unsigned integer.',
    u8: '8-bit unsigned integer.',
    usize: 'Unsigned size type (size_t).',
    f32: '32-bit floating point number.',
    f64: '64-bit floating point number.',
    str: 'Immutable string (const char*).',
    bool: 'Boolean value.',
    void: 'No value.',
    char: 'Character byte.',
    size_t: 'Unsigned size type.'
};

const BUILTINS = {
    printf: ['int printf(const char *format, ...)', 'Formatted output to stdout.'],
    fprintf: ['int fprintf(FILE *stream, const char *format, ...)', 'Formatted output to a stream.'],
    snprintf: ['int snprintf(char *buf, size_t size, const char *format, ...)', 'Bounded formatted output to a buffer.'],
    malloc: ['void *malloc(size_t size)', 'Allocate memory. NeiroG can attach cleanup automatically.'],
    calloc: ['void *calloc(size_t count, size_t size)', 'Allocate zeroed memory.'],
    realloc: ['void *realloc(void *ptr, size_t size)', 'Resize an allocation.'],
    free: ['void free(void *ptr)', 'Release memory.'],
    fopen: ['FILE *fopen(const char *path, const char *mode)', 'Open a file.'],
    fclose: ['int fclose(FILE *stream)', 'Close a file.'],
    strlen: ['size_t strlen(const char *s)', 'String length.'],
    strcmp: ['int strcmp(const char *a, const char *b)', 'Compare strings.'],
    strstr: ['char *strstr(const char *haystack, const char *needle)', 'Find a substring.'],
    memcpy: ['void *memcpy(void *dst, const void *src, size_t n)', 'Copy memory.'],
    memset: ['void *memset(void *dst, int value, size_t n)', 'Fill memory.'],
    fork: ['pid_t fork(void)', 'Create a child process.'],
    execv: ['int execv(const char *path, char *const argv[])', 'Replace the process image.'],
    waitpid: ['pid_t waitpid(pid_t pid, int *status, int options)', 'Wait for a child process.'],
    getenv: ['char *getenv(const char *name)', 'Read an environment variable.'],
    setenv: ['int setenv(const char *name, const char *value, int overwrite)', 'Set an environment variable.'],
    system: ['int system(const char *command)', 'Run a shell command.']
};

const SNIPPETS = [
    {
        label: 'main',
        detail: 'main function returning i32',
        insertText: 'func main() i32 {\n    ${1:return 0}\n}',
        documentation: 'Create a program entry point.'
    },
    {
        label: 'func',
        detail: 'function declaration',
        insertText: 'func ${1:name}(${2:arg i32}) ${3:i32} {\n    ${0}\n}',
        documentation: 'Create a function.'
    },
    {
        label: 'method',
        detail: 'method declaration',
        insertText: 'func (${1:r} *${2:Type}) ${3:name}() {\n    ${0}\n}',
        documentation: 'Create a method with a pointer receiver.'
    },
    {
        label: 'for-range',
        detail: 'for loop over range',
        insertText: 'for ${1:i} := range ${2:10} {\n    ${0}\n}',
        documentation: 'Iterate over 0..n-1.'
    },
    {
        label: 'for',
        detail: 'C-style for loop',
        insertText: 'for ${1:i} := 0; ${1:i} < ${2:10}; ${1:i}++ {\n    ${0}\n}',
        documentation: 'Create a C-style for loop.'
    },
    {
        label: 'if',
        detail: 'if statement',
        insertText: 'if ${1:condition} {\n    ${0}\n}',
        documentation: 'Create a conditional branch.'
    },
    {
        label: 'struct',
        detail: 'struct type declaration',
        insertText: 'type ${1:Name} struct {\n    ${2:field} ${3:i32}\n}',
        documentation: 'Create a struct type.'
    },
    {
        label: 'var',
        detail: 'variable declaration',
        insertText: 'var ${1:name} ${2:i32} = ${3:0}',
        documentation: 'Declare a variable.'
    },
    {
        label: 'func-literal',
        detail: 'function literal',
        insertText: 'var ${1:f} = func(${2:x i32}) i32 {\n    return ${3:x}\n}',
        documentation: 'Create an anonymous function without closure capture.'
    },
    {
        label: 'ng-auto',
        detail: 'build.zime NeiroG mode',
        insertText: 'ng "auto"',
        documentation: 'Enable NeiroG contract analysis and cleanup insertion.'
    }
];

const COMPLETION_KIND = {
    method: 2,
    function: 3,
    variable: 6,
    field: 5,
    struct: 22,
    type: 25,
    keyword: 14,
    snippet: 15
};

let workspaceRoot = process.cwd();
let documentVersion = 0;
const documents = new Map();
const checkTimers = new Map();
const checkSeqs = new Map();
const checkCache = new Map();

function resolveZime() {
    const configured = process.env.ZIME_PATH || 'zime';
    if (configured !== 'zime')
        return configured;
    const local = path.join(workspaceRoot, 'bin', 'zime');
    try {
        if (fs.statSync(local).isFile())
            return local;
    } catch (_) {}
    return configured;
}

function getImportDirs(filename) {
    const dirs = [];
    const add = dir => {
        if (!dir)
            return;
        const resolved = path.resolve(dir);
        if (!dirs.includes(resolved))
            dirs.push(resolved);
    };
    add(workspaceRoot);
    if (filename)
        add(path.dirname(filename));
    if (process.env.ZIME_HOME)
        add(process.env.ZIME_HOME);
    const zime = resolveZime();
    if (zime.includes('/') || zime.includes('\\')) {
        let full = path.resolve(zime);
        try { full = fs.realpathSync(full); } catch (_) {}
        const binDir = path.dirname(full);
        add(binDir);
        add(path.dirname(binDir));
    }
    return dirs;
}

function uriToPath(uri) {
    if (!uri)
        return undefined;
    try {
        if (uri.startsWith('file://'))
            return decodeURIComponent(uri.slice(7));
    } catch (_) {}
    return uri;
}

function lineOffsets(text) {
    const offsets = [0];
    for (let i = 0; i < text.length; i++) {
        if (text[i] === '\n')
            offsets.push(i + 1);
    }
    return offsets;
}

function positionToOffset(text, position) {
    const offsets = lineOffsets(text);
    const line = Math.max(0, Math.min(position.line || 0, offsets.length - 1));
    const lineEnd = line + 1 < offsets.length ? offsets[line + 1] - 1 : text.length;
    return Math.max(offsets[line], Math.min(offsets[line] + (position.character || 0), lineEnd));
}

function offsetToPosition(text, offset) {
    const offsets = lineOffsets(text);
    let lo = 0;
    let hi = offsets.length - 1;
    while (lo < hi) {
        const mid = (lo + hi + 1) >> 1;
        if (offsets[mid] <= offset)
            lo = mid;
        else
            hi = mid - 1;
    }
    return { line: lo, character: Math.max(0, offset - offsets[lo]) };
}

function analyzeDocument(doc) {
    doc.analysis = analyzer.analyze(doc.text, {
        filename: doc.filename,
        importDirs: getImportDirs(doc.filename)
    });
    return doc.analysis;
}

function tokenAt(analysis, offset) {
    const tokens = analysis.tokens || [];
    for (let i = tokens.length - 1; i >= 0; i--) {
        const token = tokens[i];
        if (token.start <= offset && offset <= token.end)
            return token;
    }
    return null;
}

function rangeForProblem(text, problem) {
    const offsets = lineOffsets(text);
    const line = Math.max(0, Math.min((problem.line || 1) - 1, offsets.length - 1));
    const lineStart = offsets[line];
    const lineEnd = line + 1 < offsets.length ? offsets[line + 1] - 1 : text.length;
    let start = Math.max(0, Math.min((problem.column || 1) - 1, lineEnd - lineStart));
    let end = Math.min(start + 1, lineEnd - lineStart);
    if (end <= start)
        start = Math.max(0, end - 1);
    return {
        start: { line, character: start },
        end: { line, character: end }
    };
}

function parseCheckErrors(stderr) {
    const errors = [];
    const pattern = /^(.*):(\d+):(\d+): error: (.*)$/;
    for (const line of String(stderr).split(/\r?\n/)) {
        const match = line.match(pattern);
        if (match) {
            errors.push({
                line: Number(match[2]),
                column: Number(match[3]),
                message: match[4]
            });
            continue;
        }
        const help = line.match(/^help:\s+(.*)$/);
        if (help && errors.length > 0)
            errors[errors.length - 1].message += ' (' + help[1] + ')';
    }
    return errors;
}

function publishDiagnostics(uri) {
    const doc = documents.get(uri);
    if (!doc)
        return;
    const analysis = analyzeDocument(doc);
    const problems = analyzer.collectSemanticProblems(analysis).concat(checkCache.get(uri) || []);
    const seen = new Set();
    const diagnostics = [];
    for (const problem of problems) {
        const key = `${problem.line}:${problem.column}:${problem.message}`;
        if (seen.has(key))
            continue;
        seen.add(key);
        diagnostics.push({
            range: rangeForProblem(doc.text, problem),
            severity: 1,
            source: 'zime',
            message: problem.message
        });
    }
    notify('textDocument/publishDiagnostics', { uri, diagnostics });
}

function scheduleCompilerCheck(uri) {
    const previous = checkTimers.get(uri);
    if (previous)
        clearTimeout(previous);
    const timer = setTimeout(() => {
        checkTimers.delete(uri);
        const doc = documents.get(uri);
        if (!doc)
            return;
        const seq = (checkSeqs.get(uri) || 0) + 1;
        checkSeqs.set(uri, seq);
        let child;
        try {
            child = cp.spawn(resolveZime(), ['check', '-'], {
                cwd: doc.filename ? path.dirname(doc.filename) : workspaceRoot
            });
        } catch (_) {
            return;
        }
        let stderr = '';
        child.stdout.on('data', () => {});
        child.stderr.on('data', chunk => { stderr += chunk.toString(); });
        child.on('error', () => {});
        child.on('close', () => {
            if (checkSeqs.get(uri) !== seq)
                return;
            checkCache.set(uri, parseCheckErrors(stderr));
            publishDiagnostics(uri);
        });
        child.stdin.on('error', () => {});
        child.stdin.end(doc.text);
    }, 220);
    checkTimers.set(uri, timer);
}

function currentWord(text, position) {
    const offset = positionToOffset(text, position);
    const lineStart = text.lastIndexOf('\n', offset - 1) + 1;
    let start = offset;
    while (start > lineStart && /[A-Za-z0-9_]/.test(text[start - 1]))
        start--;
    let end = offset;
    while (end < text.length && /[A-Za-z0-9_]/.test(text[end]))
        end++;
    return { word: text.slice(start, end), start, end, offset };
}

function memberChainBefore(text, offset) {
    const before = text.slice(0, offset);
    const chainMatch = before.match(
        /([A-Za-z_][A-Za-z0-9_]*(?:\s*\[[^\]]*\])?(?:\s*\.\s*[A-Za-z_][A-Za-z0-9_]*(?:\s*\[[^\]]*\])?)*)\s*\.\s*$/
    );
    return chainMatch ? chainMatch[1] : null;
}

function completionItem(label, kind, detail, documentation, insertText, insertTextFormat) {
    const item = { label, kind };
    if (detail)
        item.detail = detail;
    if (documentation) {
        item.documentation = {
            kind: 'markdown',
            value: Array.isArray(documentation) ? documentation.join('\n\n') : documentation
        };
    }
    if (insertText) {
        item.insertText = insertText;
        item.insertTextFormat = insertTextFormat || 1;
    }
    return item;
}

function provideCompletions(uri, position) {
    const doc = documents.get(uri);
    if (!doc)
        return [];
    const analysis = analyzeDocument(doc);
    const offset = positionToOffset(doc.text, position);
    const wordInfo = currentWord(doc.text, position);
    const chain = memberChainBefore(doc.text, offset);
    if (chain) {
        const { variables } = analyzer.collectVisibleVariables(analysis, offset);
        const chainType = analyzer.resolveChainType(chain, variables, analysis);
        const structure = analyzer.resolveStruct(chainType, analysis);
        if (!structure)
            return [];
        return [...structure.fields.values()].map(field => completionItem(
            field.name,
            COMPLETION_KIND.field,
            field.type,
            `Field of \`${structure.name}\` (line ${field.line})`
        )).concat([...structure.methods.values()].map(method => completionItem(
            method.name,
            COMPLETION_KIND.method,
            analyzer.formatSignature(method),
            `Method of \`${structure.name}\` (line ${method.line})`
        )));
    }

    const items = [];
    const seen = new Set();
    const add = item => {
        if (seen.has(item.label))
            return;
        seen.add(item.label);
        items.push(item);
    };

    const { fn, variables } = analyzer.collectVisibleVariables(analysis, offset);
    for (const variable of variables) {
        add(completionItem(
            variable.name,
            COMPLETION_KIND.variable,
            variable.type,
            `${variable.kind === 'parameter' ? 'Parameter' : 'Local variable'}` +
                (fn ? ` of \`${fn.name}\`` : '')
        ));
    }
    for (const item of analysis.functionList) {
        if (item.isPrototype)
            continue;
        add(completionItem(
            item.name,
            COMPLETION_KIND.function,
            item.returnType === 'void' ? 'func' : `func returns ${item.returnType}`,
            '```zime\n' + analyzer.formatSignature(item) + '\n```'
        ));
    }
    for (const structure of analysis.structs.values()) {
        const fields = [...structure.fields.values()]
            .map(field => `- \`${field.name} ${field.type}\``)
            .join('\n');
        add(completionItem(
            structure.name,
            COMPLETION_KIND.struct,
            'struct',
            `**struct ${structure.name}**` + (fields ? '\n\n' + fields : '')
        ));
    }
    for (const alias of analysis.aliases.values()) {
        add(completionItem(
            alias.name,
            COMPLETION_KIND.type,
            `type = ${alias.type}`,
            `\`type ${alias.name} = ${alias.type}\``
        ));
    }
    for (const keyword of KEYWORDS) {
        add(completionItem(
            keyword,
            COMPLETION_KIND.keyword,
            'keyword',
            KEYWORD_DOCS[keyword] || ''
        ));
    }
    for (const type of analyzer.BUILTIN_TYPES) {
        add(completionItem(type, COMPLETION_KIND.type, 'type', TYPE_DOCS[type] || ''));
    }
    for (const name of analyzer.BUILTIN_FUNCTIONS) {
        const info = BUILTINS[name];
        add(completionItem(
            name,
            COMPLETION_KIND.function,
            info ? 'C / flib' : 'built-in function',
            info ? `\`${info[0]}\`\n\n${info[1]}` : ''
        ));
    }
    for (const snippet of SNIPPETS) {
        add(completionItem(
            snippet.label,
            COMPLETION_KIND.snippet,
            snippet.detail,
            snippet.documentation,
            snippet.insertText,
            2
        ));
    }
    return items;
}

function provideHover(uri, position) {
    const doc = documents.get(uri);
    if (!doc)
        return null;
    const analysis = analyzeDocument(doc);
    const info = currentWord(doc.text, position);
    if (!info.word)
        return null;
    if (analyzer.isInsideCommentOrString(doc.text, info.offset))
        return null;
    const range = {
        start: offsetToPosition(doc.text, info.start),
        end: offsetToPosition(doc.text, info.end)
    };

    const chain = memberChainBefore(doc.text, info.start);
    if (chain) {
        const { variables } = analyzer.collectVisibleVariables(analysis, info.offset);
        const chainType = analyzer.resolveChainType(chain, variables, analysis);
        const found = analyzer.findField(chainType, info.word, analysis);
        if (found) {
            return {
                contents: {
                    kind: 'markdown',
                    value: `**field** \`${found.field.name} ${found.field.type}\`\n\n` +
                        `structure \`${found.owner.name}\``
                },
                range
            };
        }
    }

    const { fn, variables } = analyzer.collectVisibleVariables(analysis, info.offset);
    for (let i = variables.length - 1; i >= 0; i--) {
        const variable = variables[i];
        if (variable.name !== info.word)
            continue;
        return {
            contents: {
                kind: 'markdown',
                value: `**${variable.kind === 'parameter' ? 'parameter' : 'local'}** ` +
                    `\`${variable.name} ${variable.type}\`` +
                    (fn ? `\n\nfunction \`${fn.name}\`` : '')
            },
            range
        };
    }
    const userFunction = analysis.functions.get(info.word);
    if (userFunction) {
        return {
            contents: {
                kind: 'markdown',
                value: '```zime\n' + analyzer.formatSignature(userFunction) + '\n```' +
                    (userFunction.isPrototype ? '\n\nforward declaration' : '')
            },
            range
        };
    }
    const structure = analysis.structs.get(info.word);
    if (structure) {
        const fields = [...structure.fields.values()]
            .map(field => `- \`${field.name} ${field.type}\``)
            .join('\n');
        return {
            contents: {
                kind: 'markdown',
                value: `**struct ${structure.name}**` + (fields ? '\n\n' + fields : '')
            },
            range
        };
    }
    const alias = analysis.aliases.get(info.word);
    if (alias) {
        return {
            contents: {
                kind: 'markdown',
                value: `\`type ${alias.name} = ${alias.type}\``
            },
            range
        };
    }
    if (BUILTINS[info.word]) {
        return {
            contents: {
                kind: 'markdown',
                value: `\`${BUILTINS[info.word][0]}\`\n\n${BUILTINS[info.word][1]}`
            },
            range
        };
    }
    if (KEYWORD_DOCS[info.word]) {
        return {
            contents: { kind: 'markdown', value: `**${info.word}**: ${KEYWORD_DOCS[info.word]}` },
            range
        };
    }
    if (TYPE_DOCS[info.word]) {
        return {
            contents: { kind: 'markdown', value: `**${info.word}**: ${TYPE_DOCS[info.word]}` },
            range
        };
    }
    return null;
}

function documentSymbols(uri) {
    const doc = documents.get(uri);
    if (!doc)
        return [];
    const analysis = analyzeDocument(doc);
    const symbols = [];
    for (const fn of analysis.functionList) {
        if (fn.imported)
            continue;
        const start = offsetToPosition(doc.text, fn.startOffset);
        const end = offsetToPosition(doc.text, Math.max(fn.startOffset, fn.endOffset));
        symbols.push({
            name: fn.name,
            kind: 12,
            detail: analyzer.formatSignature(fn),
            range: { start, end },
            selectionRange: { start, end: { line: start.line, character: start.character + fn.name.length } }
        });
    }
    for (const structure of analysis.structs.values()) {
        const line = Math.max(0, structure.line - 1);
        const textLine = doc.text.split('\n')[line] || '';
        const startChar = textLine.indexOf(structure.name);
        const start = { line, character: Math.max(0, startChar) };
        const end = { line, character: start.character + structure.name.length };
        symbols.push({
            name: structure.name,
            kind: 23,
            detail: 'struct',
            range: { start, end },
            selectionRange: { start, end }
        });
    }
    return symbols;
}

function definition(uri, position) {
    const doc = documents.get(uri);
    if (!doc)
        return null;
    const analysis = analyzeDocument(doc);
    const info = currentWord(doc.text, position);
    if (!info.word)
        return null;
    const fn = analysis.functions.get(info.word);
    if (fn && !fn.imported) {
        const start = offsetToPosition(doc.text, fn.startOffset);
        return {
            uri,
            range: {
                start,
                end: { line: start.line, character: start.character + fn.name.length }
            }
        };
    }
    const structure = analysis.structs.get(info.word);
    if (structure && structure.line) {
        const line = structure.line - 1;
        const col = Math.max(0, (structure.col || 1) - 1);
        return {
            uri,
            range: {
                start: { line, character: col },
                end: { line, character: col + info.word.length }
            }
        };
    }
    return null;
}

function send(message) {
    const text = JSON.stringify(message);
    const header = `Content-Length: ${Buffer.byteLength(text, 'utf8')}\r\n\r\n`;
    process.stdout.write(header + text);
}

function notify(method, params) {
    send({ jsonrpc: '2.0', method, params });
}

function respond(id, result) {
    send({ jsonrpc: '2.0', id, result });
}

function respondError(id, code, message) {
    send({ jsonrpc: '2.0', id, error: { code, message } });
}

function handleMessage(message) {
    if (!message || typeof message !== 'object')
        return;
    const { id, method, params } = message;

    if (method === 'initialize') {
        const root = params && (params.rootUri || params.rootPath);
        if (root)
            workspaceRoot = uriToPath(root) || root;
        respond(id, {
            capabilities: {
                textDocumentSync: 1,
                completionProvider: {
                    triggerCharacters: ['.', '@'],
                    resolveProvider: false
                },
                hoverProvider: true,
                documentSymbolProvider: true,
                definitionProvider: true
            },
            serverInfo: { name: 'zime-lsp', version: '0.7.0' }
        });
        return;
    }
    if (method === 'initialized')
        return;
    if (method === 'shutdown') {
        respond(id, null);
        return;
    }
    if (method === 'exit') {
        process.exit(0);
    }

    if (method === 'textDocument/didOpen') {
        const item = params.textDocument;
        const filename = uriToPath(item.uri);
        documents.set(item.uri, {
            uri: item.uri,
            filename,
            languageId: item.languageId,
            version: item.version,
            text: item.text,
            analysis: null
        });
        publishDiagnostics(item.uri);
        scheduleCompilerCheck(item.uri);
        return;
    }
    if (method === 'textDocument/didChange') {
        const item = params.textDocument;
        const doc = documents.get(item.uri);
        if (!doc)
            return;
        doc.version = item.version;
        const change = params.contentChanges && params.contentChanges[0];
        if (change)
            doc.text = change.text;
        documentVersion++;
        publishDiagnostics(item.uri);
        scheduleCompilerCheck(item.uri);
        return;
    }
    if (method === 'textDocument/didClose') {
        const uri = params.textDocument.uri;
        const timer = checkTimers.get(uri);
        if (timer)
            clearTimeout(timer);
        checkTimers.delete(uri);
        checkCache.delete(uri);
        documents.delete(uri);
        notify('textDocument/publishDiagnostics', { uri, diagnostics: [] });
        return;
    }
    if (method === 'textDocument/didSave') {
        const uri = params.textDocument.uri;
        const doc = documents.get(uri);
        if (doc && params.text)
            doc.text = params.text;
        publishDiagnostics(uri);
        scheduleCompilerCheck(uri);
        return;
    }
    if (method === 'textDocument/completion') {
        respond(id, provideCompletions(params.textDocument.uri, params.position));
        return;
    }
    if (method === 'textDocument/hover') {
        respond(id, provideHover(params.textDocument.uri, params.position));
        return;
    }
    if (method === 'textDocument/documentSymbol') {
        respond(id, documentSymbols(params.textDocument.uri));
        return;
    }
    if (method === 'textDocument/definition') {
        respond(id, definition(params.textDocument.uri, params.position));
        return;
    }
    if (id !== undefined && method !== '$/cancelRequest' && method !== '$/setTrace') {
        respondError(id, -32601, `Method not found: ${method}`);
    }
}

let inputBuffer = Buffer.alloc(0);

function processInput() {
    while (true) {
        const headerEnd = inputBuffer.indexOf('\r\n\r\n');
        if (headerEnd < 0)
            return;
        const header = inputBuffer.slice(0, headerEnd).toString('utf8');
        const match = header.match(/Content-Length:\s*(\d+)/i);
        if (!match) {
            inputBuffer = inputBuffer.slice(headerEnd + 4);
            continue;
        }
        const length = Number(match[1]);
        const total = headerEnd + 4 + length;
        if (inputBuffer.length < total)
            return;
        const body = inputBuffer.slice(headerEnd + 4, total).toString('utf8');
        inputBuffer = inputBuffer.slice(total);
        let message;
        try {
            message = JSON.parse(body);
        } catch (_) {
            continue;
        }
        try {
            handleMessage(message);
        } catch (err) {
            if (message && message.id !== undefined)
                respondError(message.id, -32603, String(err && err.message || err));
        }
    }
}

process.stdin.on('data', chunk => {
    inputBuffer = Buffer.concat([inputBuffer, chunk]);
    processInput();
});
process.stdin.on('end', () => process.exit(0));
