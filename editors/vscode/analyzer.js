'use strict';

const fs = require('fs');
const path = require('path');

const KEYWORDS = [
    'package', 'import', 'func', 'var', 'if', 'else', 'for', 'range',
    'return', 'break', 'continue', 'type', 'struct', 'nil', 'true', 'false'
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
    'getpid', 'getppid', 'getuid', 'geteuid', 'getgid',
    'getegid', 'sysconf', 'isatty', 'strerror', '_exit',
    'path_join', 'path_basename', 'path_dirname', 'path_extension',
    'path_stem', 'path_normalize', 'path_is_absolute',
    'env_get', 'env_has', 'env_set', 'env_unset', 'env_cwd', 'env_home',
    'json_parse', 'json_parse_ex', 'json_stringify', 'json_free',
    'json_new_null', 'json_new_bool', 'json_new_number', 'json_new_string',
    'json_new_array', 'json_new_object', 'json_array_push', 'json_object_set',
    'json_get', 'json_get_index', 'json_type', 'json_object_index',
    'browser_open', 'browser_open_file', 'browser_url_encode',
    'browser_url_decode', 'browser_html_escape', 'browser_query_value',
    'intvec_init', 'intvec_free', 'intvec_push', 'intvec_get', 'intvec_set',
    'strvec_init', 'strvec_free', 'strvec_push', 'strvec_get', 'strvec_join',
    'strmap_init', 'strmap_free', 'strmap_put', 'strmap_get', 'strmap_has'
];

const KEYWORD_SET = new Set(KEYWORDS);
const TYPE_WORD_SET = new Set(BUILTIN_TYPES);
const TYPE_PREFIX_WORDS = new Set([
    'const', 'volatile', 'unsigned', 'signed', 'long', 'short', 'struct'
]);

const MULTI_OPS = [
    '<<=', '>>=', '==', '!=', '<=', '>=', '<<', '>>',
    '&&', '||', '++', '--', ':=', '+=', '-=', '*=', '/=', '%=',
    '&=', '|=', '^='
];

function isWordStart(c) {
    return /[A-Za-z_]/.test(c);
}

function isWordChar(c) {
    return /[A-Za-z0-9_]/.test(c);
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

        if (c === '/' && source[i + 1] === '*') {
            consume(2);
            while (i < length && !(source[i] === '*' && source[i + 1] === '/'))
                consume(1);
            if (i < length)
                consume(2);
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
                type: c === '"' ? 'string' : 'char',
                text: source.slice(start, i),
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

function normalizeTypeText(text) {
    return String(text).trim()
        .replace(/\s+/g, ' ')
        .replace(/\s*\*\s*/g, '*')
        .replace(/\s*\[\s*/g, '[')
        .replace(/\s*\]\s*/g, ']');
}

function readType(tokens, start, source, limit) {
    const end = limit === undefined ? tokens.length : limit;
    if (start >= end)
        return { text: '', tokens: [], next: start };

    let j = start;
    let sawPrefix = false;

    while (j < end && tokens[j].text === '*') {
        j++;
        sawPrefix = true;
    }

    while (j < end && tokens[j].text === '[') {
        const close = findMatching(tokens, j, '[', ']', end);
        if (close < 0)
            break;
        j = close + 1;
        sawPrefix = true;
        while (j < end && tokens[j].text === '*') {
            j++;
        }
    }

    if (j >= end || tokens[j].type !== 'ident') {
        if (!sawPrefix)
            return { text: '', tokens: [], next: start };
        const typeTokens = tokens.slice(start, j);
        const raw = source.slice(typeTokens[0].start, typeTokens[typeTokens.length - 1].end);
        return {
            text: normalizeTypeText(raw),
            tokens: typeTokens,
            next: j
        };
    }

    const first = tokens[j].text;
    j++;
    if (TYPE_PREFIX_WORDS.has(first)) {
        while (j < end && tokens[j].type === 'ident') {
            const previous = tokens[j - 1].text;
            if (previous === 'struct' || previous === 'const' || previous === 'volatile' ||
                previous === 'unsigned' || previous === 'signed' ||
                previous === 'long' || previous === 'short') {
                j++;
                if (previous === 'struct' || previous === 'const' || previous === 'volatile')
                    break;
                if (j < end && tokens[j].type !== 'ident')
                    break;
                if (j - start > 6)
                    break;
                continue;
            }
            break;
        }
    }

    const typeTokens = tokens.slice(start, j);
    const raw = source.slice(typeTokens[0].start, typeTokens[typeTokens.length - 1].end);
    return {
        text: normalizeTypeText(raw),
        tokens: typeTokens,
        next: j
    };
}

function parseParams(tokens, start, end, source) {
    const params = [];
    let i = start;

    while (i < end) {
        while (i < end && (tokens[i].text === ',' || tokens[i].text === ';'))
            i++;
        if (i >= end)
            break;
        if (tokens[i].type !== 'ident') {
            i++;
            continue;
        }

        const names = [tokens[i]];
        i++;

        while (i < end && tokens[i].text === ',') {
            const next = tokens[i + 1];
            const after = tokens[i + 2];
            if (next && next.type === 'ident' && after &&
                (after.text === ',' || after.type === 'ident' ||
                 after.text === '*' || after.text === '[' || after.text === 'struct')) {
                names.push(next);
                i += 2;
                continue;
            }
            break;
        }

        if (i >= end)
            break;
        const parsed = readType(tokens, i, source, end);
        if (!parsed.text) {
            while (i < end && tokens[i].text !== ',')
                i++;
            continue;
        }
        i = parsed.next;

        for (const nameToken of names) {
            params.push({
                name: nameToken.text,
                type: parsed.text,
                line: nameToken.line + 1,
                col: nameToken.col + 1
            });
        }

        if (i < end && tokens[i].text === ',') {
            i++;
            continue;
        }
        if (i < end && tokens[i].type === 'ident') {
            while (i < end && tokens[i].text !== ',')
                i++;
            continue;
        }
        break;
    }

    return params;
}

function parseReceiver(tokens, openParen, closeParen, source) {
    let i = openParen + 1;
    if (i >= closeParen)
        return null;

    if (tokens[i].type === 'ident' && i + 1 < closeParen) {
        const parsed = readType(tokens, i + 1, source, closeParen);
        if (parsed.text) {
            return {
                name: tokens[i].text,
                type: parsed.text,
                line: tokens[i].line + 1,
                col: tokens[i].col + 1
            };
        }
    }

    const parsed = readType(tokens, i, source, closeParen);
    if (!parsed.text)
        return null;
    return {
        name: '',
        type: parsed.text,
        line: tokens[i].line + 1,
        col: tokens[i].col + 1
    };
}

function isStructTypeDecl(tokens, index) {
    return tokens[index].text === 'type' &&
        tokens[index].braceDepth === 0 &&
        tokens[index + 1] && tokens[index + 1].type === 'ident' &&
        tokens[index + 2] && tokens[index + 2].text === 'struct';
}

function collectStructs(tokens, source, analysis) {
    for (let i = 0; i < tokens.length; i++) {
        if (!isStructTypeDecl(tokens, i))
            continue;

        const nameToken = tokens[i + 1];
        const name = nameToken.text;
        let structure = analysis.structs.get(name);
        if (!structure) {
            structure = {
                name,
                fields: new Map(),
                methods: new Map(),
                complete: false,
                line: nameToken.line + 1,
                col: nameToken.col + 1
            };
            analysis.structs.set(name, structure);
        }

        if (!tokens[i + 3] || tokens[i + 3].text !== '{')
            continue;

        structure.complete = true;
        structure.line = nameToken.line + 1;
        structure.col = nameToken.col + 1;

        const openBrace = i + 3;
        const closeBrace = findMatching(tokens, openBrace, '{', '}');
        const bodyEnd = closeBrace < 0 ? tokens.length : closeBrace;

        let k = openBrace + 1;
        while (k < bodyEnd) {
            while (k < bodyEnd && (tokens[k].text === ';' || tokens[k].text === ','))
                k++;
            if (k >= bodyEnd)
                break;
            if (tokens[k].type !== 'ident') {
                k++;
                continue;
            }

            const names = [tokens[k]];
            k++;
            while (k < bodyEnd && tokens[k].text === ',' &&
                   tokens[k + 1] && tokens[k + 1].type === 'ident') {
                names.push(tokens[k + 1]);
                k += 2;
            }

            const parsed = readType(tokens, k, source, bodyEnd);
            if (!parsed.text) {
                k++;
                continue;
            }
            k = parsed.next;

            for (const fieldToken of names) {
                structure.fields.set(fieldToken.text, {
                    name: fieldToken.text,
                    type: parsed.text,
                    line: fieldToken.line + 1,
                    col: fieldToken.col + 1
                });
            }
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
        if (tokens[i + 2] && tokens[i + 2].text === 'struct')
            continue;

        const typeStart = tokens[i + 2] && tokens[i + 2].text === '=' ? i + 3 : i + 2;
        const parsed = readType(tokens, typeStart, source);
        if (!parsed.text)
            continue;

        analysis.aliases.set(tokens[i + 1].text, {
            name: tokens[i + 1].text,
            type: parsed.text,
            line: tokens[i + 1].line + 1,
            col: tokens[i + 1].col + 1
        });
    }
}

function collectFunctions(tokens, source, analysis) {
    for (let i = 0; i < tokens.length; i++) {
        const token = tokens[i];
        if (token.braceDepth !== 0 || token.text !== 'func')
            continue;
        if (!tokens[i + 1])
            continue;

        let j = i + 1;
        let receiver = null;

        if (tokens[j].text === '(') {
            const closeRecv = findMatching(tokens, j, '(', ')');
            if (closeRecv < 0)
                continue;
            receiver = parseReceiver(tokens, j, closeRecv, source);
            if (!receiver)
                continue;
            j = closeRecv + 1;
        }

        if (!tokens[j] || tokens[j].type !== 'ident')
            continue;
        const nameToken = tokens[j];
        if (!tokens[j + 1] || tokens[j + 1].text !== '(')
            continue;

        const closeParen = findMatching(tokens, j + 1, '(', ')');
        if (closeParen < 0)
            continue;

        const params = parseParams(tokens, j + 2, closeParen, source);
        let k = closeParen + 1;
        let returnType = 'void';

        if (k < tokens.length && tokens[k].text !== '{' &&
            tokens[k].text !== ';' && tokens[k].type === 'ident' ||
            (k < tokens.length && (tokens[k].text === '*' || tokens[k].text === '['))) {
            const parsed = readType(tokens, k, source);
            if (parsed.text) {
                returnType = parsed.text;
                k = parsed.next;
            }
        }

        if (!tokens[k] || tokens[k].text !== '{')
            continue;
        const closeBrace = findMatching(tokens, k, '{', '}');
        const closeIndex = closeBrace < 0 ? tokens.length - 1 : closeBrace;

        const fn = {
            name: nameToken.text,
            params,
            returnType,
            receiver,
            isMethod: receiver !== null,
            isPrototype: false,
            imported: false,
            line: nameToken.line + 1,
            col: nameToken.col + 1,
            startOffset: token.start,
            endOffset: closeBrace < 0 ? source.length : tokens[closeBrace].end,
            fnIndex: i,
            bodyTokenStart: k + 1,
            bodyTokenEnd: closeIndex
        };

        if (!fn.isMethod) {
            const existing = analysis.functions.get(fn.name);
            if (!existing)
                analysis.functions.set(fn.name, fn);
        }
        analysis.functionList.push(fn);

        if (fn.isMethod) {
            const structure = resolveStruct(receiver.type, analysis);
            if (structure)
                structure.methods.set(fn.name, fn);
        }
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
            for (const name of names)
                candidates.push(path.resolve(base, 'vendor', name));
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
        if (fn.isMethod || analysis.functions.has(fn.name))
            continue;
        fn.imported = true;
        analysis.functions.set(fn.name, fn);
        analysis.functionList.push(fn);
    }
}

function importPathsFrom(tokens, i) {
    const paths = [];
    const next = tokens[i + 1];
    if (!next)
        return paths;

    if (next.text === '(') {
        const close = findMatching(tokens, i + 1, '(', ')');
        const end = close < 0 ? tokens.length : close;
        let j = i + 2;
        while (j < end) {
            const token = tokens[j];
            if (token.type === 'string') {
                if (j > i + 2 && tokens[j - 1].text === 'c') {
                    j++;
                    continue;
                }
                if (token.text.length >= 2)
                    paths.push(token.text.slice(1, -1));
            }
            j++;
        }
        return paths;
    }

    if (next.text === 'c')
        return paths;
    if (next.text === '.') {
        const stringToken = tokens[i + 2];
        if (stringToken && stringToken.type === 'string' && stringToken.text.length >= 2)
            paths.push(stringToken.text.slice(1, -1));
        return paths;
    }
    if (next.type === 'string' && next.text.length >= 2)
        paths.push(next.text.slice(1, -1));
    return paths;
}

function collectImports(source, tokens, options, analysis, state) {
    if (!options.filename)
        return;

    for (let i = 0; i < tokens.length; i++) {
        const token = tokens[i];
        if (token.text !== 'import' || token.braceDepth !== 0)
            continue;

        for (const importName of importPathsFrom(tokens, i)) {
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

function stripTypePrefixes(typeText) {
    let text = String(typeText || '').trim();
    while (true) {
        const match = text.match(/^(?:\*+|\[[^\]]*\])\s*/);
        if (!match)
            break;
        text = text.slice(match[0].length).trim();
    }
    return text;
}

function baseTypeName(typeText) {
    const text = stripTypePrefixes(typeText);
    if (!text || text.startsWith('struct '))
        return '';
    const match = text.match(/^[A-Za-z_][A-Za-z0-9_]*/);
    return match ? match[0] : '';
}

function resolveStruct(typeText, analysis) {
    if (!typeText)
        return null;

    let current = typeText;
    const seen = new Set();

    for (let round = 0; round < 16; round++) {
        const base = baseTypeName(current);
        if (!base)
            return null;
        if (analysis.structs.has(base))
            return analysis.structs.get(base);
        if (analysis.aliases.has(base)) {
            const next = analysis.aliases.get(base).type;
            if (!next || seen.has(next))
                return null;
            seen.add(next);
            current = next;
            continue;
        }
        return null;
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

function findMethod(typeText, methodName, analysis) {
    const structure = resolveStruct(typeText, analysis);
    if (!structure)
        return null;
    const method = structure.methods.get(methodName);
    return method ? { owner: structure, method } : null;
}

function isKnownTypeText(text, analysis) {
    const normalized = normalizeTypeText(text);
    if (!normalized)
        return false;
    if (normalized.startsWith('struct '))
        return true;
    const base = baseTypeName(normalized);
    if (!base)
        return false;
    return TYPE_WORD_SET.has(base) ||
        analysis.structs.has(base) ||
        analysis.aliases.has(base);
}

function indexedType(typeText) {
    const text = String(typeText || '').trim();
    if (text.startsWith('*'))
        return text.replace(/^\*+\s*/, '');
    if (text.startsWith('[')) {
        const close = text.indexOf(']');
        if (close >= 0)
            return text.slice(close + 1).trim();
    }
    return '';
}

function inferPostfixType(first, exprTokens, variables, analysis) {
    if (first.text === 'func')
        return 'func';

    if (first.type === 'ident' && exprTokens[1] && exprTokens[1].text === '(') {
        const fn = analysis.functions.get(first.text);
        return fn ? fn.returnType : '';
    }

    let type = first.type === 'ident' ? lookupVariableType(first.text, variables) : '';
    if (!type)
        return '';

    let i = 1;
    while (i < exprTokens.length) {
        const token = exprTokens[i];
        if (token.text === '[') {
            const close = findMatching(exprTokens, i, '[', ']');
            if (close < 0)
                return type;
            type = indexedType(type);
            if (!type)
                return '';
            i = close + 1;
            continue;
        }
        if (token.text === '.' && exprTokens[i + 1] &&
            exprTokens[i + 1].type === 'ident') {
            const member = exprTokens[i + 1].text;
            const found = findField(type, member, analysis);
            if (found) {
                type = found.field.type;
                i += 2;
                continue;
            }
            const method = findMethod(type, member, analysis);
            if (method) {
                type = method.method.returnType;
                i += 2;
                if (exprTokens[i] && exprTokens[i].text === '(') {
                    const close = findMatching(exprTokens, i, '(', ')');
                    if (close < 0)
                        return type;
                    i = close + 1;
                }
                continue;
            }
            return '';
        }
        break;
    }
    return type;
}

function inferInitializerType(exprTokens, variables, analysis, source) {
    if (!exprTokens || exprTokens.length === 0)
        return '';

    const first = exprTokens[0];

    if (first.text === '&') {
        const inner = inferInitializerType(exprTokens.slice(1), variables, analysis, source);
        return inner ? '*' + inner : '';
    }

    if (first.text === '*') {
        const inner = inferInitializerType(exprTokens.slice(1), variables, analysis, source);
        return inner ? inner.replace(/^\*+\s*/, '') : '';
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
                const text = normalizeTypeText(
                    source.slice(inner[0].start, inner[inner.length - 1].end)
                );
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
    if (first.type === 'char')
        return 'char';
    if (first.text === 'true' || first.text === 'false')
        return 'bool';
    if (first.text === 'nil')
        return '';

    if (first.type === 'ident')
        return inferPostfixType(first, exprTokens, variables, analysis);

    return '';
}

function collectExpressionTokens(tokens, start, limit) {
    const out = [];
    let parens = 0;
    let brackets = 0;
    let braces = 0;
    let firstLine = null;

    for (let k = start; k < limit; k++) {
        const token = tokens[k];

        if (parens === 0 && brackets === 0 && braces === 0) {
            if (token.text === ';' || token.text === '}' || token.text === ')')
                break;
            if (out.length > 0 && firstLine !== null && token.line > firstLine)
                break;
        }

        if (token.text === '(') parens++;
        else if (token.text === ')') {
            if (parens === 0)
                break;
            parens--;
        } else if (token.text === '[') brackets++;
        else if (token.text === ']') {
            if (brackets === 0)
                break;
            brackets--;
        } else if (token.text === '{') braces++;
        else if (token.text === '}') {
            if (braces === 0)
                break;
            braces--;
        }

        if (firstLine === null)
            firstLine = token.line;
        out.push(token);
    }

    return out;
}

function collectVisibleVariables(analysis, cursorOffset) {
    const fn = findCurrentFunction(analysis, cursorOffset);
    if (!fn)
        return { fn: null, variables: [] };

    const variables = [];

    if (fn.receiver && fn.receiver.name) {
        variables.push({
            name: fn.receiver.name,
            type: fn.receiver.type,
            kind: 'parameter',
            line: fn.receiver.line,
            col: fn.receiver.col
        });
    }

    for (const param of fn.params) {
        variables.push({
            name: param.name,
            type: param.type,
            kind: 'parameter',
            line: param.line,
            col: param.col
        });
    }

    const tokens = analysis.tokens;
    const start = fn.bodyTokenStart;
    const end = Math.min(fn.bodyTokenEnd, tokens.length);

    for (let i = start; i < end; i++) {
        const token = tokens[i];
        if (token.start >= cursorOffset)
            break;

        if (token.text === 'var') {
            const nameToken = tokens[i + 1];
            if (!nameToken || nameToken.type !== 'ident')
                continue;

            let j = i + 2;
            let type = '';

            if (tokens[j] && tokens[j].text !== '=' && tokens[j].text !== ';' &&
                tokens[j].text !== '}' && tokens[j].text !== ')' &&
                tokens[j].line === nameToken.line) {
                const parsed = readType(tokens, j, analysis.source, end);
                if (parsed.text) {
                    type = parsed.text;
                    j = parsed.next;
                }
            }

            if (tokens[j] && tokens[j].text === '=') {
                const initTokens = collectExpressionTokens(tokens, j + 1, end);
                if (!type)
                    type = inferInitializerType(initTokens, variables, analysis, analysis.source);
            }
            if (!type)
                type = 'auto';

            variables.push({
                name: nameToken.text,
                type,
                kind: 'local',
                line: nameToken.line + 1,
                col: nameToken.col + 1
            });
            continue;
        }

        if (token.type === 'ident' && tokens[i + 1] &&
            tokens[i + 1].text === ':=') {
            const previous = tokens[i - 1];
            if (previous && previous.text === '.')
                continue;

            let type = '';
            const initTokens = collectExpressionTokens(tokens, i + 2, end);
            if (initTokens.length > 0 && initTokens[0].text === 'range') {
                type = 'i32';
            } else {
                type = inferInitializerType(initTokens, variables, analysis, analysis.source);
            }
            if (!type)
                type = 'auto';

            variables.push({
                name: token.text,
                type,
                kind: 'local',
                line: token.line + 1,
                col: token.col + 1
            });
        }
    }

    return { fn, variables };
}

function resolveChainType(chainText, variables, analysis) {
    const text = String(chainText || '');
    const firstMatch = text.match(/^\s*([A-Za-z_][A-Za-z0-9_]*)/);
    if (!firstMatch)
        return '';

    let type = lookupVariableType(firstMatch[1], variables);
    if (!type)
        return '';

    let i = firstMatch[0].length;
    while (i < text.length) {
        const rest = text.slice(i);

        const index = rest.match(/^\s*\[[^\]]*\]/);
        if (index) {
            i += index[0].length;
            type = indexedType(type);
            if (!type)
                return '';
            continue;
        }

        const member = rest.match(/^\s*\.\s*([A-Za-z_][A-Za-z0-9_]*)/);
        if (!member)
            return '';

        const found = findField(type, member[1], analysis);
        if (found) {
            type = found.field.type;
            i += member[0].length;
            continue;
        }

        const method = findMethod(type, member[1], analysis);
        if (!method)
            return '';
        type = method.method.returnType;
        i += member[0].length;

        const call = text.slice(i).match(/^\s*\(/);
        if (call) {
            let depth = 0;
            let j = i;
            while (j < text.length) {
                if (text[j] === '(') depth++;
                else if (text[j] === ')') {
                    depth--;
                    if (depth === 0) {
                        j++;
                        break;
                    }
                }
                j++;
            }
            i = j;
        }
    }

    return type;
}

function formatSignature(fn) {
    let receiver = '';
    if (fn.receiver) {
        const recvText = (fn.receiver.name ? fn.receiver.name + ' ' : '') + fn.receiver.type;
        receiver = `(${recvText}) `;
    }
    const params = fn.params
        .map(param => `${param.name} ${param.type}`)
        .join(', ');
    const returnType = fn.returnType && fn.returnType !== 'void'
        ? ' ' + fn.returnType
        : '';
    return `func ${receiver}${fn.name}(${params})${returnType}`;
}

function collectSemanticProblems(analysis) {
    const problems = [];
    const tokens = analysis.tokens;
    const source = analysis.source;

    for (let i = 0; i < tokens.length; i++) {
        const token = tokens[i];
        if (token.text !== '.')
            continue;

        const fieldToken = tokens[i + 1];
        if (!fieldToken || fieldToken.type !== 'ident')
            continue;

        const before = source.slice(0, token.start);
        const match = before.match(
            /([A-Za-z_][A-Za-z0-9_]*(?:\s*\[[^\]]*\])?(?:\s*\.\s*[A-Za-z_][A-Za-z0-9_]*(?:\s*\[[^\]]*\])?)*)\s*$/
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

        if (!structure.fields.has(fieldToken.text) &&
            !structure.methods.has(fieldToken.text)) {
            problems.push({
                line: fieldToken.line + 1,
                column: fieldToken.col + 1,
                message: `struct ${structure.name} has no field '${fieldToken.text}'`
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
        if (prev && (prev.text === 'func' || prev.text === '.'))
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
                message: `function ${fn.name} expects ${expected} argument(s), got ${argumentsCount}`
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

        if (state === 'line-comment') {
            if (c === '\n')
                state = 'normal';
            continue;
        }

        if (state === 'block-comment') {
            if (c === '*' && source[i + 1] === '/') {
                state = 'normal';
                i++;
            }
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
            state = 'line-comment';
            i++;
            continue;
        }
        if (c === '/' && source[i + 1] === '*') {
            state = 'block-comment';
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
    findMethod,
    resolveChainType,
    collectVisibleVariables,
    formatSignature,
    findMatching,
    isInsideCommentOrString,
    collectSemanticProblems
};
