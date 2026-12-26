#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef enum {
    TOK_EOF = 0,
    TOK_ERROR,
    TOK_NEWLINE,
    TOK_IDENT,
    TOK_INT,
    TOK_FLOAT,
    TOK_STRING,
    TOK_CHAR,
    TOK_DIRECTIVE,
    TOK_AT,

    TOK_COLON,
    TOK_SEMICOLON,
    TOK_COMMA,
    TOK_DOT,
    TOK_QUESTION,
    TOK_LBRACKET,
    TOK_RBRACKET,
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_LBRACE,
    TOK_RBRACE,

    TOK_ASSIGN,
    TOK_EQ,
    TOK_NE,
    TOK_LT,
    TOK_GT,
    TOK_LE,
    TOK_GE,
    TOK_SHL,
    TOK_SHR,
    TOK_PLUS,
    TOK_MINUS,
    TOK_STAR,
    TOK_SLASH,
    TOK_PERCENT,
    TOK_AMP,
    TOK_PIPE,
    TOK_CARET,
    TOK_TILDE,
    TOK_BANG,
    TOK_ANDAND,
    TOK_OROR,
    TOK_INCR,
    TOK_DECR,
    TOK_ARROW,
    TOK_PLUS_ASSIGN,
    TOK_MINUS_ASSIGN,
    TOK_STAR_ASSIGN,
    TOK_SLASH_ASSIGN,
    TOK_PERCENT_ASSIGN,
    TOK_AMP_ASSIGN,
    TOK_PIPE_ASSIGN,
    TOK_CARET_ASSIGN,
    TOK_SHL_ASSIGN,
    TOK_SHR_ASSIGN,

    TOK_LOCAL,
    TOK_FN,
    TOK_IF,
    TOK_THEN,
    TOK_ELSE,
    TOK_ELSEIF,
    TOK_WHILE,
    TOK_DO,
    TOK_FOR,
    TOK_TO,
    TOK_UNTIL,
    TOK_STEP,
    TOK_RETURN,
    TOK_BREAK,
    TOK_CONTINUE,
    TOK_END,
    TOK_CIMPORT,
    TOK_IMPORT,
    TOK_STRUCT,
    TOK_TYPE,
    TOK_DECLARE,
    TOK_AND,
    TOK_OR,
    TOK_NOT,
    TOK_NIL,
    TOK_TRUE,
    TOK_FALSE,
} TokenKind;

typedef struct {
    TokenKind kind;
    const char *start;
    size_t len;
    int line;
    int column;
} Token;

typedef struct {
    void *impl;
    const char *src;
    size_t pos;
    int line;
    int column;
    char error[256];
    bool has_error;
} Lexer;

void lexer_init(Lexer *l, const char *src);
void lexer_free(Lexer *l);
Token next_token(Lexer *l);
