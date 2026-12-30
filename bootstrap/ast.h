#pragma once

#include <stdbool.h>
#include <stddef.h>


typedef struct ArenaChunk ArenaChunk;

typedef struct {
    ArenaChunk *head;
} Arena;

void arena_init(Arena *a);
void arena_free(Arena *a);
void *arena_alloc(Arena *a, size_t size);
void *arena_realloc(Arena *a, void *old, size_t old_size, size_t new_size);
char *arena_strndup(Arena *a, const char *s, size_t n);
char *arena_strdup(Arena *a, const char *s);


typedef struct Expr Expr;
typedef struct Stmt Stmt;
typedef struct Type Type;

typedef enum {
    EXPR_IDENT,
    EXPR_NUMBER,
    EXPR_STRING,
    EXPR_CHAR,
    EXPR_TRUE,
    EXPR_FALSE,
    EXPR_NIL,
    EXPR_UNARY,
    EXPR_BINARY,
    EXPR_ASSIGN,
    EXPR_COND,
    EXPR_CALL,
    EXPR_INDEX,
    EXPR_MEMBER,
    EXPR_CAST,
    EXPR_POSTFIX,
    EXPR_PAREN,
    EXPR_LAMBDA,
} ExprKind;

typedef enum {
    OP_NONE = 0,

    OP_OR,
    OP_AND,
    OP_BITOR,
    OP_BITXOR,
    OP_BITAND,
    OP_EQ,
    OP_NE,
    OP_LT,
    OP_GT,
    OP_LE,
    OP_GE,
    OP_SHL,
    OP_SHR,
    OP_ADD,
    OP_SUB,
    OP_MUL,
    OP_DIV,
    OP_MOD,

    OP_NOT,
    OP_NEG,
    OP_POS,
    OP_BITNOT,
    OP_ADDR,
    OP_DEREF,
    OP_PREINC,
    OP_PREDEC,
    OP_POSTINC,
    OP_POSTDEC,

    OP_ASSIGN,
    OP_ADD_ASSIGN,
    OP_SUB_ASSIGN,
    OP_MUL_ASSIGN,
    OP_DIV_ASSIGN,
    OP_MOD_ASSIGN,
    OP_AND_ASSIGN,
    OP_OR_ASSIGN,
    OP_XOR_ASSIGN,
    OP_SHL_ASSIGN,
    OP_SHR_ASSIGN,
} Op;

typedef struct {
    Expr **items;
    size_t count;
    size_t cap;
} ExprList;

typedef struct {
    Stmt **items;
    size_t count;
    size_t cap;
} StmtList;

typedef struct {
    char *name;
    Type *ty;
    int line;
    int column;
} Param;

struct Type {
    char *name;
    int pointers;
    ExprList dims;
    int line;
    int column;
};

struct Expr {
    ExprKind kind;
    int line;
    int column;

    union {
        char *ident;
        char *literal;
        struct { Op op; Expr *operand; } unary;
        struct { Op op; Expr *left; Expr *right; } binary;
        struct { Op op; Expr *target; Expr *value; } assign;
        struct { Expr *cond; Expr *then_expr; Expr *else_expr; } cond;
        struct { Expr *callee; ExprList args; } call;
        struct { Expr *object; Expr *index; } index;
        struct { Expr *object; char *field; bool arrow; } member;
        struct { Type *ty; Expr *value; } cast;
        struct { Op op; Expr *operand; } postfix;
        Expr *paren;
        struct {
            Param *params;
            size_t param_count;
            size_t param_cap;
            Type *ret;
            StmtList body;
        } lambda;
    } as;
};

typedef struct {
    char *name;
    Type *ty;
    int line;
    int column;
} Field;

typedef struct {
    Expr *cond;
    StmtList body;
} IfBranch;

typedef enum {
    STMT_BLOCK,
    STMT_LOCAL,
    STMT_EXPR,
    STMT_IF,
    STMT_WHILE,
    STMT_FOR,
    STMT_RETURN,
    STMT_BREAK,
    STMT_CONTINUE,
    STMT_DIRECTIVE,
} StmtKind;

struct Stmt {
    StmtKind kind;
    int line;
    int column;

    union {
        StmtList block;
        struct { char *name; Type *ty; Expr *init; } loc;
        Expr *expr;
        struct {
            IfBranch *branches;
            size_t count;
            size_t cap;
            bool has_else;
            StmtList else_body;
        } ifs;
        struct { Expr *cond; StmtList body; } whiles;
        struct {
            Stmt *init;
            Expr *cond;
            Expr *post;
            StmtList body;
        } fors;
        Expr *ret;
        char *directive;
    } as;
};

typedef enum {
    DECL_FN,
    DECL_STRUCT,
    DECL_TYPE,
    DECL_CIMPORT,
    DECL_IMPORT,
    DECL_DIRECTIVE,
} DeclKind;

typedef struct {
    DeclKind kind;
    int line;
    int column;

    union {
        struct {
            char *name;
            Param *params;
            size_t param_count;
            size_t param_cap;
            Type *ret;
            StmtList body;
            bool is_prototype;
            bool ng_off;
            bool is_method;
            char *recv_name;
            Type *recv_ty;
        } func;
        struct {
            char *name;
            Field *fields;
            size_t field_count;
            size_t field_cap;
            bool is_forward;
        } structure;
        struct { char *name; Type *ty; } type_alias;
        char *cimport_path;
        char *import_path;
        char *directive;
    } as;
} Decl;

typedef struct {
    Decl **items;
    size_t count;
    size_t cap;
} DeclList;

typedef struct {
    DeclList decls;
} Program;
