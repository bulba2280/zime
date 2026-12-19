'use strict';

const vscode = require('vscode');
const cp = require('child_process');
const fs = require('fs');
const path = require('path');
const analyzer = require('./analyzer');

const output = vscode.window.createOutputChannel('zime');
const diagnostics = vscode.languages.createDiagnosticCollection('zime');

const KEYWORD_DOCS = {
    local: 'Объявление локальной переменной.',
    fn: 'Объявление функции.',
    if: 'Условие. Ветка `else` необязательна.',
    then: 'Начало блока `if`.',
    else: 'Ветка иначе.',
    elseif: 'Дополнительная ветка условия.',
    while: 'Цикл с условием.',
    do: 'Начало тела цикла `while`.',
    for: 'Цикл по диапазону (`to`/`until`, `step`).',
    to: 'Верхняя граница цикла включительно.',
    until: 'Верхняя граница цикла исключительно.',
    step: 'Шаг цикла `for`.',
    return: 'Возврат из функции.',
    break: 'Выход из цикла.',
    continue: 'Переход к следующей итерации цикла.',
    end: 'Закрывает конструкцию (`if`, `for`, `while`, `fn`, `struct`).',
    cimport: 'Подключение C-заголовка.',
    import: 'Подключение другого файла zime.',
    struct: 'Объявление структуры.',
    type: 'Псевдоним типа.',
    declare: 'Предварительное объявление функции или структуры.',
    and: 'Логическое И.',
    or: 'Логическое ИЛИ.',
    not: 'Логическое НЕ.',
    nil: 'Нулевой указатель / пустое значение.',
    true: 'Истина.',
    false: 'Ложь.'
};

const TYPE_DOCS = {
    i32: '32-битное целое.',
    i64: '64-битное целое.',
    u32: '32-битное беззнаковое целое.',
    u64: '64-битное беззнаковое целое.',
    u8: '8-битное беззнаковое целое.',
    usize: 'Беззнаковый размер (size_t).',
    f32: '32-битное число с плавающей точкой.',
    f64: '64-битное число с плавающей точкой.',
    str: 'Строка (указатель на `char`).',
    bool: 'Логическое значение.',
    void: 'Пустой тип.',
    size_t: 'Беззнаковый размер.',
    'int8_t': '8-битное знаковое целое.',
    'int16_t': '16-битное знаковое целое.',
    'int32_t': '32-битное знаковое целое.',
    'int64_t': '64-битное знаковое целое.',
    'uint8_t': '8-битное беззнаковое целое.',
    'uint16_t': '16-битное беззнаковое целое.',
    'uint32_t': '32-битное беззнаковое целое.',
    'uint64_t': '64-битное беззнаковое целое.'
};

const BUILTIN_FUNCTIONS_INFO = {
    printf: { sig: 'int printf(const char *format, ...)', doc: 'Форматированный вывод в stdout.' },
    fprintf: { sig: 'int fprintf(FILE *stream, const char *format, ...)', doc: 'Форматированный вывод в поток.' },
    sprintf: { sig: 'int sprintf(char *buf, const char *format, ...)', doc: 'Форматирование в строку.' },
    snprintf: { sig: 'int snprintf(char *buf, size_t size, const char *format, ...)', doc: 'Безопасное форматирование в буфер.' },
    puts: { sig: 'int puts(const char *s)', doc: 'Вывод строки с переводом строки.' },
    getchar: { sig: 'int getchar(void)', doc: 'Чтение одного символа из stdin.' },
    fopen: { sig: 'FILE *fopen(const char *path, const char *mode)', doc: 'Открытие файла.' },
    fclose: { sig: 'int fclose(FILE *stream)', doc: 'Закрытие файла.' },
    fgets: { sig: 'char *fgets(char *buf, int size, FILE *stream)', doc: 'Чтение строки из файла.' },
    fputs: { sig: 'int fputs(const char *s, FILE *stream)', doc: 'Запись строки в файл.' },
    fread: { sig: 'size_t fread(void *buf, size_t size, size_t count, FILE *stream)', doc: 'Чтение блока данных.' },
    fwrite: { sig: 'size_t fwrite(const void *buf, size_t size, size_t count, FILE *stream)', doc: 'Запись блока данных.' },
    scanf: { sig: 'int scanf(const char *format, ...)', doc: 'Форматированный ввод из stdin.' },
    sscanf: { sig: 'int sscanf(const char *str, const char *format, ...)', doc: 'Разбор строки по формату.' },
    malloc: { sig: 'void *malloc(size_t size)', doc: 'Выделение памяти.' },
    calloc: { sig: 'void *calloc(size_t count, size_t size)', doc: 'Выделение обнулённой памяти.' },
    realloc: { sig: 'void *realloc(void *ptr, size_t size)', doc: 'Изменение размера блока памяти.' },
    free: { sig: 'void free(void *ptr)', doc: 'Освобождение памяти.' },
    memcpy: { sig: 'void *memcpy(void *dst, const void *src, size_t n)', doc: 'Копирование памяти.' },
    memmove: { sig: 'void *memmove(void *dst, const void *src, size_t n)', doc: 'Копирование перекрывающейся памяти.' },
    memset: { sig: 'void *memset(void *dst, int value, size_t n)', doc: 'Заполнение памяти байтом.' },
    strlen: { sig: 'size_t strlen(const char *s)', doc: 'Длина строки.' },
    strcmp: { sig: 'int strcmp(const char *a, const char *b)', doc: 'Сравнение строк.' },
    strncmp: { sig: 'int strncmp(const char *a, const char *b, size_t n)', doc: 'Сравнение первых `n` символов.' },
    strcpy: { sig: 'char *strcpy(char *dst, const char *src)', doc: 'Копирование строки.' },
    strncpy: { sig: 'char *strncpy(char *dst, const char *src, size_t n)', doc: 'Копирование строки с ограничением.' },
    strcat: { sig: 'char *strcat(char *dst, const char *src)', doc: 'Дописывание строки.' },
    strstr: { sig: 'char *strstr(const char *haystack, const char *needle)', doc: 'Поиск подстроки.' },
    strchr: { sig: 'char *strchr(const char *s, int c)', doc: 'Поиск символа в строке.' },
    strtok: { sig: 'char *strtok(char *s, const char *delim)', doc: 'Разбиение строки на токены.' },
    atoi: { sig: 'int atoi(const char *s)', doc: 'Строка в целое число.' },
    atol: { sig: 'long atol(const char *s)', doc: 'Строка в длинное целое.' },
    atof: { sig: 'double atof(const char *s)', doc: 'Строка в число с плавающей точкой.' },
    strtol: { sig: 'long strtol(const char *s, char **end, int base)', doc: 'Строка в целое с основанием.' },
    strtod: { sig: 'double strtod(const char *s, char **end)', doc: 'Строка в число с плавающей точкой.' },
    getenv: { sig: 'char *getenv(const char *name)', doc: 'Значение переменной окружения.' },
    system: { sig: 'int system(const char *command)', doc: 'Запуск команды оболочки.' },
    exit: { sig: 'void exit(int code)', doc: 'Завершение программы.' },
    qsort: { sig: 'void qsort(void *base, size_t count, size_t size, int (*cmp)(const void *, const void *))', doc: 'Сортировка массива.' },
    file_Exists: { sig: 'int file_Exists(const char *path)', doc: 'Проверяет, существует ли файл или каталог.' },
    read_File: { sig: 'char *read_File(const char *path)', doc: 'Читает весь файл в строку.' },
    read_FileEx: { sig: 'char *read_FileEx(const char *path, size_t *out_size)', doc: 'Читает файл и возвращает размер.' },
    info_File: { sig: 'int info_File(const char *path, FileInfo *info)', doc: 'Получает информацию о файле.' },
    info_File_Free: { sig: 'void info_File_Free(FileInfo *info)', doc: 'Освобождает `FileInfo`.' },
    info_File_Print: { sig: 'void info_File_Print(const FileInfo *info, FILE *out)', doc: 'Печатает информацию о файле.' },
    read_Dir: { sig: 'int read_Dir(const char *path, DirList *list)', doc: 'Читает содержимое каталога.' },
    read_DirText: { sig: 'char *read_DirText(const char *path)', doc: 'Возвращает список файлов каталога строкой.' },
    read_Dir_Free: { sig: 'void read_Dir_Free(DirList *list)', doc: 'Освобождает `DirList`.' },
    read_Dir_Print: { sig: 'void read_Dir_Print(const DirList *list, FILE *out)', doc: 'Печатает содержимое каталога.' },
    make_Dir: { sig: 'int make_Dir(const char *path)', doc: 'Создаёт каталог.' },
    copy_File: { sig: 'int copy_File(const char *src, const char *dst)', doc: 'Копирует файл.' },
    copy_Dir: { sig: 'int copy_Dir(const char *src, const char *dst)', doc: 'Копирует каталог.' },
    write_File: { sig: 'int write_File(const char *path, const void *data, size_t size)', doc: 'Записывает данные в файл.' },
    append_File: { sig: 'int append_File(const char *path, const void *data, size_t size)', doc: 'Дописывает данные в файл.' },
    remove_File: { sig: 'int remove_File(const char *path)', doc: 'Удаляет файл.' },
    remove_Dir: { sig: 'int remove_Dir(const char *path)', doc: 'Удаляет каталог.' },
    move_File: { sig: 'int move_File(const char *src, const char *dst)', doc: 'Перемещает файл.' },
    move_Dir: { sig: 'int move_Dir(const char *src, const char *dst)', doc: 'Перемещает каталог.' },
    print_File: { sig: 'int print_File(const char *path)', doc: 'Печатает содержимое файла.' },
    file_Language: { sig: 'const char *file_Language(const char *path)', doc: 'Определяет язык программирования по расширению.' },
    file_Type_Name: { sig: 'const char *file_Type_Name(FileType type)', doc: 'Имя типа файла.' },
    time_Format: { sig: 'const char *time_Format(time_t t, char *buf, size_t bufsize)', doc: 'Форматирует время в строку.' },
    flib_LastError: { sig: 'const char *flib_LastError(void)', doc: 'Последняя ошибка flib.' }
};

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
        output.appendLine(`[zime] не удалось запустить ${executable}: ${err.message}`);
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
                output.appendLine(`[zime] компилятор не найден: ${executable}`);
                output.appendLine('[zime] укажите путь в настройке zime.executablePath или добавьте zime в PATH');
                vscode.window.showWarningMessage(
                    'zime: компилятор не найден. Укажите zime.executablePath в настройках расширения.'
                );
            }
        } else {
            output.appendLine(`[zime] ошибка запуска ${executable}: ${err.message}`);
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
    const opMatch = before.match(/(?:\.|->)\s*$/);
    if (!opMatch)
        return null;

    const beforeOp = before.slice(0, before.length - opMatch[0].length);
    const chainMatch = beforeOp.match(
        /([A-Za-z_][A-Za-z0-9_]*(?:\s*\[[^\]]*\])?(?:\s*(?:\.|->)\s*[A-Za-z_][A-Za-z0-9_]*(?:\s*\[[^\]]*\])?)*)\s*$/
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
            `Поле структуры \`${structure.name}\` (строка ${field.line})`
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
        const origin = variable.kind === 'parameter' ? 'параметр' : 'локальная переменная';
        add(createCompletionItem(
            variable.name,
            vscode.CompletionItemKind.Variable,
            variable.type,
            `${origin}${fn ? ` функции \`${fn.name}\`` : ''}`
        ));
    }

    for (const item of analysis.functionList) {
        if (item.isPrototype)
            continue;
        add(createCompletionItem(
            item.name,
            vscode.CompletionItemKind.Function,
            `функция -> ${item.returnType}`,
            '```zime\n' + `fn ${analyzer.formatSignature(item)}` + '\n```'
        ));
    }

    for (const structure of analysis.structs.values()) {
        const fieldText = [...structure.fields.values()]
            .map(field => `- \`${field.name}: ${field.type}\``)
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
            'ключевое слово',
            KEYWORD_DOCS[keyword] || ''
        ));
    }

    for (const type of analyzer.BUILTIN_TYPES) {
        add(createCompletionItem(
            type,
            vscode.CompletionItemKind.TypeParameter,
            'тип',
            TYPE_DOCS[type] || ''
        ));
    }

    for (const name of analyzer.BUILTIN_FUNCTIONS) {
        const info = BUILTIN_FUNCTIONS_INFO[name];
        add(createCompletionItem(
            name,
            vscode.CompletionItemKind.Function,
            info ? 'C / flib' : 'встроенная функция',
            info
                ? '```c\n' + info.sig + '\n```\n\n' + info.doc
                : ''
        ));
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
                `**поле** \`${found.field.name}: ${found.field.type}\`\n\n` +
                `структура \`${found.owner.name}\``
            );
            return new vscode.Hover(markdown, range);
        }
    }

    const { fn, variables } = getVisibleVariables(document, analysis, offset);
    for (let i = variables.length - 1; i >= 0; i--) {
        const variable = variables[i];
        if (variable.name !== word)
            continue;
        const origin = variable.kind === 'parameter' ? 'параметр' : 'локальная';
        const markdown = new vscode.MarkdownString(
            `**${origin}** \`${variable.name}: ${variable.type}\`` +
            (fn ? `\n\nфункция \`${fn.name}\`` : '')
        );
        return new vscode.Hover(markdown, range);
    }

    const userFunction = analysis.functions.get(word);
    if (userFunction) {
        const markdown = new vscode.MarkdownString(
            codeBlock(`fn ${analyzer.formatSignature(userFunction)}`) +
            (userFunction.isPrototype ? '\n\nпредварительное объявление' : '')
        );
        return new vscode.Hover(markdown, range);
    }

    const structure = analysis.structs.get(word);
    if (structure) {
        const fields = [...structure.fields.values()]
            .map(field => `- \`${field.name}: ${field.type}\``)
            .join('\n');
        const markdown = new vscode.MarkdownString(
            `**struct ${structure.name}**` +
            (fields ? '\n\n' + fields : '\n\n(поля не объявлены)')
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
        params = userFunction.params.map(param => `${param.name}: ${param.type}`);
        signature = `${userFunction.name}(${params.join(', ')}) -> ${userFunction.returnType}`;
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
            '.', '>', ':'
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
