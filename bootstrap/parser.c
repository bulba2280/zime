#define _XOPEN_SOURCE 700

#include "parser.h"
#include "lexer.h"
#include "flib.h"
#include "paths.h"

#include <limits.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char **paths;
    size_t count;
    size_t cap;
} ImportState;

typedef struct {
    Arena *arena;
    const char *src;
    const char *filename;
    Token *tokens;
    size_t token_count;
    size_t pos;
    ImportState *imports;
    int import_depth;
    jmp_buf on_error;
} Parser;

typedef struct {
    Param *items;
    size_t count;
    size_t cap;
} ParamVec;

static Expr *parse_expression(Parser *p);
static Type *parse_type(Parser *p);
static Stmt *parse_statement(Parser *p);

static void print_error(const char *filename, const char *src, int line,
                        int column, const char *message) {
    fprintf(stderr, "%s:%d:%d: error: %s\n",
            filename ? filename : "<input>", line, column, message);

    const char *line_start = src;
    int current = 1;
    while (current < line && *line_start) {
        if (*line_start == '\n')
            current++;
        line_start++;
    }

    const char *line_end = line_start;
    while (*line_end && *line_end != '\n')
        line_end++;

    int length = (int)(line_end - line_start);
    if (length <= 0)
        return;

    fprintf(stderr, "  %.*s\n  ", length, line_start);

    int caret = column < 1 ? 1 : column;
    if (caret > length + 1)
        caret = length + 1;

    for (int i = 1; i < caret; i++)
        fputc(line_start[i - 1] == '\t' ? '\t' : ' ', stderr);

    fputs("^\n", stderr);
}

static _Noreturn void parser_error(Parser *p, int line, int column,
                                   const char *fmt, ...) {
    char message[512];

    va_list args;
    va_start(args, fmt);
    vsnprintf(message, sizeof(message), fmt, args);
    va_end(args);

    print_error(p->filename, p->src, line, column, message);
    if (strstr(message, "expected '}'") || strstr(message, "unterminated"))
        fputs("help: check the matching braces\n", stderr);
    else if (strstr(message, "expected declaration"))
        fputs("help: top-level declarations are package, import, func and type\n", stderr);
    longjmp(p->on_error, 1);
}

static Token peek(Parser *p) {
    return p->tokens[p->pos];
}

static Token peek_n(Parser *p, size_t offset) {
    size_t index = p->pos + offset;
    if (index >= p->token_count)
        index = p->token_count - 1;
    return p->tokens[index];
}

static Token advance(Parser *p) {
    Token t = peek(p);
    if (p->pos + 1 < p->token_count)
        p->pos++;
    return t;
}

static bool check(Parser *p, TokenKind kind) {
    return peek(p).kind == kind;
}

static bool match(Parser *p, TokenKind kind) {
    if (!check(p, kind))
        return false;
    advance(p);
    return true;
}

static Token expect(Parser *p, TokenKind kind, const char *what) {
    Token t = peek(p);
    if (t.kind != kind)
        parser_error(p, t.line, t.column, "expected %s", what);
    return advance(p);
}

static bool token_is_word(Token t, const char *word) {
    size_t len = strlen(word);
    return t.kind == TOK_IDENT && t.len == len &&
           memcmp(t.start, word, len) == 0;
}

static void skip_newlines(Parser *p) {
    while (match(p, TOK_NEWLINE))
        ;
}

static void skip_separators(Parser *p) {
    while (check(p, TOK_NEWLINE) || check(p, TOK_SEMICOLON))
        advance(p);
}

static void end_statement(Parser *p) {
    if (match(p, TOK_SEMICOLON)) {
        skip_separators(p);
        return;
    }

    if (match(p, TOK_NEWLINE)) {
        skip_separators(p);
        return;
    }

    Token t = peek(p);
    if (t.kind == TOK_EOF || t.kind == TOK_RBRACE)
        return;

    parser_error(p, t.line, t.column, "expected newline or ';'");
}

static Expr *new_expr(Parser *p, ExprKind kind, int line, int column) {
    Expr *e = arena_alloc(p->arena, sizeof(*e));
    e->kind = kind;
    e->line = line;
    e->column = column;
    return e;
}

static Stmt *new_stmt(Parser *p, StmtKind kind, Token at) {
    Stmt *s = arena_alloc(p->arena, sizeof(*s));
    s->kind = kind;
    s->line = at.line;
    s->column = at.column;
    return s;
}

static Decl *new_decl(Parser *p, DeclKind kind, Token at) {
    Decl *d = arena_alloc(p->arena, sizeof(*d));
    d->kind = kind;
    d->line = at.line;
    d->column = at.column;
    return d;
}

static Type *new_type(Parser *p, int line, int column) {
    Type *t = arena_alloc(p->arena, sizeof(*t));
    t->line = line;
    t->column = column;
    return t;
}

static void expr_list_push(Parser *p, ExprList *list, Expr *e) {
    if (list->count == list->cap) {
        size_t cap = list->cap ? list->cap * 2 : 4;
        list->items = arena_realloc(p->arena, list->items,
                                    list->cap * sizeof(*list->items),
                                    cap * sizeof(*list->items));
        list->cap = cap;
    }
    list->items[list->count++] = e;
}

static void stmt_list_push(Parser *p, StmtList *list, Stmt *s) {
    if (list->count == list->cap) {
        size_t cap = list->cap ? list->cap * 2 : 4;
        list->items = arena_realloc(p->arena, list->items,
                                    list->cap * sizeof(*list->items),
                                    cap * sizeof(*list->items));
        list->cap = cap;
    }
    list->items[list->count++] = s;
}

static void decl_list_push(Parser *p, DeclList *list, Decl *d) {
    if (list->count == list->cap) {
        size_t cap = list->cap ? list->cap * 2 : 8;
        list->items = arena_realloc(p->arena, list->items,
                                    list->cap * sizeof(*list->items),
                                    cap * sizeof(*list->items));
        list->cap = cap;
    }
    list->items[list->count++] = d;
}

static void param_vec_push(Parser *p, ParamVec *v, Param param) {
    if (v->count == v->cap) {
        size_t cap = v->cap ? v->cap * 2 : 4;
        v->items = arena_realloc(p->arena, v->items,
                                 v->cap * sizeof(*v->items),
                                 cap * sizeof(*v->items));
        v->cap = cap;
    }
    v->items[v->count++] = param;
}

static void field_push(Parser *p, Decl *d, Field field) {
    if (d->as.structure.field_count == d->as.structure.field_cap) {
        size_t cap = d->as.structure.field_cap ? d->as.structure.field_cap * 2 : 4;
        d->as.structure.fields = arena_realloc(
            p->arena, d->as.structure.fields,
            d->as.structure.field_cap * sizeof(*d->as.structure.fields),
            cap * sizeof(*d->as.structure.fields));
        d->as.structure.field_cap = cap;
    }
    d->as.structure.fields[d->as.structure.field_count++] = field;
}

static void branch_push(Parser *p, Stmt *s, IfBranch branch) {
    if (s->as.ifs.count == s->as.ifs.cap) {
        size_t cap = s->as.ifs.cap ? s->as.ifs.cap * 2 : 2;
        s->as.ifs.branches = arena_realloc(
            p->arena, s->as.ifs.branches,
            s->as.ifs.cap * sizeof(*s->as.ifs.branches),
            cap * sizeof(*s->as.ifs.branches));
        s->as.ifs.cap = cap;
    }
    s->as.ifs.branches[s->as.ifs.count++] = branch;
}

static Type *copy_type(Parser *p, const Type *src) {
    Type *t = new_type(p, src->line, src->column);
    t->name = src->name;
    t->pointers = src->pointers;
    t->dims = src->dims;
    return t;
}

/* Go-style type: *T, [N]T, [N]*T and C multi-word names such as struct stat. */
static Type *parse_type(Parser *p) {
    Token first = peek(p);
    int pointers = 0;
    ExprList dims = {0};

    while (match(p, TOK_STAR))
        pointers++;

    while (check(p, TOK_LBRACKET)) {
        Token open = advance(p);
        skip_newlines(p);
        Expr *dim = parse_expression(p);
        skip_newlines(p);
        if (dim == NULL)
            parser_error(p, open.line, open.column, "expected array length");
        expect(p, TOK_RBRACKET, "']'");
        expr_list_push(p, &dims, dim);
        while (match(p, TOK_STAR))
            pointers++;
    }

    char name[512];
    size_t length = 0;
    name[0] = '\0';
    bool got_name = false;

    while (check(p, TOK_IDENT) || check(p, TOK_STRUCT)) {
        Token t = advance(p);
        if (got_name && length + 1 < sizeof(name))
            name[length++] = ' ';
        if (length + t.len < sizeof(name)) {
            memcpy(name + length, t.start, t.len);
            length += t.len;
            name[length] = '\0';
        }
        got_name = true;
    }

    if (!got_name)
        parser_error(p, first.line, first.column, "expected type");

    Type *type = new_type(p, first.line, first.column);
    type->name = arena_strndup(p->arena, name, length);
    type->pointers = pointers;
    type->dims = dims;
    return type;
}

static Op binary_op(TokenKind kind) {
    switch (kind) {
        case TOK_OROR:    return OP_OR;
        case TOK_ANDAND:  return OP_AND;
        case TOK_PIPE:    return OP_BITOR;
        case TOK_CARET:   return OP_BITXOR;
        case TOK_AMP:     return OP_BITAND;
        case TOK_EQ:      return OP_EQ;
        case TOK_NE:      return OP_NE;
        case TOK_LT:      return OP_LT;
        case TOK_GT:      return OP_GT;
        case TOK_LE:      return OP_LE;
        case TOK_GE:      return OP_GE;
        case TOK_SHL:     return OP_SHL;
        case TOK_SHR:     return OP_SHR;
        case TOK_PLUS:    return OP_ADD;
        case TOK_MINUS:   return OP_SUB;
        case TOK_STAR:    return OP_MUL;
        case TOK_SLASH:   return OP_DIV;
        case TOK_PERCENT: return OP_MOD;
        default:          return OP_NONE;
    }
}

static int binary_precedence(TokenKind kind) {
    switch (kind) {
        case TOK_OROR:    return 1;
        case TOK_ANDAND:  return 2;
        case TOK_PIPE:    return 3;
        case TOK_CARET:   return 4;
        case TOK_AMP:     return 5;
        case TOK_EQ:
        case TOK_NE:      return 6;
        case TOK_LT:
        case TOK_GT:
        case TOK_LE:
        case TOK_GE:      return 7;
        case TOK_SHL:
        case TOK_SHR:     return 8;
        case TOK_PLUS:
        case TOK_MINUS:   return 9;
        case TOK_STAR:
        case TOK_SLASH:
        case TOK_PERCENT: return 10;
        default:          return 0;
    }
}

static Op assignment_op(TokenKind kind) {
    switch (kind) {
        case TOK_ASSIGN:         return OP_ASSIGN;
        case TOK_PLUS_ASSIGN:    return OP_ADD_ASSIGN;
        case TOK_MINUS_ASSIGN:   return OP_SUB_ASSIGN;
        case TOK_STAR_ASSIGN:    return OP_MUL_ASSIGN;
        case TOK_SLASH_ASSIGN:   return OP_DIV_ASSIGN;
        case TOK_PERCENT_ASSIGN: return OP_MOD_ASSIGN;
        case TOK_AMP_ASSIGN:     return OP_AND_ASSIGN;
        case TOK_PIPE_ASSIGN:    return OP_OR_ASSIGN;
        case TOK_CARET_ASSIGN:   return OP_XOR_ASSIGN;
        case TOK_SHL_ASSIGN:     return OP_SHL_ASSIGN;
        case TOK_SHR_ASSIGN:     return OP_SHR_ASSIGN;
        default:                 return OP_NONE;
    }
}

static Op unary_op(TokenKind kind) {
    switch (kind) {
        case TOK_MINUS: return OP_NEG;
        case TOK_PLUS:  return OP_POS;
        case TOK_BANG:  return OP_NOT;
        case TOK_TILDE: return OP_BITNOT;
        case TOK_AMP:   return OP_ADDR;
        case TOK_STAR:  return OP_DEREF;
        case TOK_INCR:  return OP_PREINC;
        case TOK_DECR:  return OP_PREDEC;
        default:        return OP_NONE;
    }
}

static bool is_lvalue(Expr *e) {
    switch (e->kind) {
        case EXPR_IDENT:
        case EXPR_INDEX:
        case EXPR_MEMBER:
            return true;
        case EXPR_UNARY:
            return e->as.unary.op == OP_DEREF;
        case EXPR_PAREN:
            return is_lvalue(e->as.paren);
        default:
            return false;
    }
}

static bool is_builtin_type_word(Token t) {
    static const char *words[] = {
        "i32", "i64", "u32", "u64", "u8", "f32", "f64", "char",
        "bool", "str", "usize", "void", "FILE", "size_t", "ssize_t",
        "int", "long", "short", "unsigned", "signed", "float", "double",
        "uint", "int32_t", "int64_t", "uint32_t", "uint64_t", "uint8_t",
    };
    if (t.kind != TOK_IDENT)
        return false;
    for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); i++) {
        if (token_is_word(t, words[i]))
            return true;
    }
    return false;
}

static bool is_cast_start(Parser *p) {
    if (!check(p, TOK_LPAREN))
        return false;

    size_t i = 1;
    bool had_star = false;
    bool had_array = false;
    Token first_word = peek_n(p, i);

    while (peek_n(p, i).kind == TOK_STAR) {
        had_star = true;
        i++;
    }
    while (peek_n(p, i).kind == TOK_LBRACKET) {
        had_array = true;
        int depth = 0;
        do {
            TokenKind k = peek_n(p, i).kind;
            if (k == TOK_LBRACKET)
                depth++;
            else if (k == TOK_RBRACKET)
                depth--;
            if (k == TOK_EOF || k == TOK_NEWLINE)
                return false;
            i++;
        } while (depth > 0);
        while (peek_n(p, i).kind == TOK_STAR) {
            had_star = true;
            i++;
        }
    }

    int words = 0;
    if (words == 0 && (peek_n(p, i).kind == TOK_IDENT ||
                       peek_n(p, i).kind == TOK_STRUCT))
        first_word = peek_n(p, i);
    while (peek_n(p, i).kind == TOK_IDENT || peek_n(p, i).kind == TOK_STRUCT) {
        words++;
        i++;
    }
    if (words == 0)
        return false;

    if (peek_n(p, i).kind != TOK_RPAREN)
        return false;

    TokenKind after = peek_n(p, i + 1).kind;
    switch (after) {
        case TOK_IDENT:
        case TOK_INT:
        case TOK_FLOAT:
        case TOK_STRING:
        case TOK_CHAR:
        case TOK_TRUE:
        case TOK_FALSE:
        case TOK_NIL:
        case TOK_BANG:
        case TOK_TILDE:
        case TOK_LPAREN:
        case TOK_INCR:
        case TOK_DECR:
        case TOK_FUNC:
            return true;
        case TOK_MINUS:
        case TOK_PLUS:
        case TOK_AMP:
        case TOK_STAR:
            return had_star || had_array || words > 1 ||
                   is_builtin_type_word(first_word);
        default:
            return false;
    }
}

static Expr *parse_lambda(Parser *p);

static Expr *parse_primary(Parser *p) {
    Token t = peek(p);

    switch (t.kind) {
        case TOK_IDENT: {
            advance(p);
            Expr *e = new_expr(p, EXPR_IDENT, t.line, t.column);
            e->as.ident = arena_strndup(p->arena, t.start, t.len);
            return e;
        }
        case TOK_INT:
        case TOK_FLOAT: {
            advance(p);
            Expr *e = new_expr(p, EXPR_NUMBER, t.line, t.column);
            e->as.literal = arena_strndup(p->arena, t.start, t.len);
            return e;
        }
        case TOK_STRING: {
            advance(p);
            Expr *e = new_expr(p, EXPR_STRING, t.line, t.column);
            e->as.literal = arena_strndup(p->arena, t.start, t.len);
            return e;
        }
        case TOK_CHAR: {
            advance(p);
            Expr *e = new_expr(p, EXPR_CHAR, t.line, t.column);
            e->as.literal = arena_strndup(p->arena, t.start, t.len);
            return e;
        }
        case TOK_TRUE:
            advance(p);
            return new_expr(p, EXPR_TRUE, t.line, t.column);
        case TOK_FALSE:
            advance(p);
            return new_expr(p, EXPR_FALSE, t.line, t.column);
        case TOK_NIL:
            advance(p);
            return new_expr(p, EXPR_NIL, t.line, t.column);
        case TOK_FUNC:
            return parse_lambda(p);
        case TOK_LPAREN: {
            advance(p);
            skip_newlines(p);
            Expr *inner = parse_expression(p);
            skip_newlines(p);
            expect(p, TOK_RPAREN, "')'");
            Expr *e = new_expr(p, EXPR_PAREN, t.line, t.column);
            e->as.paren = inner;
            return e;
        }
        default:
            parser_error(p, t.line, t.column, "expected expression");
    }
}

static Expr *parse_postfix(Parser *p) {
    Expr *expr = parse_primary(p);

    for (;;) {
        if (check(p, TOK_LPAREN)) {
            Token open = advance(p);
            Expr *call = new_expr(p, EXPR_CALL, open.line, open.column);
            call->as.call.callee = expr;

            skip_newlines(p);
            if (!check(p, TOK_RPAREN)) {
                for (;;) {
                    Expr *arg = parse_expression(p);
                    expr_list_push(p, &call->as.call.args, arg);
                    skip_newlines(p);
                    if (match(p, TOK_COMMA)) {
                        skip_newlines(p);
                        continue;
                    }
                    break;
                }
            }

            expect(p, TOK_RPAREN, "')'");
            expr = call;
        } else if (check(p, TOK_LBRACKET)) {
            Token open = advance(p);
            skip_newlines(p);
            Expr *index = parse_expression(p);
            skip_newlines(p);
            expect(p, TOK_RBRACKET, "']'");

            Expr *e = new_expr(p, EXPR_INDEX, open.line, open.column);
            e->as.index.object = expr;
            e->as.index.index = index;
            expr = e;
        } else if (check(p, TOK_DOT)) {
            Token op = advance(p);
            Token field = expect(p, TOK_IDENT, "field or method name");

            Expr *e = new_expr(p, EXPR_MEMBER, op.line, op.column);
            e->as.member.object = expr;
            e->as.member.field = arena_strndup(p->arena, field.start, field.len);
            e->as.member.arrow = false;
            expr = e;
        } else if (check(p, TOK_ARROW)) {
            Token op = advance(p);
            parser_error(p, op.line, op.column,
                         "'->' is not part of Zime; use '.' for fields");
        } else if (check(p, TOK_INCR) || check(p, TOK_DECR)) {
            Token op = advance(p);
            Expr *e = new_expr(p, EXPR_POSTFIX, op.line, op.column);
            e->as.postfix.op = op.kind == TOK_INCR ? OP_POSTINC : OP_POSTDEC;
            e->as.postfix.operand = expr;
            expr = e;
        } else {
            break;
        }
    }

    return expr;
}

static Expr *parse_unary(Parser *p) {
    Token t = peek(p);

    if (is_cast_start(p)) {
        advance(p);
        Type *type = parse_type(p);
        expect(p, TOK_RPAREN, "')'");
        Expr *value = parse_unary(p);

        Expr *e = new_expr(p, EXPR_CAST, t.line, t.column);
        e->as.cast.ty = type;
        e->as.cast.value = value;
        return e;
    }

    Op op = unary_op(t.kind);
    if (op != OP_NONE) {
        advance(p);
        skip_newlines(p);
        Expr *operand = parse_unary(p);
        Expr *e = new_expr(p, EXPR_UNARY, t.line, t.column);
        e->as.unary.op = op;
        e->as.unary.operand = operand;
        return e;
    }

    return parse_postfix(p);
}

static Expr *parse_binary(Parser *p, int min_precedence) {
    Expr *left = parse_unary(p);

    for (;;) {
        Token op = peek(p);
        int precedence = binary_precedence(op.kind);
        if (precedence == 0 || precedence < min_precedence)
            break;

        advance(p);
        skip_newlines(p);
        Expr *right = parse_binary(p, precedence + 1);

        Expr *e = new_expr(p, EXPR_BINARY, op.line, op.column);
        e->as.binary.op = binary_op(op.kind);
        e->as.binary.left = left;
        e->as.binary.right = right;
        left = e;
    }

    return left;
}

static Expr *parse_assignment(Parser *p) {
    Expr *left = parse_binary(p, 1);
    Token op = peek(p);
    Op assign = assignment_op(op.kind);
    if (assign == OP_NONE)
        return left;

    advance(p);
    if (!is_lvalue(left))
        parser_error(p, op.line, op.column,
                     "left side of assignment is not assignable");

    skip_newlines(p);
    Expr *right = parse_assignment(p);

    Expr *e = new_expr(p, EXPR_ASSIGN, op.line, op.column);
    e->as.assign.op = assign;
    e->as.assign.target = left;
    e->as.assign.value = right;
    return e;
}

static Expr *parse_expression(Parser *p) {
    return parse_assignment(p);
}

static void parse_params(Parser *p, ParamVec *out) {
    skip_newlines(p);
    if (check(p, TOK_RPAREN))
        return;

    for (;;) {
        skip_newlines(p);
        Token first = expect(p, TOK_IDENT, "parameter name");
        Token *names = NULL;
        size_t name_count = 0;
        size_t name_cap = 0;

        names = arena_realloc(p->arena, names, 0, sizeof(*names) * 4);
        name_cap = 4;
        names[name_count++] = first;

        while (check(p, TOK_COMMA)) {
            /* A comma right after names belongs to a grouped parameter list
               such as (a, b i32); a comma after a type starts a new param. */
            size_t save = p->pos;
            advance(p);
            skip_newlines(p);
            if (!check(p, TOK_IDENT)) {
                p->pos = save;
                break;
            }
            Token next = peek(p);
            Token after = peek_n(p, 1);
            if (after.kind == TOK_COMMA || after.kind == TOK_IDENT ||
                after.kind == TOK_STAR || after.kind == TOK_LBRACKET ||
                after.kind == TOK_STRUCT) {
                advance(p);
                if (name_count == name_cap) {
                    size_t cap = name_cap * 2;
                    names = arena_realloc(p->arena, names,
                                          name_cap * sizeof(*names),
                                          cap * sizeof(*names));
                    name_cap = cap;
                }
                names[name_count++] = next;
                continue;
            }
            p->pos = save;
            break;
        }

        Type *type = parse_type(p);
        for (size_t i = 0; i < name_count; i++) {
            Token nm = names[i];
            param_vec_push(p, out, (Param){
                .name = arena_strndup(p->arena, nm.start, nm.len),
                .ty = copy_type(p, type),
                .line = nm.line,
                .column = nm.column,
            });
        }

        skip_newlines(p);
        if (match(p, TOK_COMMA)) {
            skip_newlines(p);
            if (check(p, TOK_RPAREN))
                break;
            continue;
        }
        break;
    }
}

static Expr *parse_lambda(Parser *p) {
    Token start = expect(p, TOK_FUNC, "'func'");
    expect(p, TOK_LPAREN, "'('");

    ParamVec params = {0};
    parse_params(p, &params);
    expect(p, TOK_RPAREN, "')'");

    skip_newlines(p);
    Type *ret = NULL;
    if (!check(p, TOK_LBRACE))
        ret = parse_type(p);

    skip_newlines(p);
    expect(p, TOK_LBRACE, "'{'");
    StmtList body = {0};
    for (;;) {
        skip_separators(p);
        if (check(p, TOK_RBRACE) || check(p, TOK_EOF))
            break;
        if (check(p, TOK_RBRACE))
            break;
        stmt_list_push(p, &body, parse_statement(p));
    }
    if (check(p, TOK_EOF))
        parser_error(p, peek(p).line, peek(p).column,
                     "unterminated function literal; expected '}'");
    expect(p, TOK_RBRACE, "'}'");

    Expr *e = new_expr(p, EXPR_LAMBDA, start.line, start.column);
    e->as.lambda.params = params.items;
    e->as.lambda.param_count = params.count;
    e->as.lambda.param_cap = params.cap;
    e->as.lambda.ret = ret;
    e->as.lambda.body = body;
    return e;
}

static StmtList parse_brace_contents(Parser *p) {
    StmtList body = {0};

    for (;;) {
        skip_separators(p);
        if (check(p, TOK_RBRACE) || check(p, TOK_EOF))
            break;
        stmt_list_push(p, &body, parse_statement(p));
    }

    return body;
}

static StmtList parse_brace_block(Parser *p, const char *what) {
    skip_newlines(p);
    expect(p, TOK_LBRACE, "'{'");
    StmtList body = parse_brace_contents(p);

    if (check(p, TOK_EOF))
        parser_error(p, peek(p).line, peek(p).column,
                     "unterminated %s block; expected '}'", what);

    expect(p, TOK_RBRACE, "'}'");
    return body;
}

static Stmt *make_local(Parser *p, Token start, char *name, Type *ty,
                        Expr *init) {
    if (!ty && !init)
        parser_error(p, start.line, start.column,
                     "variable declaration needs a type or initializer");
    Stmt *s = new_stmt(p, STMT_LOCAL, start);
    s->as.loc.name = name;
    s->as.loc.ty = ty;
    s->as.loc.init = init;
    return s;
}

static Stmt *parse_var_decl(Parser *p, bool consume_end) {
    Token start = expect(p, TOK_VAR, "'var'");
    Token name = expect(p, TOK_IDENT, "variable name");
    Type *ty = NULL;

    if (!check(p, TOK_ASSIGN) && !check(p, TOK_NEWLINE) &&
        !check(p, TOK_SEMICOLON) && !check(p, TOK_EOF) &&
        !check(p, TOK_RBRACE) && !check(p, TOK_COMMA)) {
        ty = parse_type(p);
    }

    Expr *init = NULL;
    if (match(p, TOK_ASSIGN)) {
        skip_newlines(p);
        init = parse_expression(p);
    }

    if (consume_end)
        end_statement(p);

    return make_local(p, start,
                      arena_strndup(p->arena, name.start, name.len),
                      ty, init);
}

static Stmt *parse_short_decl(Parser *p, bool consume_end) {
    Token name = expect(p, TOK_IDENT, "variable name");
    Token op = expect(p, TOK_COLONEQ, "':='");
    skip_newlines(p);
    Expr *init = parse_expression(p);
    if (consume_end)
        end_statement(p);
    return make_local(p, op,
                      arena_strndup(p->arena, name.start, name.len),
                      NULL, init);
}

static Stmt *parse_if(Parser *p) {
    Token start = expect(p, TOK_IF, "'if'");
    Stmt *s = new_stmt(p, STMT_IF, start);

    for (;;) {
        skip_newlines(p);
        Expr *cond = parse_expression(p);
        StmtList body = parse_brace_block(p, "if");
        branch_push(p, s, (IfBranch){ .cond = cond, .body = body });

        skip_newlines(p);
        if (!match(p, TOK_ELSE))
            break;
        skip_newlines(p);
        if (match(p, TOK_IF))
            continue;
        s->as.ifs.has_else = true;
        s->as.ifs.else_body = parse_brace_block(p, "else");
        break;
    }

    return s;
}

static Stmt *parse_for(Parser *p) {
    Token start = expect(p, TOK_FOR, "'for'");

    if (check(p, TOK_LBRACE)) {
        StmtList body = parse_brace_block(p, "for");
        Stmt *s = new_stmt(p, STMT_WHILE, start);
        Expr *cond = new_expr(p, EXPR_TRUE, start.line, start.column);
        s->as.whiles.cond = cond;
        s->as.whiles.body = body;
        return s;
    }

    /* for i := range n { ... } lowers to a counted loop. */
    if (check(p, TOK_IDENT) && peek_n(p, 1).kind == TOK_COLONEQ &&
        peek_n(p, 2).kind == TOK_RANGE) {
        Token var = advance(p);
        advance(p); /* := */
        advance(p); /* range */
        Expr *limit = parse_expression(p);
        StmtList body = parse_brace_block(p, "for");

        Expr *zero = new_expr(p, EXPR_NUMBER, var.line, var.column);
        zero->as.literal = arena_strdup(p->arena, "0");

        Type *itype = new_type(p, var.line, var.column);
        itype->name = arena_strdup(p->arena, "i32");
        char *vname = arena_strndup(p->arena, var.start, var.len);
        Stmt *init = make_local(p, var, vname, itype, zero);

        Expr *lhs = new_expr(p, EXPR_IDENT, var.line, var.column);
        lhs->as.ident = vname;
        /* limit may be an arbitrary expression; keep a copy per evaluation. */
        Expr *cond = new_expr(p, EXPR_BINARY, var.line, var.column);
        cond->as.binary.op = OP_LT;
        cond->as.binary.left = lhs;
        cond->as.binary.right = limit;

        Expr *post_target = new_expr(p, EXPR_IDENT, var.line, var.column);
        post_target->as.ident = vname;
        Expr *post = new_expr(p, EXPR_POSTFIX, var.line, var.column);
        post->as.postfix.op = OP_POSTINC;
        post->as.postfix.operand = post_target;

        Stmt *s = new_stmt(p, STMT_FOR, start);
        s->as.fors.init = init;
        s->as.fors.cond = cond;
        s->as.fors.post = post;
        s->as.fors.body = body;
        return s;
    }

    Stmt *init_stmt = NULL;

    if (check(p, TOK_VAR)) {
        init_stmt = parse_var_decl(p, false);
        expect(p, TOK_SEMICOLON, "';' after for initializer");
    } else if (check(p, TOK_IDENT) && peek_n(p, 1).kind == TOK_COLONEQ) {
        init_stmt = parse_short_decl(p, false);
        expect(p, TOK_SEMICOLON, "';' after for initializer");
    } else if (check(p, TOK_SEMICOLON)) {
        advance(p);
    } else {
        Token expr_at = peek(p);
        Expr *first = parse_expression(p);

        if (check(p, TOK_LBRACE)) {
            StmtList body = parse_brace_block(p, "for");
            Stmt *s = new_stmt(p, STMT_WHILE, expr_at);
            s->as.whiles.cond = first;
            s->as.whiles.body = body;
            return s;
        }

        if (!match(p, TOK_SEMICOLON))
            parser_error(p, peek(p).line, peek(p).column,
                         "expected '{' or ';' after for header");

        init_stmt = new_stmt(p, STMT_EXPR, expr_at);
        init_stmt->as.expr = first;
    }

    skip_newlines(p);
    Expr *cond = NULL;
    if (!check(p, TOK_SEMICOLON))
        cond = parse_expression(p);
    expect(p, TOK_SEMICOLON, "';' after for condition");

    skip_newlines(p);
    Expr *post = NULL;
    if (!check(p, TOK_LBRACE))
        post = parse_expression(p);

    StmtList body = parse_brace_block(p, "for");

    Stmt *s = new_stmt(p, STMT_FOR, start);
    s->as.fors.init = init_stmt;
    s->as.fors.cond = cond;
    s->as.fors.post = post;
    s->as.fors.body = body;
    return s;
}

static Stmt *parse_return(Parser *p) {
    Token start = expect(p, TOK_RETURN, "'return'");
    Stmt *s = new_stmt(p, STMT_RETURN, start);

    TokenKind kind = peek(p).kind;
    bool has_value = kind != TOK_NEWLINE && kind != TOK_SEMICOLON &&
                     kind != TOK_RBRACE && kind != TOK_EOF;

    if (has_value)
        s->as.ret = parse_expression(p);

    end_statement(p);
    return s;
}

static Stmt *parse_statement(Parser *p) {
    Token t = peek(p);

    if (t.kind == TOK_VAR)
        return parse_var_decl(p, true);

    if (t.kind == TOK_IDENT && peek_n(p, 1).kind == TOK_COLONEQ)
        return parse_short_decl(p, true);

    switch (t.kind) {
        case TOK_IF:
            return parse_if(p);
        case TOK_FOR:
            return parse_for(p);
        case TOK_RETURN:
            return parse_return(p);
        case TOK_BREAK: {
            advance(p);
            Stmt *s = new_stmt(p, STMT_BREAK, t);
            end_statement(p);
            return s;
        }
        case TOK_CONTINUE: {
            advance(p);
            Stmt *s = new_stmt(p, STMT_CONTINUE, t);
            end_statement(p);
            return s;
        }
        case TOK_LBRACE: {
            StmtList body = parse_brace_block(p, "block");
            Stmt *s = new_stmt(p, STMT_BLOCK, t);
            s->as.block = body;
            return s;
        }
        case TOK_DIRECTIVE: {
            advance(p);
            Stmt *s = new_stmt(p, STMT_DIRECTIVE, t);
            s->as.directive = arena_strndup(p->arena, t.start, t.len);
            return s;
        }
        case TOK_FUNC:
        case TOK_TYPE:
        case TOK_IMPORT:
        case TOK_PACKAGE:
            parser_error(p, t.line, t.column,
                         "declarations are only allowed at top level");
        default: {
            Expr *expr = parse_expression(p);
            Stmt *s = new_stmt(p, STMT_EXPR, t);
            s->as.expr = expr;
            end_statement(p);
            return s;
        }
    }
}

static Decl *parse_struct_decl(Parser *p, Token start, char *name) {
    expect(p, TOK_STRUCT, "'struct'");
    Decl *d = new_decl(p, DECL_STRUCT, start);
    d->as.structure.name = name;

    if (!check(p, TOK_LBRACE)) {
        d->as.structure.is_forward = true;
        end_statement(p);
        return d;
    }

    advance(p); /* { */
    for (;;) {
        while (check(p, TOK_NEWLINE) || check(p, TOK_SEMICOLON) ||
               check(p, TOK_COMMA))
            advance(p);

        if (check(p, TOK_RBRACE)) {
            advance(p);
            break;
        }
        if (check(p, TOK_EOF))
            parser_error(p, peek(p).line, peek(p).column,
                         "unterminated struct block; expected '}'");

        Token field_name = expect(p, TOK_IDENT, "field name");
        Token *names = NULL;
        size_t name_count = 0;
        size_t name_cap = 4;
        names = arena_alloc(p->arena, sizeof(*names) * name_cap);
        names[name_count++] = field_name;

        while (check(p, TOK_COMMA)) {
            advance(p);
            skip_newlines(p);
            names = arena_realloc(p->arena, names,
                                  name_cap * sizeof(*names),
                                  (name_cap * 2) * sizeof(*names));
            name_cap *= 2;
            names[name_count++] = expect(p, TOK_IDENT, "field name");
        }

        Type *type = parse_type(p);
        for (size_t i = 0; i < name_count; i++) {
            Token nm = names[i];
            field_push(p, d, (Field){
                .name = arena_strndup(p->arena, nm.start, nm.len),
                .ty = copy_type(p, type),
                .line = nm.line,
                .column = nm.column,
            });
        }

        Token after = peek(p);
        if (after.kind != TOK_NEWLINE && after.kind != TOK_SEMICOLON &&
            after.kind != TOK_COMMA && after.kind != TOK_RBRACE &&
            after.kind != TOK_EOF)
            parser_error(p, after.line, after.column,
                         "expected end of field declaration");
    }

    return d;
}

static Decl *parse_type_decl(Parser *p) {
    Token start = expect(p, TOK_TYPE, "'type'");
    Token name = expect(p, TOK_IDENT, "type name");
    char *tname = arena_strndup(p->arena, name.start, name.len);

    if (check(p, TOK_STRUCT))
        return parse_struct_decl(p, start, tname);

    match(p, TOK_ASSIGN);
    Type *type = parse_type(p);
    end_statement(p);

    Decl *d = new_decl(p, DECL_TYPE, start);
    d->as.type_alias.name = tname;
    d->as.type_alias.ty = type;
    return d;
}

static bool parse_annotations(Parser *p) {
    bool ng_off = false;
    while (check(p, TOK_AT)) {
        advance(p);
        Token name = expect(p, TOK_IDENT, "annotation name");
        if (!(name.len == 2 && memcmp(name.start, "ng", 2) == 0))
            parser_error(p, name.line, name.column,
                         "unknown annotation '%.*s'", (int)name.len, name.start);

        expect(p, TOK_LPAREN, "'('");
        Token arg = expect(p, TOK_STRING, "annotation argument string");
        expect(p, TOK_RPAREN, "')'");

        if (arg.len == 5 && memcmp(arg.start, "\"off\"", 5) == 0) {
            ng_off = true;
        } else if (arg.len == 6 && memcmp(arg.start, "\"auto\"", 6) == 0) {
            ng_off = false;
        } else {
            parser_error(p, arg.line, arg.column,
                         "@ng supports only \"off\" or \"auto\"");
        }
        skip_newlines(p);
    }
    return ng_off;
}

static Decl *parse_func_decl(Parser *p, bool ng_off) {
    Token start = expect(p, TOK_FUNC, "'func'");
    Decl *d = new_decl(p, DECL_FN, start);
    d->as.func.ng_off = ng_off;

    if (match(p, TOK_LPAREN)) {
        d->as.func.is_method = true;
        skip_newlines(p);
        Token recv_name;
        Type *recv_ty;

        if (check(p, TOK_IDENT) && peek_n(p, 1).kind != TOK_RPAREN) {
            recv_name = advance(p);
            recv_ty = parse_type(p);
        } else {
            recv_name = (Token){ TOK_IDENT, "__recv", 6, peek(p).line, peek(p).column };
            recv_ty = parse_type(p);
        }

        d->as.func.recv_name = arena_strndup(p->arena, recv_name.start, recv_name.len);
        d->as.func.recv_ty = recv_ty;
        skip_newlines(p);
        expect(p, TOK_RPAREN, "')'");
        skip_newlines(p);
    }

    Token name = expect(p, TOK_IDENT, "function name");
    d->as.func.name = arena_strndup(p->arena, name.start, name.len);

    expect(p, TOK_LPAREN, "'('");
    ParamVec params = {0};
    parse_params(p, &params);
    expect(p, TOK_RPAREN, "')'");
    d->as.func.params = params.items;
    d->as.func.param_count = params.count;
    d->as.func.param_cap = params.cap;

    skip_newlines(p);
    if (!check(p, TOK_LBRACE))
        d->as.func.ret = parse_type(p);

    skip_newlines(p);
    if (!check(p, TOK_LBRACE)) {
        Token at = peek(p);
        parser_error(p, at.line, at.column,
                     "expected '{' to start function body (prototypes are automatic)");
    }

    d->as.func.body = parse_brace_block(p, "function");
    return d;
}

static Decl *parse_decl(Parser *p) {
    Token t = peek(p);
    bool ng_off = false;

    if (t.kind == TOK_AT) {
        ng_off = parse_annotations(p);
        t = peek(p);
        if (t.kind != TOK_FUNC)
            parser_error(p, t.line, t.column,
                         "annotations are only supported on functions");
    }

    if (t.kind == TOK_FUNC)
        return parse_func_decl(p, ng_off);
    if (t.kind == TOK_TYPE)
        return parse_type_decl(p);

    parser_error(p, t.line, t.column,
                 "expected declaration (func or type)");
}

static bool tokenize(Parser *p) {
    Lexer lex;
    lexer_init(&lex, p->src);

    Token *tokens = NULL;
    size_t count = 0;
    size_t cap = 0;

    for (;;) {
        Token t = next_token(&lex);

        if (t.kind == TOK_ERROR) {
            print_error(p->filename, p->src, t.line, t.column, lex.error);
            lexer_free(&lex);
            return false;
        }

        if (count == cap) {
            size_t new_cap = cap ? cap * 2 : 256;
            tokens = arena_realloc(p->arena, tokens,
                                   cap * sizeof(*tokens),
                                   new_cap * sizeof(*tokens));
            cap = new_cap;
        }

        tokens[count++] = t;
        if (t.kind == TOK_EOF)
            break;
    }

    lexer_free(&lex);
    p->tokens = tokens;
    p->token_count = count;
    p->pos = 0;
    return true;
}

static bool has_suffix(const char *text, const char *suffix) {
    size_t text_len = strlen(text);
    size_t suffix_len = strlen(suffix);
    return text_len >= suffix_len &&
           strcmp(text + text_len - suffix_len, suffix) == 0;
}

static void import_dir_of(const char *filename, char *out, size_t out_size) {
    if (!filename || !*filename) {
        snprintf(out, out_size, ".");
        return;
    }

    const char *slash = strrchr(filename, '/');
    if (!slash) {
        snprintf(out, out_size, ".");
        return;
    }

    if (slash == filename) {
        snprintf(out, out_size, "/");
        return;
    }

    size_t len = (size_t)(slash - filename);
    if (len >= out_size)
        len = out_size - 1;
    memcpy(out, filename, len);
    out[len] = '\0';
}

static bool join_import_path(const char *dir, const char *name,
                             char *out, size_t out_size) {
    if (dir && *dir && strcmp(dir, ".") != 0) {
        char full[4096];
        if (snprintf(full, sizeof(full), "%s/%s", dir, name) >= (int)sizeof(full))
            return false;
        if (file_Exists(full)) {
            snprintf(out, out_size, "%s", full);
            return true;
        }
        return false;
    }

    if (file_Exists(name)) {
        snprintf(out, out_size, "%s", name);
        return true;
    }
    return false;
}

static bool try_import_candidate(const char *dir, const char *name,
                                 char *out, size_t out_size) {
    if (join_import_path(dir, name, out, out_size))
        return true;

    if (!has_suffix(name, ".zime")) {
        char with_ext[4096];
        if (snprintf(with_ext, sizeof(with_ext), "%s.zime", name) < (int)sizeof(with_ext))
            return join_import_path(dir, with_ext, out, out_size);
    }
    return false;
}

static bool resolve_import_path(const char *importer, const char *name,
                                char *out, size_t out_size) {
    if (name[0] == '/')
        return try_import_candidate("", name, out, out_size);

    char dir[4096];
    import_dir_of(importer, dir, sizeof(dir));
    if (try_import_candidate(dir, name, out, out_size))
        return true;

    if (strcmp(dir, ".") != 0 && try_import_candidate(".", name, out, out_size))
        return true;

    char home[4096];
    if (zime_home(home, sizeof(home)) == 0 &&
        try_import_candidate(home, name, out, out_size))
        return true;

    return false;
}

static char *canonical_import_path(const char *path) {
    char resolved[4096];
    if (realpath(path, resolved)) {
        size_t len = strlen(resolved);
        char *copy = malloc(len + 1);
        if (copy)
            memcpy(copy, resolved, len + 1);
        return copy;
    }

    size_t len = strlen(path);
    char *copy = malloc(len + 1);
    if (copy)
        memcpy(copy, path, len + 1);
    return copy;
}

static bool import_mark(ImportState *state, const char *path) {
    for (size_t i = 0; i < state->count; i++) {
        if (strcmp(state->paths[i], path) == 0)
            return false;
    }

    if (state->count == state->cap) {
        size_t cap = state->cap ? state->cap * 2 : 16;
        char **next = realloc(state->paths, cap * sizeof(*next));
        if (!next)
            return false;
        state->paths = next;
        state->cap = cap;
    }

    size_t len = strlen(path);
    char *copy = malloc(len + 1);
    if (!copy)
        return false;
    memcpy(copy, path, len + 1);
    state->paths[state->count++] = copy;
    return true;
}

static void import_state_free(ImportState *state) {
    for (size_t i = 0; i < state->count; i++)
        free(state->paths[i]);
    free(state->paths);
}

static Program *parse_program_impl(const char *src, const char *filename,
                                   Arena *arena, ImportState *imports,
                                   int depth);

static void expand_import(Parser *p, Decl *decl, Program *program) {
    const char *name = decl->as.import_path;
    char resolved[4096];
    if (!resolve_import_path(p->filename, name, resolved, sizeof(resolved))) {
        parser_error(p, decl->line, decl->column,
                     "cannot find imported file: %s", name);
    }

    if (p->import_depth >= 64)
        parser_error(p, decl->line, decl->column,
                     "import nesting is too deep");

    char *canonical = canonical_import_path(resolved);
    if (!canonical || !import_mark(p->imports, canonical)) {
        free(canonical);
        return;
    }
    free(canonical);

    char *src = read_File(resolved);
    if (!src) {
        parser_error(p, decl->line, decl->column,
                     "cannot read imported file '%s': %s",
                     resolved, flib_LastError());
    }

    Program *imported = parse_program_impl(src, resolved, p->arena,
                                           p->imports, p->import_depth + 1);
    free(src);
    if (!imported)
        longjmp(p->on_error, 1);

    for (size_t i = 0; i < imported->decls.count; i++)
        decl_list_push(p, &program->decls, imported->decls.items[i]);
}

static Decl *parse_import_spec(Parser *p) {
    Token start = peek(p);
    bool c_header = false;

    if (check(p, TOK_IDENT) && peek_n(p, 1).kind == TOK_STRING) {
        Token alias = advance(p);
        c_header = token_is_word(alias, "c");
    } else if (check(p, TOK_DOT) && peek_n(p, 1).kind == TOK_STRING) {
        advance(p); /* dot import alias; flat namespace keeps it simple */
    }

    Token path = expect(p, TOK_STRING, "import path string");
    if (path.len < 2 || path.start[0] != '"' ||
        path.start[path.len - 1] != '"')
        parser_error(p, path.line, path.column, "invalid import path");

    Decl *d;
    if (c_header) {
        d = new_decl(p, DECL_CIMPORT, start);
        d->as.cimport_path = arena_strndup(p->arena, path.start + 1, path.len - 2);
    } else {
        d = new_decl(p, DECL_IMPORT, start);
        d->as.import_path = arena_strndup(p->arena, path.start + 1, path.len - 2);
    }
    return d;
}

static void parse_import_decl(Parser *p, Program *program) {
    Token start = expect(p, TOK_IMPORT, "'import'");
    (void)start;

    if (match(p, TOK_LPAREN)) {
        for (;;) {
            skip_separators(p);
            if (match(p, TOK_RPAREN))
                break;
            if (check(p, TOK_EOF))
                parser_error(p, peek(p).line, peek(p).column,
                             "unterminated import block; expected ')'");
            Decl *d = parse_import_spec(p);
            if (d->kind == DECL_IMPORT)
                expand_import(p, d, program);
            else
                decl_list_push(p, &program->decls, d);

            if (match(p, TOK_SEMICOLON))
                continue;
            if (match(p, TOK_NEWLINE))
                continue;
            if (check(p, TOK_RPAREN))
                continue;
            parser_error(p, peek(p).line, peek(p).column,
                         "expected newline, ';' or ')' after import");
        }
    } else {
        Decl *d = parse_import_spec(p);
        end_statement(p);
        if (d->kind == DECL_IMPORT)
            expand_import(p, d, program);
        else
            decl_list_push(p, &program->decls, d);
    }
}

static Program *parse_program_impl(const char *src, const char *filename,
                                   Arena *arena, ImportState *imports,
                                   int depth) {
    Parser p = {
        .arena = arena,
        .src = src,
        .filename = filename,
        .imports = imports,
        .import_depth = depth,
    };

    if (!tokenize(&p))
        return NULL;

    if (setjmp(p.on_error))
        return NULL;

    Program *program = arena_alloc(arena, sizeof(*program));
    memset(program, 0, sizeof(*program));

    bool seen_decl = false;
    bool seen_package = false;
    for (;;) {
        skip_separators(&p);
        if (check(&p, TOK_EOF))
            break;

        Token t = peek(&p);
        if (t.kind == TOK_PACKAGE) {
            if (seen_decl || seen_package)
                parser_error(&p, t.line, t.column,
                             "package declaration must appear once at the top");
            seen_package = true;
            advance(&p);
            expect(&p, TOK_IDENT, "package name");
            end_statement(&p);
            continue;
        }
        if (t.kind == TOK_IMPORT) {
            parse_import_decl(&p, program);
            seen_decl = true;
            continue;
        }
        if (t.kind == TOK_DIRECTIVE) {
            advance(&p);
            Decl *directive = new_decl(&p, DECL_DIRECTIVE, t);
            directive->as.directive = arena_strndup(p.arena, t.start, t.len);
            decl_list_push(&p, &program->decls, directive);
            seen_decl = true;
            continue;
        }

        Decl *decl = parse_decl(&p);
        decl_list_push(&p, &program->decls, decl);
        seen_decl = true;
    }

    return program;
}

Program *parse_program(const char *src, const char *filename, Arena *arena) {
    ImportState imports = {0};

    if (filename && strcmp(filename, "stdin.zime") != 0 &&
        file_Exists(filename)) {
        char *canonical = canonical_import_path(filename);
        if (canonical)
            import_mark(&imports, canonical);
        free(canonical);
    }

    Program *program = parse_program_impl(src, filename, arena, &imports, 0);
    import_state_free(&imports);
    return program;
}
