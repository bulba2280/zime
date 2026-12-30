'use strict';

const vscode = require('vscode');
const cp = require('child_process');
const fs = require('fs');
const path = require('path');
const analyzer = require('./analyzer');

const output = vscode.window.createOutputChannel('zime');
const diagnostics = vscode.languages.createDiagnosticCollection('zime');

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
    str: 'String (const char*).',
    bool: 'Boolean value.',
    void: 'No value.',
    char: 'Character byte.',
    size_t: 'Unsigned size type.',
    int8_t: '8-bit signed integer.',
    int16_t: '16-bit signed integer.',
    int32_t: '32-bit signed integer.',
    int64_t: '64-bit signed integer.',
    uint8_t: '8-bit unsigned integer.',
    uint16_t: '16-bit unsigned integer.',
    uint32_t: '32-bit unsigned integer.',
    uint64_t: '64-bit unsigned integer.'
};

const BUILTIN_FUNCTIONS_INFO = {
    printf: { sig: 'int printf(const char *format, ...)', doc: 'Formatted output to stdout.' },
    fprintf: { sig: 'int fprintf(FILE *stream, const char *format, ...)', doc: 'Formatted output to a stream.' },
    sprintf: { sig: 'int sprintf(char *buf, const char *format, ...)', doc: 'Format into a buffer. Prefer snprintf.' },
    snprintf: { sig: 'int snprintf(char *buf, size_t size, const char *format, ...)', doc: 'Bounded formatted output to a buffer.' },
    puts: { sig: 'int puts(const char *s)', doc: 'Print a string followed by a newline.' },
    getchar: { sig: 'int getchar(void)', doc: 'Read one byte from stdin.' },
    fopen: { sig: 'FILE *fopen(const char *path, const char *mode)', doc: 'Open a file. NeiroG can insert fclose cleanup.' },
    fclose: { sig: 'int fclose(FILE *stream)', doc: 'Close a file stream.' },
    fgets: { sig: 'char *fgets(char *buf, int size, FILE *stream)', doc: 'Read a line from a file.' },
    fputs: { sig: 'int fputs(const char *s, FILE *stream)', doc: 'Write a string to a stream.' },
    fread: { sig: 'size_t fread(void *buf, size_t size, size_t count, FILE *stream)', doc: 'Read a block of data.' },
    fwrite: { sig: 'size_t fwrite(const void *buf, size_t size, size_t count, FILE *stream)', doc: 'Write a block of data.' },
    scanf: { sig: 'int scanf(const char *format, ...)', doc: 'Formatted input from stdin.' },
    sscanf: { sig: 'int sscanf(const char *str, const char *format, ...)', doc: 'Parse a string with a format.' },
    malloc: { sig: 'void *malloc(size_t size)', doc: 'Allocate memory. NeiroG can attach free cleanup.' },
    calloc: { sig: 'void *calloc(size_t count, size_t size)', doc: 'Allocate zeroed memory.' },
    realloc: { sig: 'void *realloc(void *ptr, size_t size)', doc: 'Resize an allocation.' },
    free: { sig: 'void free(void *ptr)', doc: 'Release memory.' },
    memcpy: { sig: 'void *memcpy(void *dst, const void *src, size_t n)', doc: 'Copy non-overlapping memory.' },
    memmove: { sig: 'void *memmove(void *dst, const void *src, size_t n)', doc: 'Copy possibly overlapping memory.' },
    memset: { sig: 'void *memset(void *dst, int value, size_t n)', doc: 'Fill memory with a byte value.' },
    strlen: { sig: 'size_t strlen(const char *s)', doc: 'String length.' },
    strcmp: { sig: 'int strcmp(const char *a, const char *b)', doc: 'Compare strings.' },
    strncmp: { sig: 'int strncmp(const char *a, const char *b, size_t n)', doc: 'Compare the first n bytes.' },
    strcpy: { sig: 'char *strcpy(char *dst, const char *src)', doc: 'Copy a string.' },
    strncpy: { sig: 'char *strncpy(char *dst, const char *src, size_t n)', doc: 'Copy a bounded string.' },
    strcat: { sig: 'char *strcat(char *dst, const char *src)', doc: 'Append a string.' },
    strstr: { sig: 'char *strstr(const char *haystack, const char *needle)', doc: 'Find a substring.' },
    strchr: { sig: 'char *strchr(const char *s, int c)', doc: 'Find a character in a string.' },
    strtok: { sig: 'char *strtok(char *s, const char *delim)', doc: 'Split a string into tokens.' },
    atoi: { sig: 'int atoi(const char *s)', doc: 'Parse an integer.' },
    atol: { sig: 'long atol(const char *s)', doc: 'Parse a long integer.' },
    atof: { sig: 'double atof(const char *s)', doc: 'Parse a floating point number.' },
    strtol: { sig: 'long strtol(const char *s, char **end, int base)', doc: 'Parse an integer with a base.' },
    strtod: { sig: 'double strtod(const char *s, char **end)', doc: 'Parse a floating point number.' },
    getenv: { sig: 'char *getenv(const char *name)', doc: 'Read an environment variable.' },
    system: { sig: 'int system(const char *command)', doc: 'Run a shell command.' },
    exit: { sig: 'void exit(int code)', doc: 'Terminate the program.' },
    qsort: { sig: 'void qsort(void *base, size_t count, size_t size, int (*cmp)(const void *, const void *))', doc: 'Sort an array.' },
    file_Exists: { sig: 'int file_Exists(const char *path)', doc: 'Check whether a path exists (flib).' },
    read_File: { sig: 'char *read_File(const char *path)', doc: 'Read a whole file into a string (flib).' },
    read_FileEx: { sig: 'char *read_FileEx(const char *path, size_t *out_size)', doc: 'Read a file and report its size (flib).' },
    info_File: { sig: 'int info_File(const char *path, FileInfo *info)', doc: 'Read file information (flib).' },
    info_File_Free: { sig: 'void info_File_Free(FileInfo *info)', doc: 'Release FileInfo (flib).' },
    info_File_Print: { sig: 'void info_File_Print(const FileInfo *info, FILE *out)', doc: 'Print FileInfo (flib).' },
    read_Dir: { sig: 'int read_Dir(const char *path, DirList *list)', doc: 'List a directory (flib).' },
    read_DirText: { sig: 'char *read_DirText(const char *path)', doc: 'Return a directory listing as text (flib).' },
    read_Dir_Free: { sig: 'void read_Dir_Free(DirList *list)', doc: 'Release DirList (flib).' },
    read_Dir_Print: { sig: 'void read_Dir_Print(const DirList *list, FILE *out)', doc: 'Print a directory listing (flib).' },
    make_Dir: { sig: 'int make_Dir(const char *path)', doc: 'Create a directory (flib).' },
    copy_File: { sig: 'int copy_File(const char *src, const char *dst)', doc: 'Copy a file (flib).' },
    copy_Dir: { sig: 'int copy_Dir(const char *src, const char *dst)', doc: 'Copy a directory (flib).' },
    write_File: { sig: 'int write_File(const char *path, const void *data, size_t size)', doc: 'Write data to a file (flib).' },
    append_File: { sig: 'int append_File(const char *path, const void *data, size_t size)', doc: 'Append data to a file (flib).' },
    remove_File: { sig: 'int remove_File(const char *path)', doc: 'Remove a file (flib).' },
    remove_Dir: { sig: 'int remove_Dir(const char *path)', doc: 'Remove a directory (flib).' },
    move_File: { sig: 'int move_File(const char *src, const char *dst)', doc: 'Move a file (flib).' },
    move_Dir: { sig: 'int move_Dir(const char *src, const char *dst)', doc: 'Move a directory (flib).' },
    print_File: { sig: 'int print_File(const char *path)', doc: 'Print a file (flib).' },
    file_Language: { sig: 'const char *file_Language(const char *path)', doc: 'Guess a language from a file extension (flib).' },
    file_Type_Name: { sig: 'const char *file_Type_Name(FileType type)', doc: 'Name of a file type (flib).' },
    time_Format: { sig: 'const char *time_Format(time_t t, char *buf, size_t bufsize)', doc: 'Format a timestamp (flib).' },
    flib_LastError: { sig: 'const char *flib_LastError(void)', doc: 'Last flib error.' },
    path_join: { sig: 'str path_join(a str, b str)', doc: 'Join path components (std/path). Free with path_free.' },
    path_basename: { sig: 'str path_basename(p str)', doc: 'Final path component (std/path).' },
    path_dirname: { sig: 'str path_dirname(p str)', doc: 'Parent directory of a path (std/path).' },
    path_extension: { sig: 'str path_extension(p str)', doc: 'File extension including the dot (std/path).' },
    path_stem: { sig: 'str path_stem(p str)', doc: 'File name without its extension (std/path).' },
    path_normalize: { sig: 'str path_normalize(p str)', doc: 'Collapse . and .. components (std/path).' },
    env_get: { sig: 'str env_get(name str)', doc: 'Read an environment variable (std/env).' },
    env_set: { sig: 'bool env_set(name str, value str)', doc: 'Set an environment variable (std/env).' },
    env_unset: { sig: 'bool env_unset(name str)', doc: 'Remove an environment variable (std/env).' },
    env_cwd: { sig: 'str env_cwd()', doc: 'Current working directory (std/env). Free with env_free.' },
    json_parse: { sig: '*Json json_parse(text str)', doc: 'Parse JSON text (std/json).' },
    json_parse_ex: { sig: '*Json json_parse_ex(text str, err *char, err_size i32)', doc: 'Parse JSON and report line/column errors (std/json).' },
    json_stringify: { sig: 'str json_stringify(j *Json)', doc: 'Serialise a JSON value. Free with free (std/json).' },
    json_free: { sig: 'void json_free(j *Json)', doc: 'Release a JSON tree (std/json).' },
    json_get: { sig: '*Json json_get(object *Json, key str)', doc: 'Look up an object member (std/json).' },
    json_new_object: { sig: '*Json json_new_object()', doc: 'Create an empty JSON object (std/json).' },
    json_new_array: { sig: '*Json json_new_array()', doc: 'Create an empty JSON array (std/json).' },
    browser_open: { sig: 'bool browser_open(url str)', doc: 'Open a URL in the system browser (std/browser).' },
    browser_url_encode: { sig: 'str browser_url_encode(text str)', doc: 'Percent-encode text for URLs (std/browser).' },
    browser_url_decode: { sig: 'str browser_url_decode(text str)', doc: 'Decode percent-encoded text (std/browser).' },
    browser_html_escape: { sig: 'str browser_html_escape(text str)', doc: 'Escape HTML special characters (std/browser).' },
    browser_query_value: { sig: 'str browser_query_value(url str, key str)', doc: 'Read a decoded query-string value (std/browser).' }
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

let warnedMissingCompiler = false;
const analysisCache = new WeakMap();
const checkSeq = new Map();
const checkTimers = new Map();

function getAnalysis(document) {
    const cached = analysisCache.get(document);
    if (cached && cached.version === document.version)
        return cached.analysis;

    const filename = document.uri && document.uri.scheme === 'file'
        ? document.uri.fsPath
        : undefined;
    const analysis = analyzer.analyze(document.getText(), {
        filename,
        importDirs: getImportDirs(document)
    });
    analysisCache.set(document, { version: document.version, analysis });
    return analysis;
}

function getWorkspaceCwd(document) {
    const folder = vscode.workspace.getWorkspaceFolder(document.uri);
    return folder ? folder.uri.fsPath : undefined;
}

function getDocumentCwd(document) {
    if (document.uri && document.uri.scheme === 'file')
        return path.dirname(document.uri.fsPath);
    return getWorkspaceCwd(document);
}

function resolveExecutable(document) {
    const configured = vscode.workspace.getConfiguration('zime').get('executablePath', 'zime');
    if (configured && configured !== 'zime')
        return configured;

    const cwd = getWorkspaceCwd(document);
    if (cwd) {
        for (const name of ['bin/zime', 'zime']) {
            const local = path.join(cwd, name);
            try {
                if (fs.statSync(local).isFile())
                    return local;
            } catch (_) {}
        }
    }
    return configured || 'zime';
}

function getImportDirs(document) {
    const dirs = [];
    const add = dir => {
        if (dir && !dirs.includes(dir))
            dirs.push(dir);
    };
    const addBinaryDir = binary => {
        const dir = path.dirname(binary);
        add(dir);
        const parent = path.dirname(dir);
        try {
            if (fs.statSync(path.join(parent, 'std')).isDirectory())
                add(parent);
        } catch (_) {}
    };

    const home = process.env.ZIME_HOME;
    if (home)
        add(home);

    const executable = resolveExecutable(document);
    if (executable.includes('/') || executable.includes('\\')) {
        let full = path.resolve(executable);
        try { full = fs.realpathSync(full); } catch (_) {}
        addBinaryDir(full);
    } else {
        for (const entry of String(process.env.PATH || '').split(path.delimiter)) {
            if (!entry)
                continue;
            const candidate = path.join(entry, executable);
            try {
                fs.accessSync(candidate, fs.constants.X_OK);
                let full = candidate;
                try { full = fs.realpathSync(candidate); } catch (_) {}
                addBinaryDir(full);
                break;
            } catch (_) {}
        }
    }

    return dirs;
}


function parseCheckErrors(stderr) {
    const errors = [];
    const pattern = /^(.*):(\d+):(\d+): error: (.*)$/;

    for (const rawLine of String(stderr).split(/\r?\n/)) {
        const match = rawLine.match(pattern);
        if (!match)
            continue;
        errors.push({
            line: Number(match[2]),
            column: Number(match[3]),
            message: match[4]
        });
    }

    return errors;
}

function makeDiagnostics(document, errors) {
    const result = [];

    for (const error of errors) {
        const lineIndex = Math.max(0, Math.min(error.line - 1, document.lineCount - 1));
        const line = document.lineAt(lineIndex);
        const lineLength = line.text.length;
        let startChar = Math.max(0, Math.min(error.column - 1, lineLength));
        let endChar = Math.min(lineLength, startChar + 1);
        if (endChar <= startChar) {
            startChar = Math.max(0, lineLength - 1);
            endChar = lineLength;
        }
        const range = new vscode.Range(lineIndex, startChar, lineIndex, endChar);

        const diagnostic = new vscode.Diagnostic(
            range,
            error.message,
            vscode.DiagnosticSeverity.Error
        );
        diagnostic.source = 'zime';
        result.push(diagnostic);
    }

    return result;
}

function applyDiagnostics(document, compilerProblems) {
    const semanticProblems = analyzer.collectSemanticProblems(getAnalysis(document));
    const seen = new Set();
    const problems = [];

    for (const problem of semanticProblems.concat(compilerProblems)) {
        const key = `${problem.line}:${problem.column}:${problem.message}`;
        if (seen.has(key))
            continue;
        seen.add(key);
        problems.push(problem);
    }

    diagnostics.set(document.uri, makeDiagnostics(document, problems));
}

function runCheck(document) {
    if (document.languageId !== 'zime')
        return;

    const enabled = vscode.workspace.getConfiguration('zime').get('enableDiagnostics', true);
    if (!enabled) {
        diagnostics.delete(document.uri);
        return;
    }

    const key = document.uri.toString();
    const seq = (checkSeq.get(key) || 0) + 1;
    checkSeq.set(key, seq);
    const version = document.version;

    const executable = resolveExecutable(document);
    let child;
    try {
        child = cp.spawn(executable, ['check', '-'], {
            cwd: getDocumentCwd(document)
        });
    } catch (err) {
        output.appendLine(`[zime] failed to start ${executable}: ${err.message}`);
        return;
    }

    let stderr = '';
    child.stdout.on('data', () => {});
    child.stderr.on('data', chunk => { stderr += chunk.toString(); });

    child.on('error', err => {
        if (checkSeq.get(key) !== seq)
            return;

        if (document.version === version)
            applyDiagnostics(document, []);

        if (err.code === 'ENOENT') {
            if (!warnedMissingCompiler) {
                warnedMissingCompiler = true;
                output.appendLine(`[zime] compiler not found: ${executable}`);
                output.appendLine('[zime] set zime.executablePath or add zime to PATH');
                vscode.window.showWarningMessage(
                    'zime: compiler not found. Set zime.executablePath in the extension settings.'
                );
            }
        } else {
            output.appendLine(`[zime] failed to run ${executable}: ${err.message}`);
        }
    });

    child.on('close', () => {
        if (checkSeq.get(key) !== seq)
            return;
        if (document.version !== version)
            return;

        applyDiagnostics(document, parseCheckErrors(stderr));
    });

    child.stdin.on('error', () => {});
    child.stdin.end(document.getText());
}

function scheduleCheck(document, delay) {
    const key = document.uri.toString();
    const previous = checkTimers.get(key);
    if (previous)
        clearTimeout(previous);

    const timer = setTimeout(() => {
        checkTimers.delete(key);
        runCheck(document);
    }, delay);
    checkTimers.set(key, timer);
}


function getPrefixBeforeCursor(document, position) {
    const line = document.lineAt(position.line).text;
    const end = Math.min(position.character, line.length);
    const match = line.slice(0, end).match(/[A-Za-z0-9_]*$/);
    const word = match ? match[0] : '';
    return {
        line,
        word,
        start: end - word.length,
        end
    };
}

function getMemberChain(document, position, wordStart) {
    const lineText = document.lineAt(position.line).text;
    const before = lineText.slice(0, wordStart);
    const opMatch = before.match(/\.\s*$/);
    if (!opMatch)
        return null;

    const beforeOp = before.slice(0, before.length - opMatch[0].length);
    const chainMatch = beforeOp.match(
        /([A-Za-z_][A-Za-z0-9_]*(?:\s*\[[^\]]*\])?(?:\s*\.\s*[A-Za-z_][A-Za-z0-9_]*(?:\s*\[[^\]]*\])?)*)\s*$/
    );
    if (!chainMatch)
        return null;

    return chainMatch[1];
}

function getVisibleVariables(document, analysis, offset) {
    return analyzer.collectVisibleVariables(analysis, offset);
}

function wordRangeAt(document, position) {
    return document.getWordRangeAtPosition(position, /[A-Za-z_][A-Za-z0-9_]*/);
}


function createCompletionItem(label, kind, detail, documentation) {
    const item = new vscode.CompletionItem(label, kind);
    if (detail)
        item.detail = detail;
    if (documentation) {
        item.documentation = typeof documentation === 'string' && !documentation.startsWith('```') && !documentation.startsWith('**')
            ? documentation
            : new vscode.MarkdownString(documentation);
    }
    return item;
}

function provideMemberCompletions(document, position, wordStart, analysis) {
    const chain = getMemberChain(document, position, wordStart);
    if (!chain)
        return null;

    const offset = document.offsetAt(position);
    const { variables } = getVisibleVariables(document, analysis, offset);
    const chainType = analyzer.resolveChainType(chain, variables, analysis);
    const structure = analyzer.resolveStruct(chainType, analysis);
    if (!structure)
        return [];

    const items = [];
    for (const field of structure.fields.values()) {
        items.push(createCompletionItem(
            field.name,
            vscode.CompletionItemKind.Field,
            field.type,
            `Field of \`${structure.name}\` (line ${field.line})`
        ));
    }
    for (const method of structure.methods.values()) {
        items.push(createCompletionItem(
            method.name,
            vscode.CompletionItemKind.Method,
            analyzer.formatSignature(method),
            `Method of \`${structure.name}\` (line ${method.line})`
        ));
    }
    return items;
}

function provideCompletions(document, position) {
    const analysis = getAnalysis(document);
    const { word, start, end } = getPrefixBeforeCursor(document, position);
    const range = new vscode.Range(position.line, start, position.line, end);
    const offset = document.offsetAt(position);

    const memberItems = provideMemberCompletions(document, position, start, analysis);
    if (memberItems !== null) {
        for (const item of memberItems)
            item.range = range;
        return new vscode.CompletionList(memberItems, false);
    }

    const items = [];
    const seen = new Set();

    function add(item) {
        if (seen.has(item.label))
            return;
        seen.add(item.label);
        item.range = range;
        items.push(item);
    }

    const { fn, variables } = getVisibleVariables(document, analysis, offset);
    for (const variable of variables) {
        const origin = variable.kind === 'parameter' ? 'parameter' : 'local variable';
        add(createCompletionItem(
            variable.name,
            vscode.CompletionItemKind.Variable,
            variable.type,
            `${origin}${fn ? ` of \`${fn.name}\`` : ''}`
        ));
    }

    for (const item of analysis.functionList) {
        if (item.isPrototype)
            continue;
        add(createCompletionItem(
            item.name,
            vscode.CompletionItemKind.Function,
            item.returnType === 'void' ? 'func' : `func returns ${item.returnType}`,
            codeBlock(analyzer.formatSignature(item))
        ));
    }

    for (const structure of analysis.structs.values()) {
        const fieldText = [...structure.fields.values()]
            .map(field => `- \`${field.name} ${field.type}\``)
            .join('\n');
        add(createCompletionItem(
            structure.name,
            vscode.CompletionItemKind.Struct,
            'struct',
            `**struct ${structure.name}**` + (fieldText ? '\n\n' + fieldText : '')
        ));
    }

    for (const alias of analysis.aliases.values()) {
        add(createCompletionItem(
            alias.name,
            vscode.CompletionItemKind.TypeParameter,
            `type = ${alias.type}`,
            `\`type ${alias.name} = ${alias.type}\``
        ));
    }

    for (const keyword of analyzer.KEYWORDS) {
        add(createCompletionItem(
            keyword,
            vscode.CompletionItemKind.Keyword,
            'keyword',
            KEYWORD_DOCS[keyword] || ''
        ));
    }

    for (const type of analyzer.BUILTIN_TYPES) {
        add(createCompletionItem(
            type,
            vscode.CompletionItemKind.TypeParameter,
            'type',
            TYPE_DOCS[type] || ''
        ));
    }

    for (const name of analyzer.BUILTIN_FUNCTIONS) {
        const info = BUILTIN_FUNCTIONS_INFO[name];
        add(createCompletionItem(
            name,
            vscode.CompletionItemKind.Function,
            info ? 'C / flib' : 'built-in function',
            info
                ? '```c\n' + info.sig + '\n```\n\n' + info.doc
                : ''
        ));
    }

    for (const snippet of SNIPPETS) {
        const item = new vscode.CompletionItem(snippet.label, vscode.CompletionItemKind.Snippet);
        item.detail = snippet.detail;
        item.documentation = snippet.documentation;
        item.insertText = new vscode.SnippetString(snippet.insertText);
        item.range = range;
        add(item);
    }

    return new vscode.CompletionList(items, false);
}


function codeBlock(text) {
    return '```zime\n' + text + '\n```';
}

function provideHover(document, position) {
    const range = wordRangeAt(document, position);
    if (!range)
        return null;

    const word = document.getText(range);
    const analysis = getAnalysis(document);
    const text = document.getText();
    const offset = document.offsetAt(range.start);

    if (analyzer.isInsideCommentOrString(text, offset))
        return null;

    const chain = getMemberChain(document, position, range.start.character);
    if (chain) {
        const { variables } = getVisibleVariables(document, analysis, offset);
        const chainType = analyzer.resolveChainType(chain, variables, analysis);
        const found = analyzer.findField(chainType, word, analysis);
        if (found) {
            const markdown = new vscode.MarkdownString(
                `**field** \`${found.field.name}: ${found.field.type}\`\n\n` +
                `structure \`${found.owner.name}\``
            );
            return new vscode.Hover(markdown, range);
        }
    }

    const { fn, variables } = getVisibleVariables(document, analysis, offset);
    for (let i = variables.length - 1; i >= 0; i--) {
        const variable = variables[i];
        if (variable.name !== word)
            continue;
        const origin = variable.kind === 'parameter' ? 'parameter' : 'local';
        const markdown = new vscode.MarkdownString(
            `**${origin}** \`${variable.name} ${variable.type}\`` +
            (fn ? `\n\nfunction \`${fn.name}\`` : '')
        );
        return new vscode.Hover(markdown, range);
    }

    const userFunction = analysis.functions.get(word);
    if (userFunction) {
        const markdown = new vscode.MarkdownString(
            codeBlock(analyzer.formatSignature(userFunction)) +
            (userFunction.isPrototype ? '\n\nforward declaration' : '')
        );
        return new vscode.Hover(markdown, range);
    }

    const structure = analysis.structs.get(word);
    if (structure) {
        const fields = [...structure.fields.values()]
            .map(field => `- \`${field.name} ${field.type}\``)
            .join('\n');
        const markdown = new vscode.MarkdownString(
            `**struct ${structure.name}**` +
            (fields ? '\n\n' + fields : '\n\n(no fields declared)')
        );
        return new vscode.Hover(markdown, range);
    }

    const alias = analysis.aliases.get(word);
    if (alias) {
        const markdown = new vscode.MarkdownString(
            codeBlock(`type ${alias.name} = ${alias.type}`)
        );
        return new vscode.Hover(markdown, range);
    }

    const builtin = BUILTIN_FUNCTIONS_INFO[word];
    if (builtin) {
        const markdown = new vscode.MarkdownString(
            '```c\n' + builtin.sig + '\n```\n\n' + builtin.doc
        );
        return new vscode.Hover(markdown, range);
    }

    if (KEYWORD_DOCS[word]) {
        return new vscode.Hover(new vscode.MarkdownString(
            `**${word}**: ${KEYWORD_DOCS[word]}`
        ), range);
    }

    if (TYPE_DOCS[word]) {
        return new vscode.Hover(new vscode.MarkdownString(
            `**${word}**: ${TYPE_DOCS[word]}`
        ), range);
    }

    return null;
}


function splitSignatureParams(signature) {
    const open = signature.indexOf('(');
    const close = signature.lastIndexOf(')');
    if (open < 0 || close <= open)
        return [];

    const inner = signature.slice(open + 1, close).trim();
    if (!inner || inner === 'void')
        return [];

    const parts = [];
    let depth = 0;
    let start = 0;
    for (let i = 0; i < inner.length; i++) {
        const c = inner[i];
        if (c === '(' || c === '[' || c === '{')
            depth++;
        else if (c === ')' || c === ']' || c === '}') {
            depth = Math.max(0, depth - 1);
        } else if (c === ',' && depth === 0) {
            parts.push(inner.slice(start, i).trim());
            start = i + 1;
        }
    }
    parts.push(inner.slice(start).trim());
    return parts.filter(Boolean);
}

function provideSignatureHelp(document, position) {
    const text = document.getText();
    const offset = document.offsetAt(position);

    if (analyzer.isInsideCommentOrString(text, offset))
        return null;

    const analysis = getAnalysis(document);
    const tokens = analysis.tokens;

    let depth = 0;
    let openIndex = -1;
    for (let i = tokens.length - 1; i >= 0; i--) {
        const token = tokens[i];
        if (token.start >= offset)
            continue;
        if (token.text === ')') {
            depth++;
        } else if (token.text === '(') {
            if (depth === 0) {
                openIndex = i;
                break;
            }
            depth--;
        }
    }

    if (openIndex < 1)
        return null;

    const nameToken = tokens[openIndex - 1];
    if (!nameToken || nameToken.type !== 'ident')
        return null;

    const name = nameToken.text;
    let signature = null;
    let params = [];

    const userFunction = analysis.functions.get(name);
    if (userFunction) {
        params = userFunction.params.map(param => `${param.name} ${param.type}`);
        signature = analyzer.formatSignature(userFunction);
    } else if (BUILTIN_FUNCTIONS_INFO[name]) {
        signature = BUILTIN_FUNCTIONS_INFO[name].sig;
        params = splitSignatureParams(signature);
    }

    if (!signature)
        return null;

    let paramIndex = 0;
    let parens = 0;
    let brackets = 0;
    let braces = 0;
    for (let i = openIndex + 1; i < tokens.length; i++) {
        const token = tokens[i];
        if (token.start >= offset)
            break;

        if (token.text === '(')
            parens++;
        else if (token.text === ')') {
            if (parens === 0)
                break;
            parens--;
        } else if (token.text === '[')
            brackets++;
        else if (token.text === ']')
            brackets = Math.max(0, brackets - 1);
        else if (token.text === '{')
            braces++;
        else if (token.text === '}')
            braces = Math.max(0, braces - 1);
        else if (token.text === ',' && parens === 0 && brackets === 0 && braces === 0)
            paramIndex++;
    }

    const signatureInfo = new vscode.SignatureInformation(signature);
    signatureInfo.parameters = params.map(param => new vscode.ParameterInformation(param));

    const help = new vscode.SignatureHelp();
    help.signatures = [signatureInfo];
    help.activeSignature = 0;
    help.activeParameter = params.length > 0
        ? Math.min(paramIndex, params.length - 1)
        : 0;
    return help;
}


function activate(context) {
    const selector = { language: 'zime' };

    context.subscriptions.push(
        output,
        diagnostics,

        vscode.languages.registerCompletionItemProvider(
            selector,
            { provideCompletionItems: provideCompletions },
            '.', '@'
        ),

        vscode.languages.registerHoverProvider(
            selector,
            { provideHover }
        ),

        vscode.languages.registerSignatureHelpProvider(
            selector,
            { provideSignatureHelp },
            '(', ','
        ),

        vscode.workspace.onDidOpenTextDocument(document => {
            if (document.languageId === 'zime')
                runCheck(document);
        }),

        vscode.workspace.onDidChangeTextDocument(event => {
            const document = event.document;
            if (document.languageId !== 'zime')
                return;
            scheduleCheck(document, 250);
        }),

        vscode.workspace.onDidSaveTextDocument(document => {
            if (document.languageId === 'zime')
                runCheck(document);
        }),

        vscode.workspace.onDidCloseTextDocument(document => {
            const key = document.uri.toString();
            const timer = checkTimers.get(key);
            if (timer) {
                clearTimeout(timer);
                checkTimers.delete(key);
            }
            checkSeq.delete(key);
            diagnostics.delete(document.uri);
        }),

        vscode.workspace.onDidChangeConfiguration(event => {
            if (!event.affectsConfiguration('zime'))
                return;
            warnedMissingCompiler = false;
            for (const document of vscode.workspace.textDocuments) {
                if (document.languageId === 'zime')
                    runCheck(document);
            }
        })
    );

    for (const document of vscode.workspace.textDocuments) {
        if (document.languageId === 'zime')
            runCheck(document);
    }
}

function deactivate() {
    for (const timer of checkTimers.values())
        clearTimeout(timer);
    checkTimers.clear();
    diagnostics.clear();
}

module.exports = { activate, deactivate };
