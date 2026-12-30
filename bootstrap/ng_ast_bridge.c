#include "ng_ast_bridge.h"

#include "ast.h"
#include "parser.h"

#include <stdio.h>
#include <stdlib.h>

static void write_expr(FILE *out, const Expr *expr);
static void write_stmt(FILE *out, const Stmt *stmt);
static void write_stmt_list(FILE *out, const StmtList *list);

static void write_expr(FILE *out, const Expr *expr) {
    if (!expr) {
        fputs(" (nil)", out);
        return;
    }
    switch (expr->kind) {
        case EXPR_IDENT:
            fprintf(out, " (id %s)", expr->as.ident);
            break;
        case EXPR_NUMBER:
        case EXPR_STRING:
        case EXPR_CHAR:
            fputs(" (lit)", out);
            break;
        case EXPR_TRUE:
        case EXPR_FALSE:
            fputs(" (lit)", out);
            break;
        case EXPR_NIL:
            fputs(" (nil)", out);
            break;
        case EXPR_UNARY:
            if (expr->as.unary.op == OP_ADDR)
                fputs(" (addr", out);
            else
                fputs(" (unary", out);
            write_expr(out, expr->as.unary.operand);
            fputc(')', out);
            break;
        case EXPR_BINARY:
            fputs(" (binary", out);
            write_expr(out, expr->as.binary.left);
            write_expr(out, expr->as.binary.right);
            fputc(')', out);
            break;
        case EXPR_ASSIGN:
            if (expr->as.assign.op == OP_ASSIGN)
                fputs(" (assign", out);
            else
                fputs(" (assignop", out);
            write_expr(out, expr->as.assign.target);
            write_expr(out, expr->as.assign.value);
            fputc(')', out);
            break;
        case EXPR_COND:
            fputs(" (cond", out);
            write_expr(out, expr->as.cond.cond);
            write_expr(out, expr->as.cond.then_expr);
            write_expr(out, expr->as.cond.else_expr);
            fputc(')', out);
            break;
        case EXPR_CALL:
            fprintf(out, " (call %d %d", expr->line, expr->column);
            write_expr(out, expr->as.call.callee);
            for (size_t i = 0; i < expr->as.call.args.count; i++)
                write_expr(out, expr->as.call.args.items[i]);
            fputc(')', out);
            break;
        case EXPR_INDEX:
            fputs(" (index", out);
            write_expr(out, expr->as.index.object);
            write_expr(out, expr->as.index.index);
            fputc(')', out);
            break;
        case EXPR_MEMBER:
            fputs(" (member", out);
            write_expr(out, expr->as.member.object);
            fputc(')', out);
            break;
        case EXPR_CAST:
            fputs(" (cast", out);
            write_expr(out, expr->as.cast.value);
            fputc(')', out);
            break;
        case EXPR_POSTFIX:
            fputs(" (postfix", out);
            write_expr(out, expr->as.postfix.operand);
            fputc(')', out);
            break;
        case EXPR_PAREN:
            fputs(" (paren", out);
            write_expr(out, expr->as.paren);
            fputc(')', out);
            break;
        case EXPR_LAMBDA:
            fputs(" (lambda", out);
            write_stmt_list(out, &expr->as.lambda.body);
            fputc(')', out);
            break;
        default:
            fputs(" (lit)", out);
            break;
    }
}

static void write_stmt_list(FILE *out, const StmtList *list) {
    if (!list)
        return;
    for (size_t i = 0; i < list->count; i++)
        write_stmt(out, list->items[i]);
}

static void write_stmt(FILE *out, const Stmt *stmt) {
    if (!stmt) {
        fputs(" (nop)", out);
        return;
    }
    switch (stmt->kind) {
        case STMT_BLOCK:
            fputs(" (block", out);
            write_stmt_list(out, &stmt->as.block);
            fputc(')', out);
            break;
        case STMT_LOCAL:
            fprintf(out, " (local %s", stmt->as.loc.name);
            if (stmt->as.loc.init)
                write_expr(out, stmt->as.loc.init);
            else
                fputs(" (nil)", out);
            fputc(')', out);
            break;
        case STMT_EXPR:
            fputs(" (expr", out);
            write_expr(out, stmt->as.expr);
            fputc(')', out);
            break;
        case STMT_IF:
            fputs(" (if", out);
            for (size_t i = 0; i < stmt->as.ifs.count; i++) {
                IfBranch *branch = &stmt->as.ifs.branches[i];
                fputs(" (branch", out);
                write_expr(out, branch->cond);
                write_stmt_list(out, &branch->body);
                fputc(')', out);
            }
            if (stmt->as.ifs.has_else) {
                fputs(" (else", out);
                write_stmt_list(out, &stmt->as.ifs.else_body);
                fputc(')', out);
            }
            fputc(')', out);
            break;
        case STMT_WHILE:
            fputs(" (while", out);
            write_expr(out, stmt->as.whiles.cond);
            write_stmt_list(out, &stmt->as.whiles.body);
            fputc(')', out);
            break;
        case STMT_FOR:
            fputs(" (for", out);
            if (stmt->as.fors.init)
                write_stmt(out, stmt->as.fors.init);
            else
                fputs(" (nil)", out);
            write_expr(out, stmt->as.fors.cond);
            write_expr(out, stmt->as.fors.post);
            write_stmt_list(out, &stmt->as.fors.body);
            fputc(')', out);
            break;
        case STMT_RETURN:
            fputs(" (return", out);
            if (stmt->as.ret)
                write_expr(out, stmt->as.ret);
            fputc(')', out);
            break;
        case STMT_BREAK:
            fputs(" (break)", out);
            break;
        case STMT_CONTINUE:
            fputs(" (continue)", out);
            break;
        case STMT_DIRECTIVE:
        default:
            fputs(" (nop)", out);
            break;
    }
}

int ng_write_ast_file(const char *src, const char *filename, const char *out_path) {
    if (!src || !out_path)
        return -1;
    Arena arena;
    arena_init(&arena);
    Program *program = parse_program(src, filename ? filename : "<input>", &arena);
    if (!program) {
        arena_free(&arena);
        return -1;
    }

    FILE *out = fopen(out_path, "w");
    if (!out) {
        arena_free(&arena);
        return -1;
    }

    fputs("(program", out);
    for (size_t i = 0; i < program->decls.count; i++) {
        Decl *decl = program->decls.items[i];
        if (decl->kind != DECL_FN || decl->as.func.is_prototype)
            continue;
        fprintf(out, " (fn %s %d", decl->as.func.name, decl->as.func.ng_off ? 1 : 0);
        write_stmt_list(out, &decl->as.func.body);
        fputc(')', out);
    }
    fputs(")\n", out);

    bool ok = ferror(out) == 0;
    if (fclose(out) != 0)
        ok = false;
    arena_free(&arena);
    return ok ? 0 : -1;
}
