// Bootstrap seed lexer: builds build/zime-boot only.
#include "lexer.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char *word;
    TokenKind kind;
} Keyword;

static const Keyword KEYWORDS[] = {
    { "local",    TOK_LOCAL    },
    { "fn",       TOK_FN       },
    { "if",       TOK_IF       },
    { "then",     TOK_THEN     },
    { "else",     TOK_ELSE     },
    { "elseif",   TOK_ELSEIF   },
    { "while",    TOK_WHILE    },
    { "do",       TOK_DO       },
    { "for",      TOK_FOR      },
    { "to",       TOK_TO       },
    { "until",    TOK_UNTIL    },
    { "step",     TOK_STEP     },
    { "return",   TOK_RETURN   },
    { "break",    TOK_BREAK    },
    { "continue", TOK_CONTINUE },
    { "end",      TOK_END      },
    { "cimport",  TOK_CIMPORT  },
    { "import",   TOK_IMPORT   },
    { "struct",   TOK_STRUCT   },
    { "type",     TOK_TYPE     },
    { "declare",  TOK_DECLARE  },
    { "and",      TOK_AND      },
    { "or",       TOK_OR       },
    { "not",      TOK_NOT      },
    { "nil",      TOK_NIL      },
    { "true",     TOK_TRUE     },
    { "false",    TOK_FALSE    },
};

static char peek_char(const Lexer *l, size_t offset) {
    return l->src[l->pos + offset];
}

static bool at_end(const Lexer *l) {
    return l->src[l->pos] == '\0';
}

static char take_char(Lexer *l) {
    char c = l->src[l->pos++];
    if (c == '\n') {
        l->line++;
        l->column = 1;
    } else {
        l->column++;
    }
    return c;
}

static Token make_token(const Lexer *l, TokenKind kind, const char *start,
                        int line, int column) {
    return (Token){
        kind, start, (size_t)(&l->src[l->pos] - start), line, column
    };
}

static Token lex_error(Lexer *l, const char *start, int line, int column,
                       const char *fmt, ...) {
    l->has_error = true;

    va_list args;
    va_start(args, fmt);
    vsnprintf(l->error, sizeof(l->error), fmt, args);
    va_end(args);

    return (Token){
        TOK_ERROR, start, (size_t)(&l->src[l->pos] - start), line, column
    };
}

static bool is_ident_start(char c) {
    return isalpha((unsigned char)c) || c == '_';
}

static bool is_ident_char(char c) {
    return isalnum((unsigned char)c) || c == '_';
}

static bool is_expr_end_char(char c) {
    return isalnum((unsigned char)c) || c == '_' ||
           c == ')' || c == ']' || c == '"' || c == '\'';
}

static TokenKind keyword_kind(const char *text, size_t len) {
    for (size_t i = 0; i < sizeof(KEYWORDS) / sizeof(KEYWORDS[0]); i++) {
        const Keyword *kw = &KEYWORDS[i];
        if (strlen(kw->word) == len && memcmp(kw->word, text, len) == 0)
            return kw->kind;
    }
    return TOK_IDENT;
}

static Token lex_identifier(Lexer *l, const char *start, int line, int col) {
    while (is_ident_char(peek_char(l, 0)))
        take_char(l);

    size_t len = (size_t)(&l->src[l->pos] - start);
    return (Token){ keyword_kind(start, len), start, len, line, col };
}

static Token lex_directive(Lexer *l, const char *start, int line, int col) {
    while (!at_end(l) && peek_char(l, 0) != '\n')
        take_char(l);

    if (peek_char(l, 0) == '\n')
        take_char(l);

    return make_token(l, TOK_DIRECTIVE, start, line, col);
}

static Token lex_quoted(Lexer *l, const char *start, int line, int col) {
    char quote = peek_char(l, 0);
    const char *name = quote == '"' ? "string" : "character";

    take_char(l);

    while (!at_end(l) && peek_char(l, 0) != quote) {
        char c = peek_char(l, 0);

        if (c == '\n')
            return lex_error(l, start, line, col,
                             "unterminated %s literal", name);

        if (c == '\\') {
            take_char(l);
            if (at_end(l) || peek_char(l, 0) == '\n')
                return lex_error(l, start, line, col,
                                 "unterminated %s literal", name);
            take_char(l);
        } else {
            take_char(l);
        }
    }

    if (peek_char(l, 0) != quote)
        return lex_error(l, start, line, col,
                         "unterminated %s literal", name);

    take_char(l);

    TokenKind kind = quote == '"' ? TOK_STRING : TOK_CHAR;
    return make_token(l, kind, start, line, col);
}

static Token lex_number(Lexer *l, const char *start, int line, int col) {
    bool is_float = false;

    if (peek_char(l, 0) == '0' &&
        (peek_char(l, 1) == 'x' || peek_char(l, 1) == 'X')) {
        take_char(l);
        take_char(l);

        size_t digits = 0;
        while (isxdigit((unsigned char)peek_char(l, 0))) {
            take_char(l);
            digits++;
        }

        if (digits == 0)
            return lex_error(l, start, line, col,
                             "hexadecimal literal has no digits");
    } else if (peek_char(l, 0) == '0' &&
               (peek_char(l, 1) == 'b' || peek_char(l, 1) == 'B')) {
        take_char(l);
        take_char(l);

        size_t digits = 0;
        while (peek_char(l, 0) == '0' || peek_char(l, 0) == '1') {
            take_char(l);
            digits++;
        }

        if (digits == 0)
            return lex_error(l, start, line, col,
                             "binary literal has no digits");
        if (isdigit((unsigned char)peek_char(l, 0)))
            return lex_error(l, start, line, col,
                             "invalid digit in binary literal");
    } else {
        if (peek_char(l, 0) == '.') {
            is_float = true;
            take_char(l);
            while (isdigit((unsigned char)peek_char(l, 0)))
                take_char(l);
        } else if (peek_char(l, 0) == '0' &&
                   isdigit((unsigned char)peek_char(l, 1))) {
            take_char(l);
            while (isdigit((unsigned char)peek_char(l, 0))) {
                char digit = take_char(l);
                if (digit > '7')
                    return lex_error(l, start, line, col,
                                     "invalid digit in octal literal");
            }
        } else {
            while (isdigit((unsigned char)peek_char(l, 0)))
                take_char(l);
        }

        if (peek_char(l, 0) == '.' && peek_char(l, 1) != '.') {
            is_float = true;
            take_char(l);
            while (isdigit((unsigned char)peek_char(l, 0)))
                take_char(l);
        }

        if (peek_char(l, 0) == 'e' || peek_char(l, 0) == 'E') {
            is_float = true;
            take_char(l);

            if (peek_char(l, 0) == '+' || peek_char(l, 0) == '-')
                take_char(l);

            if (!isdigit((unsigned char)peek_char(l, 0)))
                return lex_error(l, start, line, col,
                                 "exponent has no digits");

            while (isdigit((unsigned char)peek_char(l, 0)))
                take_char(l);
        }
    }

    if (is_float) {
        while (peek_char(l, 0) == 'f' || peek_char(l, 0) == 'F' ||
               peek_char(l, 0) == 'l' || peek_char(l, 0) == 'L')
            take_char(l);
        return make_token(l, TOK_FLOAT, start, line, col);
    }

    while (peek_char(l, 0) == 'u' || peek_char(l, 0) == 'U' ||
           peek_char(l, 0) == 'l' || peek_char(l, 0) == 'L')
        take_char(l);

    return make_token(l, TOK_INT, start, line, col);
}

static bool is_prefix_decrement_context(const Lexer *l) {
    size_t i = l->pos;
    while (i > 0 && (l->src[i - 1] == ' ' || l->src[i - 1] == '\t' ||
                     l->src[i - 1] == '\r'))
        i--;

    if (i == 0 || l->src[i - 1] == '\n')
        return true;

    return strchr("=([,{;?:+-*/%&|^!~<>", l->src[i - 1]) != NULL;
}

static Token lex_operator(Lexer *l, const char *start, int line, int col) {
    char c = peek_char(l, 0);
    char c1 = peek_char(l, 1);
    char c2 = peek_char(l, 2);

    if (c == '<' && c1 == '<' && c2 == '=') {
        take_char(l); take_char(l); take_char(l);
        return make_token(l, TOK_SHL_ASSIGN, start, line, col);
    }
    if (c == '>' && c1 == '>' && c2 == '=') {
        take_char(l); take_char(l); take_char(l);
        return make_token(l, TOK_SHR_ASSIGN, start, line, col);
    }

    struct { const char *op; TokenKind kind; } two[] = {
        { "==", TOK_EQ },
        { "!=", TOK_NE },
        { "~=", TOK_NE },
        { "<=", TOK_LE },
        { ">=", TOK_GE },
        { "<<", TOK_SHL },
        { ">>", TOK_SHR },
        { "&&", TOK_ANDAND },
        { "||", TOK_OROR },
        { "++", TOK_INCR },
        { "->", TOK_ARROW },
        { "+=", TOK_PLUS_ASSIGN },
        { "-=", TOK_MINUS_ASSIGN },
        { "*=", TOK_STAR_ASSIGN },
        { "/=", TOK_SLASH_ASSIGN },
        { "%=", TOK_PERCENT_ASSIGN },
        { "&=", TOK_AMP_ASSIGN },
        { "|=", TOK_PIPE_ASSIGN },
        { "^=", TOK_CARET_ASSIGN },
    };

    for (size_t i = 0; i < sizeof(two) / sizeof(two[0]); i++) {
        if (c == two[i].op[0] && c1 == two[i].op[1]) {
            take_char(l);
            take_char(l);
            return make_token(l, two[i].kind, start, line, col);
        }
    }

    TokenKind kind = TOK_ERROR;
    switch (c) {
        case ':': kind = TOK_COLON; break;
        case '@': kind = TOK_AT; break;
        case ';': kind = TOK_SEMICOLON; break;
        case ',': kind = TOK_COMMA; break;
        case '.': kind = TOK_DOT; break;
        case '?': kind = TOK_QUESTION; break;
        case '[': kind = TOK_LBRACKET; break;
        case ']': kind = TOK_RBRACKET; break;
        case '(': kind = TOK_LPAREN; break;
        case ')': kind = TOK_RPAREN; break;
        case '{': kind = TOK_LBRACE; break;
        case '}': kind = TOK_RBRACE; break;
        case '=': kind = TOK_ASSIGN; break;
        case '<': kind = TOK_LT; break;
        case '>': kind = TOK_GT; break;
        case '+': kind = TOK_PLUS; break;
        case '-': kind = TOK_MINUS; break;
        case '*': kind = TOK_STAR; break;
        case '/': kind = TOK_SLASH; break;
        case '%': kind = TOK_PERCENT; break;
        case '&': kind = TOK_AMP; break;
        case '|': kind = TOK_PIPE; break;
        case '^': kind = TOK_CARET; break;
        case '~': kind = TOK_TILDE; break;
        case '!': kind = TOK_BANG; break;
        default: break;
    }

    if (kind != TOK_ERROR) {
        take_char(l);
        return make_token(l, kind, start, line, col);
    }

    take_char(l);
    if (isprint((unsigned char)c))
        return lex_error(l, start, line, col, "unexpected character '%c'", c);
    return lex_error(l, start, line, col, "unexpected byte 0x%02x",
                     (unsigned char)c);
}

void lexer_init(Lexer *l, const char *src) {
    memset(l, 0, sizeof(*l));
    l->src = src;
    l->line = 1;
    l->column = 1;
}

Token next_token(Lexer *l) {
    for (;;) {
        if (l->has_error)
            return (Token){ TOK_ERROR, &l->src[l->pos], 0, l->line, l->column };

        char c = peek_char(l, 0);

        if (c == '\0')
            return make_token(l, TOK_EOF, &l->src[l->pos],
                              l->line, l->column);

        if (c == ' ' || c == '\t' || c == '\r') {
            take_char(l);
            continue;
        }

        if (c == '\n') {
            const char *start = &l->src[l->pos];
            int line = l->line;
            int col = l->column;
            take_char(l);
            return make_token(l, TOK_NEWLINE, start, line, col);
        }

        if (c == '/' && peek_char(l, 1) == '/') {
            while (!at_end(l) && peek_char(l, 0) != '\n')
                take_char(l);
            continue;
        }

        if (c == '-' && peek_char(l, 1) == '-') {
            bool postfix = l->pos > 0 && is_expr_end_char(l->src[l->pos - 1]);
            bool prefix = !postfix && is_ident_start(peek_char(l, 2)) &&
                          is_prefix_decrement_context(l);

            if (postfix || prefix) {
                const char *start = &l->src[l->pos];
                int line = l->line;
                int col = l->column;
                take_char(l);
                take_char(l);
                return make_token(l, TOK_DECR, start, line, col);
            }

            while (!at_end(l) && peek_char(l, 0) != '\n')
                take_char(l);
            continue;
        }

        break;
    }

    const char *start = &l->src[l->pos];
    int line = l->line;
    int col = l->column;
    char c = peek_char(l, 0);

    if (c == '#')
        return lex_directive(l, start, line, col);

    if (is_ident_start(c))
        return lex_identifier(l, start, line, col);

    if (isdigit((unsigned char)c) ||
        (c == '.' && isdigit((unsigned char)peek_char(l, 1))))
        return lex_number(l, start, line, col);

    if (c == '"' || c == '\'')
        return lex_quoted(l, start, line, col);

    return lex_operator(l, start, line, col);
}

void lexer_free(Lexer *l) {
    (void)l;
}
