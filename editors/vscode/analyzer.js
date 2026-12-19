'use strict';

const fs = require('fs');
const path = require('path');

const KEYWORDS = [
    'local', 'fn', 'if', 'then', 'else', 'elseif', 'while', 'do',
    'for', 'to', 'until', 'step', 'return', 'break', 'continue',
    'end', 'cimport', 'import', 'struct', 'type', 'declare',
    'and', 'or', 'not', 'nil', 'true', 'false'
];

const BUILTIN_TYPES = [
    'i32', 'i64', 'u32', 'u64', 'u8', 'f32', 'f64', 'str', 'bool', 'void', 'usize',
    'const', 'signed', 'unsigned', 'char', 'short', 'int', 'long',
    'float', 'double', 'size_t', 'int8_t', 'int16_t', 'int32_t',
    'int64_t', 'uint8_t', 'uint16_t', 'uint32_t', 'uint64_t'
];

const BUILTIN_FUNCTIONS = [
    'printf', 'fprintf', 'sprintf', 'snprintf', 'puts', 'getchar',
    'fopen', 'fclose', 'fgets', 'fputs', 'fread', 'fwrite',
    'scanf', 'sscanf', 'malloc', 'calloc', 'realloc', 'free',
    'memcpy', 'memmove', 'memset', 'strlen', 'strcmp', 'strncmp',
    'strcpy', 'strncpy', 'strcat', 'strstr', 'strchr', 'strrchr',
    'strtok', 'atoi', 'atol', 'atof', 'strtol', 'strtod', 'getenv',
    'system', 'exit', 'qsort',
    'file_Exists', 'read_File', 'read_FileEx', 'write_File',
    'append_File', 'copy_File', 'copy_Dir', 'move_File', 'move_Dir',
    'remove_File', 'remove_Dir', 'make_Dir', 'info_File', 'print_File',
    'read_Dir', 'read_DirText', 'read_Dir_Free', 'read_Dir_Print',
    'info_File_Free', 'info_File_Print', 'file_Language',
    'file_Type_Name', 'time_Format', 'flib_LastError',
    'fork', 'execv', 'execvp', 'execl', 'waitpid', 'pipe', 'poll',
    'read', 'write', 'close', 'open', 'dup', 'dup2', 'kill', 'raise',
    'signal', 'uname', 'getcwd', 'chdir', 'setenv', 'unsetenv',
    'getenv', 'getpid', 'getppid', 'getuid', 'geteuid', 'getgid',
    'getegid', 'sysconf', 'isatty', 'strerror', 'errno', '_exit'
];

const KEYWORD_SET = new Set(KEYWORDS);
const TYPE_WORD_SET = new Set(BUILTIN_TYPES);
const TYPE_QUALIFIERS = new Set([
    'const', 'struct', 'volatile', 'signed', 'unsigned',
    'short', 'long', 'int', 'char', 'float', 'double', 'void'
]);

const MULTI_OPS = [
    '<<=', '>>=', '==', '!=', '~=', '<=', '>=', '<<', '>>',
    '&&', '||', '++', '--', '->', '+=', '-=', '*=', '/=', '%=',
    '&=', '|=', '^='
];

function isWordStart(c) {
    return /[A-Za-z_]/.test(c);
}

function isWordChar(c) {
    return /[A-Za-z0-9_]/.test(c);
}

function isDecrement(source, i) {
    const prev = i > 0 ? source[i - 1] : '';
    if (prev && /[A-Za-z0-9_)\\]'"]/.test(prev))
        return true;

    let j = i - 1;
    while (j >= 0 && /[ \t\r]/.test(source[j]))
        j--;

    const atStart = j < 0 || source[j] === '\n' ||
        '=([,{;?:+-*/%&|^!~<>'.includes(source[j]);
    return atStart && isWordStart(source[i + 2] || '');
}

function tokenize(source) {
    const tokens = [];
    let i = 0;
    let line = 0;
    let col = 0;
    const length = source.length;

    function consume(count) {
        for (let k = 0; k < count && i < length; k++) {
            if (source[i] === '\n') {
                line++;
                col = 0;
            } else {
                col++;
            }
            i++;
        }
    }

    while (i < length) {
        const c = source[i];

        if (c === ' ' || c === '\t' || c === '\r' || c === '\n') {
            consume(1);
            continue;
        }

        if (c === '/' && source[i + 1] === '/') {
            while (i < length && source[i] !== '\n')
                consume(1);
            continue;
        }

        if (c === '-' && source[i + 1] === '-' && !isDecrement(source, i)) {
            while (i < length && source[i] !== '\n')
                consume(1);
            continue;
        }

        const start = i;
        const startLine = line;
        const startCol = col;

        if (c === '#') {
            while (i < length && source[i] !== '\n')
                consume(1);
            tokens.push({
                type: 'directive', text: source.slice(start, i),
                line: startLine, col: startCol, start, end: i
            });
            continue;
        }

        if (c === '"' || c === '\'') {
            consume(1);
            while (i < length && source[i] !== c && source[i] !== '\n') {
                if (source[i] === '\\' && i + 1 < length)
                    consume(2);
                else
                    consume(1);
            }
            if (i < length && source[i] === c)
                consume(1);
            tokens.push({
                type: 'string', text: source.slice(start, i),
                line: startLine, col: startCol, start, end: i
            });
            continue;
        }

        if (isWordStart(c)) {
            while (i < length && isWordChar(source[i]))
                consume(1);
            tokens.push({
                type: 'ident', text: source.slice(start, i),
                line: startLine, col: startCol, start, end: i
            });
            continue;
        }

        if (/[0-9]/.test(c) || (c === '.' && /[0-9]/.test(source[i + 1] || ''))) {
            const rest = source.slice(i);
            const match = rest.match(
                /^(?:0[xX][0-9a-fA-F]+|0[bB][01]+|0[0-7]+|\d+(?:\.\d*)?(?:[eE][+-]?\d+)?|\.\d+(?:[eE][+-]?\d+)?)[uUlLfF]*/
            );
            const len = match ? match[0].length : 1;
            consume(len);
            tokens.push({
                type: 'number', text: source.slice(start, i),
                line: startLine, col: startCol, start, end: i
            });
            continue;
        }

        const op = MULTI_OPS.find(item => source.startsWith(item, i));
        if (op) {
            consume(op.length);
            tokens.push({
                type: 'symbol', text: op,
                line: startLine, col: startCol, start, end: i
            });
            continue;
        }

        consume(1);
        tokens.push({
            type: 'symbol', text: c,
            line: startLine, col: startCol, start, end: i
        });
    }

    let brace = 0;
    let paren = 0;
    let bracket = 0;
    for (const token of tokens) {
        token.braceDepth = brace;
        token.parenDepth = paren;
        token.bracketDepth = bracket;

        if (token.text === '{') brace++;
        else if (token.text === '}') brace = Math.max(0, brace - 1);
        else if (token.text === '(') paren++;
        else if (token.text === ')') paren = Math.max(0, paren - 1);
        else if (token.text === '[') bracket++;
        else if (token.text === ']') bracket = Math.max(0, bracket - 1);
    }

    return tokens;
}

function findMatching(tokens, openIndex, openText, closeText, limit) {
    let depth = 0;
    const end = limit === undefined ? tokens.length : limit;

    for (let i = openIndex; i < end; i++) {
        if (tokens[i].text === openText) depth++;
        else if (tokens[i].text === closeText) {
            depth--;
            if (depth === 0)
                return i;
        }
    }
    return -1;
}

function isStructDeclaration(tokens, index) {
    const token = tokens[index];
    if (token.text !== 'struct' || token.braceDepth !== 0)
        return false;

    const next = tokens[index + 1];
    if (!next || next.type !== 'ident')
        return false;

    const prev = tokens[index - 1];
    if (!prev)
        return true;
    if (prev.text === 'declare')
        return true;
    if ([':', '=', '->', ',', '(', 'struct'].includes(prev.text))
        return false;
    return prev.line < token.line || prev.text === ';' || prev.text === '}';
}

function readType(tokens, start, source) {
    if (start >= tokens.length)
        return { text: '', tokens: [], next: start };

    const firstLine = tokens[start].line;
    let j = start;
    let sawWord = false;

    while (j < tokens.length) {
        const token = tokens[j];
        if (token.type !== 'ident')
            break;
        if (token.line !== firstLine)
            break;
        if (token.text !== 'struct' && KEYWORD_SET.has(token.text))
            break;
        sawWord = true;
        j++;
    }

    if (!sawWord)
        return { text: '', tokens: [], next: start };

    while (j < tokens.length && tokens[j].text === '*')
        j++;

    while (j < tokens.length && tokens[j].text === '[') {
        const close = findMatching(tokens, j, '[', ']');
        if (close < 0)
            break;
        j = close + 1;
    }

    const typeTokens = tokens.slice(start, j);
    const raw = source.slice(typeTokens[0].start, typeTokens[typeTokens.length - 1].end);
    const text = raw.trim().replace(/\s+/g, ' ')
        .replace(/\s*\*\s*/g, '*')
        .replace(/\s*\[/g, '[');

    return { text, tokens: typeTokens, next: j };
}

function parseParams(tokens, start, end, source) {
    const params = [];
    let partStart = start;
    let parens = 0;
    let brackets = 0;
    let braces = 0;

    function addPart(from, to) {
        if (from >= to)
            return;
        const nameToken = tokens[from];
        if (nameToken.type !== 'ident')
            return;

        let type = 'i32';
        if (tokens[from + 1] && tokens[from + 1].text === ':') {
            const parsed = readType(tokens, from + 2, source);
            if (parsed.text)
                type = parsed.text;
        }

        params.push({
            name: nameToken.text,
            type,
            line: nameToken.line + 1,
            col: nameToken.col + 1
        });
    }

    for (let i = start; i < end; i++) {
        const text = tokens[i].text;
        if (text === '(') parens++;
        else if (text === ')') parens--;
        else if (text === '[') brackets++;
        else if (text === ']') brackets--;
        else if (text === '{') braces++;
        else if (text === '}') braces--;
        else if (text === ',' && parens === 0 && brackets === 0 && braces === 0) {
            addPart(partStart, i);
            partStart = i + 1;
        }
    }
    addPart(partStart, end);
    return params;
}

function isTopLevelDeclaration(tokens, index) {
    const token = tokens[index];
    if (token.braceDepth !== 0)
        return false;

    if (token.text === 'fn' &&
        tokens[index + 1] && tokens[index + 1].type === 'ident' &&
        tokens[index + 2] && tokens[index + 2].text === '(')
        return true;

    if (token.text === 'declare' &&
        ['fn', 'struct'].includes(tokens[index + 1] && tokens[index + 1].text))
        return true;

    if (token.text === 'cimport' || token.text === 'import')
        return true;

    if (token.text === 'struct' && isStructDeclaration(tokens, index))
        return true;

    if (token.text === 'type' &&
        tokens[index + 1] && tokens[index + 1].type === 'ident' &&
        tokens[index + 2] && tokens[index + 2].text === '=')
        return true;

    return false;
}

function collectStructs(tokens, source, analysis) {
    for (let i = 0; i < tokens.length; i++) {
        if (!isStructDeclaration(tokens, i))
            continue;

        const nameToken = tokens[i + 1];
        const name = nameToken.text;
        let structure = analysis.structs.get(name);
        if (!structure) {
            structure = {
                name,
                fields: new Map(),
                complete: false,
                line: tokens[i].line + 1,
                col: tokens[i].col + 1
            };
            analysis.structs.set(name, structure);
        }

        const previous = tokens[i - 1];
        const forward = (previous && previous.text === 'declare') ||
            (tokens[i + 2] && tokens[i + 2].text === 'forward');
        if (forward)
            continue;

        structure.complete = true;

        let bodyStart = i + 2;
        let bodyEnd = tokens.length;

        if (tokens[bodyStart] && tokens[bodyStart].text === '{') {
            const close = findMatching(tokens, bodyStart, '{', '}', bodyEnd);
            bodyStart++;
            bodyEnd = close < 0 ? tokens.length : close;
        } else {
            let k = bodyStart;
            while (k < tokens.length && tokens[k].text !== 'end')
                k++;
            bodyEnd = k;
        }

        let k = bodyStart;
        while (k < bodyEnd) {
            const token = tokens[k];
            if (token.type === 'ident' &&
                tokens[k + 1] && tokens[k + 1].text === ':') {
                const parsed = readType(tokens, k + 2, source);
                if (parsed.text) {
                    structure.fields.set(token.text, {
                        name: token.text,
                        type: parsed.text,
                        line: token.line + 1,
                        col: token.col + 1
                    });
                    k = parsed.next;
                    continue;
                }
            }
            k++;
        }
    }
}

function collectAliases(tokens, source, analysis) {
    for (let i = 0; i < tokens.length; i++) {
        const token = tokens[i];
        if (token.braceDepth !== 0 || token.text !== 'type')
            continue;
        if (!tokens[i + 1] || tokens[i + 1].type !== 'ident')
            continue;
        if (!tokens[i + 2] || tokens[i + 2].text !== '=')
            continue;

        const parsed = readType(tokens, i + 3, source);
        if (!parsed.text)
            continue;

        analysis.aliases.set(tokens[i + 1].text, {
            name: tokens[i + 1].text,
            type: parsed.text,
            line: token.line + 1,
            col: token.col + 1
        });
    }
}

function collectFunctions(tokens, source, analysis) {
    for (let i = 0; i < tokens.length; i++) {
        const token = tokens[i];
        if (token.braceDepth !== 0 || token.text !== 'fn')
            continue;
        if (!tokens[i + 1] || tokens[i + 1].type !== 'ident')
            continue;
        if (!tokens[i + 2] || tokens[i + 2].text !== '(')
            continue;

        const name = tokens[i + 1].text;
        const closeParen = findMatching(tokens, i + 2, '(', ')');
        if (closeParen < 0)
            continue;

        const params = parseParams(tokens, i + 3, closeParen, source);
        let j = closeParen + 1;
        let returnType = 'void';

        if (tokens[j] && tokens[j].text === '->') {
            const parsed = readType(tokens, j + 1, source);
            if (parsed.text)
                returnType = parsed.text;
            j = parsed.next;
        }

        const isPrototype = i > 0 && tokens[i - 1].text === 'declare';
        const fn = {
            name,
            params,
            returnType,
            line: token.line + 1,
            col: token.col + 1,
            startOffset: token.start,
            endOffset: token.end,
            fnIndex: i,
            bodyTokenStart: j,
            bodyTokenEnd: j,
            isPrototype
        };

        if (!isPrototype) {
            if (tokens[j] && tokens[j].text === '{') {
                const closeBrace = findMatching(tokens, j, '{', '}');
                const closeIndex = closeBrace < 0 ? tokens.length : closeBrace;
                fn.bodyTokenStart = j + 1;
                fn.bodyTokenEnd = closeIndex;
                fn.endOffset = closeBrace < 0
                    ? source.length + 1
                    : tokens[closeBrace].start;
            } else {
                let k = j;
                while (k < tokens.length && !isTopLevelDeclaration(tokens, k))
                    k++;
                fn.bodyTokenStart = j;
                fn.bodyTokenEnd = k;
                fn.endOffset = k < tokens.length
                    ? tokens[k].start
                    : source.length + 1;
            }
        }

        const existing = analysis.functions.get(name);
        if (!existing || (!fn.isPrototype && existing.isPrototype))
            analysis.functions.set(name, fn);
        analysis.functionList.push(fn);
    }
}

function resolveImportPath(importer, importName, options = {}) {
    if (!importer)
        return null;

    const names = [importName];
    if (!importName.endsWith('.zime'))
        names.push(importName + '.zime');

    const candidates = [];
    if (path.isAbsolute(importName)) {
        for (const name of names)
            candidates.push(name);
    } else {
        const bases = [path.dirname(importer), process.cwd()];
        if (Array.isArray(options.importDirs))
            bases.push(...options.importDirs);
        for (const base of bases) {
            if (!base)
                continue;
            for (const name of names)
                candidates.push(path.resolve(base, name));
        }
    }

    for (const candidate of candidates) {
        try {
            if (fs.statSync(candidate).isFile()) {
                let real = candidate;
                try { real = fs.realpathSync(candidate); } catch (_) {}
                return { path: real, file: candidate };
            }
        } catch (_) {}
    }
    return null;
}

function mergeImportedAnalysis(analysis, imported) {
    for (const [name, structure] of imported.structs) {
        if (!analysis.structs.has(name))
            analysis.structs.set(name, structure);
    }
    for (const [name, alias] of imported.aliases) {
        if (!analysis.aliases.has(name))
            analysis.aliases.set(name, alias);
    }
    for (const fn of imported.functionList) {
        if (analysis.functions.has(fn.name))
            continue;
        fn.imported = true;
        analysis.functions.set(fn.name, fn);
        analysis.functionList.push(fn);
    }
}

function collectImports(source, tokens, options, analysis, state) {
    if (!options.filename)
        return;

    for (let i = 0; i < tokens.length; i++) {
        const token = tokens[i];
        if (token.text !== 'import' || token.braceDepth !== 0)
            continue;
        const pathToken = tokens[i + 1];
        if (!pathToken || pathToken.type !== 'string' || pathToken.text.length < 2)
            continue;

        const importName = pathToken.text.slice(1, -1);
        const resolved = resolveImportPath(options.filename, importName, options);
        if (!resolved || state.seen.has(resolved.path))
            continue;
        state.seen.add(resolved.path);

        let importedSource;
        try {
            importedSource = fs.readFileSync(resolved.file, 'utf8');
        } catch (_) {
            continue;
        }
        const imported = analyzeInternal(
            importedSource,
            { ...options, filename: resolved.path },
            state
        );
        mergeImportedAnalysis(analysis, imported);
    }
}

function analyzeInternal(source, options, state) {
    const tokens = tokenize(source);
    const analysis = {
        source,
        tokens,
        structs: new Map(),
        aliases: new Map(),
        functions: new Map(),
        functionList: []
    };

    collectStructs(tokens, source, analysis);
    collectAliases(tokens, source, analysis);
    collectFunctions(tokens, source, analysis);
    collectImports(source, tokens, options, analysis, state);
    return analysis;
}

function analyze(source, options = {}) {
    const state = { seen: new Set() };
    if (options.filename) {
        let filename = path.resolve(options.filename);
        try { filename = fs.realpathSync(filename); } catch (_) {}
        state.seen.add(filename);
    }
    return analyzeInternal(source, options, state);
}

function findCurrentFunction(analysis, offset) {
    let best = null;
    for (const fn of analysis.functionList) {
        if (fn.isPrototype || fn.imported)
            continue;
        if (fn.startOffset <= offset && offset <= fn.endOffset) {
            if (!best || fn.startOffset > best.startOffset)
                best = fn;
        }
    }
    return best;
}

function lookupVariableType(name, variables) {
    for (let i = variables.length - 1; i >= 0; i--) {
        if (variables[i].name === name)
            return variables[i].type;
    }
    return '';
}

function typeWords(typeText) {
    const withoutDims = String(typeText).replace(/\[[^\]]*\]/g, ' ');
    return (withoutDims.match(/[A-Za-z_][A-Za-z0-9_]*/g) || []);
}

function resolveStruct(typeText, analysis) {
    if (!typeText)
        return null;

    let current = typeText;
    const seen = new Set();

    for (let round = 0; round < 16; round++) {
        const words = typeWords(current)
            .filter(word => !TYPE_QUALIFIERS.has(word));
        let next = null;

        for (let i = words.length - 1; i >= 0; i--) {
            const word = words[i];
            if (analysis.structs.has(word))
                return analysis.structs.get(word);
            if (analysis.aliases.has(word)) {
                next = analysis.aliases.get(word).type;
                break;
            }
        }

        if (!next || seen.has(next))
            return null;
        seen.add(next);
        current = next;
    }

    return null;
}

function findField(typeText, fieldName, analysis) {
    const structure = resolveStruct(typeText, analysis);
    if (!structure)
        return null;
    const field = structure.fields.get(fieldName);
    return field ? { owner: structure, field } : null;
}

function isKnownTypeText(text, analysis) {
    if (!text)
        return false;
    if (text.includes('*'))
        return true;
    const words = typeWords(text);
    return words.some(word =>
        TYPE_WORD_SET.has(word) ||
        analysis.structs.has(word) ||
        analysis.aliases.has(word));
}

function inferInitializerType(exprTokens, variables, analysis, source) {
    if (!exprTokens || exprTokens.length === 0)
        return '';

    const first = exprTokens[0];

    if (first.text === '&') {
        const inner = inferInitializerType(exprTokens.slice(1), variables, analysis, source);
        if (!inner)
            return '';
        return inner.endsWith('*') ? inner : inner + '*';
    }

    if (first.text === '*') {
        const inner = inferInitializerType(exprTokens.slice(1), variables, analysis, source);
        return inner ? inner.replace(/\*+$/, '') : '';
    }

    if (first.text === '-' || first.text === '+' || first.text === '!' || first.text === '~') {
        const inner = inferInitializerType(exprTokens.slice(1), variables, analysis, source);
        if (inner)
            return inner;
        return 'i32';
    }

    if (first.text === '(') {
        const close = findMatching(exprTokens, 0, '(', ')');
        if (close > 1) {
            const inner = exprTokens.slice(1, close);
            const onlyTypeTokens = inner.every(token =>
                token.type === 'ident' || token.type === 'number' ||
                token.text === '*' || token.text === '[' ||
                token.text === ']' || token.text === 'struct');
            if (onlyTypeTokens) {
                const text = source.slice(inner[0].start, inner[inner.length - 1].end)
                    .trim().replace(/\s+/g, ' ');
                if (isKnownTypeText(text, analysis))
                    return text;
            }
        }
        return '';
    }

    if (first.type === 'number') {
        const text = first.text;
        if (/^0[xXbB]/.test(text) || /^0[0-7]+$/.test(text))
            return 'i32';
        if (/[.eE]/.test(text) || /[fFlL]$/.test(text))
            return 'f64';
        return 'i32';
    }

    if (first.type === 'string')
        return 'str';
    if (first.text === 'true' || first.text === 'false')
        return 'bool';
    if (first.text === 'nil')
        return '';

    if (first.type === 'ident') {
        if (exprTokens[1] && exprTokens[1].text === '(') {
            const fn = analysis.functions.get(first.text);
            return fn ? fn.returnType : '';
        }

        let type = lookupVariableType(first.text, variables);
        if (!type)
            return '';

        let i = 1;
        while (i < exprTokens.length) {
            const token = exprTokens[i];
            if (token.text === '[') {
                const close = findMatching(exprTokens, i, '[', ']');
                if (close < 0)
                    return type;
                type = type.replace(/\[[^\]]*\]\s*$/, '');
                i = close + 1;
                continue;
            }
            if ((token.text === '.' || token.text === '->') &&
                exprTokens[i + 1] && exprTokens[i + 1].type === 'ident') {
                const found = findField(type, exprTokens[i + 1].text, analysis);
                if (!found)
                    return '';
                type = found.field.type;
                i += 2;
                continue;
            }
            break;
        }
        return type;
    }

    return '';
}

function collectVisibleVariables(analysis, cursorOffset) {
    const fn = findCurrentFunction(analysis, cursorOffset);
    if (!fn)
        return { fn: null, variables: [] };

    const variables = fn.params.map(param => ({
        name: param.name,
        type: param.type,
        kind: 'parameter',
        line: param.line
    }));

    const tokens = analysis.tokens;
    const start = fn.bodyTokenStart;
    const end = Math.min(fn.bodyTokenEnd, tokens.length);

    for (let i = start; i < end; i++) {
        const token = tokens[i];
        if (token.start >= cursorOffset)
            break;
        if (token.text !== 'local')
            continue;

        const nameToken = tokens[i + 1];
        if (!nameToken || nameToken.type !== 'ident')
            continue;

        let j = i + 2;
        let type = '';

        if (tokens[j] && tokens[j].text === ':') {
            const parsed = readType(tokens, j + 1, analysis.source);
            type = parsed.text;
            j = parsed.next;
        }

        const initTokens = [];
        if (tokens[j] && tokens[j].text === '=') {
            let parens = 0;
            let brackets = 0;
            let braces = 0;
            const statementLine = tokens[j].line;

            for (let k = j + 1; k < end; k++) {
                const item = tokens[k];
                if (item.text === '(') parens++;
                else if (item.text === ')') {
                    if (parens === 0) break;
                    parens--;
                } else if (item.text === '[') brackets++;
                else if (item.text === ']') {
                    if (brackets === 0) break;
                    brackets--;
                } else if (item.text === '{') braces++;
                else if (item.text === '}') {
                    if (braces === 0) break;
                    braces--;
                }

                if (parens === 0 && brackets === 0 && braces === 0) {
                    if (item.text === ';')
                        break;
                    if (item.line > statementLine)
                        break;
                }
                initTokens.push(item);
            }
        }

        if (!type && initTokens.length)
            type = inferInitializerType(initTokens, variables, analysis, analysis.source);
        if (!type)
            type = 'auto';

        variables.push({
            name: nameToken.text,
            type,
            kind: 'local',
            line: nameToken.line + 1,
            col: nameToken.col + 1
        });
    }

    return { fn, variables };
}

function resolveChainType(chainText, variables, analysis) {
    const first = chainText.match(/^\s*([A-Za-z_][A-Za-z0-9_]*)/);
    if (!first)
        return '';

    let type = lookupVariableType(first[1], variables);
    if (!type)
        return '';

    let i = first[0].length;
    while (i < chainText.length) {
        const rest = chainText.slice(i);

        const index = rest.match(/^\s*\[[^\]]*\]/);
        if (index) {
            i += index[0].length;
            type = type.replace(/\[[^\]]*\]\s*$/, '');
            continue;
        }

        const member = rest.match(/^\s*(?:\.|->)\s*([A-Za-z_][A-Za-z0-9_]*)/);
        if (!member)
            return '';

        const found = findField(type, member[1], analysis);
        if (!found)
            return '';
        type = found.field.type;
        i += member[0].length;
    }

    return type;
}

function formatSignature(fn) {
    const params = fn.params
        .map(param => `${param.name}: ${param.type}`)
        .join(', ');
    return `${fn.name}(${params}) -> ${fn.returnType}`;
}

function collectSemanticProblems(analysis) {
    const problems = [];
    const tokens = analysis.tokens;
    const source = analysis.source;

    for (let i = 0; i < tokens.length; i++) {
        const token = tokens[i];
        if (token.text !== '.' && token.text !== '->')
            continue;

        const fieldToken = tokens[i + 1];
        if (!fieldToken || fieldToken.type !== 'ident')
            continue;

        const before = source.slice(0, token.start);
        const match = before.match(
            /([A-Za-z_][A-Za-z0-9_]*(?:\s*\[[^\]]*\])?(?:\s*(?:\.|->)\s*[A-Za-z_][A-Za-z0-9_]*(?:\s*\[[^\]]*\])?)*)\s*$/
        );
        if (!match)
            continue;

        const { variables } = collectVisibleVariables(analysis, token.start);
        const chainType = resolveChainType(match[1], variables, analysis);
        if (!chainType)
            continue;

        const structure = resolveStruct(chainType, analysis);
        if (!structure || !structure.complete)
            continue;

        if (!structure.fields.has(fieldToken.text)) {
            problems.push({
                line: fieldToken.line + 1,
                column: fieldToken.col + 1,
                message: `у структуры ${structure.name} нет поля '${fieldToken.text}'`
            });
        }
    }

    for (let i = 0; i < tokens.length; i++) {
        const token = tokens[i];
        if (token.type !== 'ident')
            continue;

        const next = tokens[i + 1];
        if (!next || next.text !== '(')
            continue;

        const prev = tokens[i - 1];
        if (prev && (prev.text === 'fn' || prev.text === '.' || prev.text === '->'))
            continue;

        const fn = analysis.functions.get(token.text);
        if (!fn)
            continue;

        const { variables } = collectVisibleVariables(analysis, token.start);
        if (variables.some(variable => variable.name === token.text))
            continue;

        const close = findMatching(tokens, i + 1, '(', ')');
        if (close < 0)
            continue;

        let argumentsCount = 0;
        if (close > i + 2) {
            argumentsCount = 1;
            let depth = 0;
            for (let k = i + 2; k < close; k++) {
                const argToken = tokens[k];
                if (argToken.text === '(' || argToken.text === '[' || argToken.text === '{')
                    depth++;
                else if (argToken.text === ')' || argToken.text === ']' || argToken.text === '}')
                    depth = Math.max(0, depth - 1);
                else if (argToken.text === ',' && depth === 0)
                    argumentsCount++;
            }
        }

        const expected = fn.params.length;
        if (argumentsCount !== expected) {
            problems.push({
                line: token.line + 1,
                column: token.col + 1,
                message: `функция ${fn.name} ожидает аргументов: ${expected}, передано: ${argumentsCount}`
            });
        }
    }

    return problems;
}

function isInsideCommentOrString(source, offset) {
    let state = 'normal';
    let quote = '';
    const end = Math.min(offset, source.length);

    for (let i = 0; i < end; i++) {
        const c = source[i];

        if (state === 'comment') {
            if (c === '\n')
                state = 'normal';
            continue;
        }

        if (state === 'string') {
            if (c === '\\') {
                i++;
                continue;
            }
            if (c === quote)
                state = 'normal';
            continue;
        }

        if (c === '/' && source[i + 1] === '/') {
            state = 'comment';
            i++;
            continue;
        }
        if (c === '-' && source[i + 1] === '-' && !isDecrement(source, i)) {
            state = 'comment';
            i++;
            continue;
        }
        if (c === '"' || c === '\'') {
            state = 'string';
            quote = c;
        }
    }

    return state !== 'normal';
}

module.exports = {
    KEYWORDS,
    BUILTIN_TYPES,
    BUILTIN_FUNCTIONS,
    analyze,
    findCurrentFunction,
    lookupVariableType,
    resolveStruct,
    findField,
    resolveChainType,
    collectVisibleVariables,
    formatSignature,
    findMatching,
    isInsideCommentOrString,
    collectSemanticProblems
};
