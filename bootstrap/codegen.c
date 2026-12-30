#include "codegen.h"
#include "ast.h"
#include "ng_plan.h"
#include "parser.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_STRUCTS 256
#define MAX_BINDINGS 1024
#define MAX_LAMBDAS 256
#define MAX_EMITTED_HELPERS 256

enum {
    PREC_ASSIGN  = 1,
    PREC_COND    = 2,
    PREC_OR      = 3,
    PREC_AND     = 4,
    PREC_BITOR   = 5,
    PREC_BITXOR  = 6,
    PREC_BITAND  = 7,
    PREC_EQ      = 8,
    PREC_REL     = 9,
    PREC_SHIFT   = 10,
    PREC_ADD     = 11,
    PREC_MUL     = 12,
    PREC_UNARY   = 13,
    PREC_POSTFIX = 14,
    PREC_PRIMARY = 15,
};

typedef struct {
    const char *name;
    int pointers;
    int dims;
} CgType;

typedef struct {
    const char *name;
    CgType ty;
} CgBinding;

typedef struct {
    FILE *out;
    int indent;
    bool line_start;
    const char *filename;
    Program *program;

    const char *struct_names[MAX_STRUCTS];
    int struct_count;

    CgBinding bindings[MAX_BINDINGS];
    int binding_count;

    Expr *lambdas[MAX_LAMBDAS];
    char *lambda_names[MAX_LAMBDAS];
    int lambda_count;

    bool ng_enabled;
    bool ng_strict;
    bool failed;
    NgFnPlan *ng_plan;
    NgPlanSet *ng_plans;
    char emitted_helpers[MAX_EMITTED_HELPERS][256];
    int helper_count;
} Gen;

static void gen_expr(Gen *g, Expr *e);

static void indent_if_needed(Gen *g) {
    if (!g->line_start)
        return;
    for (int i = 0; i < g->indent; i++)
        fputs("    ", g->out);
    g->line_start = false;
}

static void emit(Gen *g, const char *fmt, ...) {
    indent_if_needed(g);
    va_list args;
    va_start(args, fmt);
    vfprintf(g->out, fmt, args);
    va_end(args);
}

static void newline(Gen *g) {
    fputc('\n', g->out);
    g->line_start = true;
}

static void blank_line(Gen *g) {
    if (!g->line_start)
        newline(g);
    newline(g);
}

static void emit_ng_helper(Gen *g, const char *free_fn) {
    if (!free_fn || !*free_fn)
        return;
    for (int i = 0; i < g->helper_count; i++) {
        if (strcmp(g->emitted_helpers[i], free_fn) == 0)
            return;
    }
    if (strlen(free_fn) >= sizeof(g->emitted_helpers[0]))
        return;
    if (g->helper_count >= MAX_EMITTED_HELPERS)
        return;
    snprintf(g->emitted_helpers[g->helper_count],
             sizeof(g->emitted_helpers[0]), "%s", free_fn);
    g->helper_count++;

    emit(g, "static inline void _ng_%s(void *slot_ptr) {", free_fn);
    newline(g);
    g->indent++;
    emit(g, "void *value = nullptr;");
    newline(g);
    emit(g, "__builtin_memcpy(&value, slot_ptr, sizeof(value));");
    newline(g);
    emit(g, "if (value != nullptr) {");
    newline(g);
    g->indent++;
    emit(g, "%s(value);", free_fn);
    newline(g);
    g->indent--;
    emit(g, "}");
    newline(g);
    g->indent--;
    emit(g, "}");
    blank_line(g);
}

static const char *binary_text(Op op) {
    switch (op) {
        case OP_OR:     return " || ";
        case OP_AND:    return " && ";
        case OP_BITOR:  return " | ";
        case OP_BITXOR: return " ^ ";
        case OP_BITAND: return " & ";
        case OP_EQ:     return " == ";
        case OP_NE:     return " != ";
        case OP_LT:     return " < ";
        case OP_GT:     return " > ";
        case OP_LE:     return " <= ";
        case OP_GE:     return " >= ";
        case OP_SHL:    return " << ";
        case OP_SHR:    return " >> ";
        case OP_ADD:    return " + ";
        case OP_SUB:    return " - ";
        case OP_MUL:    return " * ";
        case OP_DIV:    return " / ";
        case OP_MOD:    return " % ";
        default:        return " ? ";
    }
}

static const char *unary_text(Op op) {
    switch (op) {
        case OP_NOT:    return "!";
        case OP_NEG:    return "-";
        case OP_POS:    return "+";
        case OP_BITNOT: return "~";
        case OP_ADDR:   return "&";
        case OP_DEREF:  return "*";
        case OP_PREINC: return "++";
        case OP_PREDEC: return "--";
        default:        return "";
    }
}

static const char *assign_text(Op op) {
    switch (op) {
        case OP_ASSIGN:       return " = ";
        case OP_ADD_ASSIGN:   return " += ";
        case OP_SUB_ASSIGN:   return " -= ";
        case OP_MUL_ASSIGN:   return " *= ";
        case OP_DIV_ASSIGN:   return " /= ";
        case OP_MOD_ASSIGN:   return " %= ";
        case OP_AND_ASSIGN:   return " &= ";
        case OP_OR_ASSIGN:    return " |= ";
        case OP_XOR_ASSIGN:   return " ^= ";
        case OP_SHL_ASSIGN:   return " <<= ";
        case OP_SHR_ASSIGN:   return " >>= ";
        default:              return " = ";
    }
}

static int binary_precedence(Op op) {
    switch (op) {
        case OP_OR:     return PREC_OR;
        case OP_AND:    return PREC_AND;
        case OP_BITOR:  return PREC_BITOR;
        case OP_BITXOR: return PREC_BITXOR;
        case OP_BITAND: return PREC_BITAND;
        case OP_EQ:
        case OP_NE:     return PREC_EQ;
        case OP_LT:
        case OP_GT:
        case OP_LE:
        case OP_GE:     return PREC_REL;
        case OP_SHL:
        case OP_SHR:    return PREC_SHIFT;
        case OP_ADD:
        case OP_SUB:    return PREC_ADD;
        case OP_MUL:
        case OP_DIV:
        case OP_MOD:    return PREC_MUL;
        default:        return PREC_PRIMARY;
    }
}

static int expr_precedence(const Expr *e) {
    switch (e->kind) {
        case EXPR_ASSIGN:  return PREC_ASSIGN;
        case EXPR_BINARY:  return binary_precedence(e->as.binary.op);
        case EXPR_UNARY:
        case EXPR_CAST:    return PREC_UNARY;
        case EXPR_POSTFIX:
        case EXPR_CALL:
        case EXPR_INDEX:
        case EXPR_MEMBER:  return PREC_POSTFIX;
        default:           return PREC_PRIMARY;
    }
}

static CgType cg_type(const Type *t) {
    CgType out = { t ? t->name : "void", t ? t->pointers : 0,
                   t ? (int)t->dims.count : 0 };
    return out;
}

static void bind_push(Gen *g, const char *name, CgType ty) {
    if (!name || g->binding_count >= MAX_BINDINGS)
        return;
    g->bindings[g->binding_count].name = name;
    g->bindings[g->binding_count].ty = ty;
    g->binding_count++;
}

static bool bind_lookup(Gen *g, const char *name, CgType *out) {
    for (int i = g->binding_count - 1; i >= 0; i--) {
        if (strcmp(g->bindings[i].name, name) == 0) {
            if (out)
                *out = g->bindings[i].ty;
            return true;
        }
    }
    return false;
}

static Decl *find_struct(Gen *g, const char *name) {
    if (!g->program || !name)
        return NULL;
    for (size_t i = 0; i < g->program->decls.count; i++) {
        Decl *d = g->program->decls.items[i];
        if (d->kind == DECL_STRUCT && !d->as.structure.is_forward &&
            strcmp(d->as.structure.name, name) == 0)
            return d;
    }
    return NULL;
}

static Field *find_field(Gen *g, const char *type_name, const char *field) {
    Decl *d = find_struct(g, type_name);
    if (!d)
        return NULL;
    for (size_t i = 0; i < d->as.structure.field_count; i++) {
        if (strcmp(d->as.structure.fields[i].name, field) == 0)
            return &d->as.structure.fields[i];
    }
    return NULL;
}

static Decl *find_function(Gen *g, const char *name) {
    if (!g->program || !name)
        return NULL;
    for (size_t i = 0; i < g->program->decls.count; i++) {
        Decl *d = g->program->decls.items[i];
        if (d->kind == DECL_FN && !d->as.func.is_method &&
            strcmp(d->as.func.name, name) == 0)
            return d;
    }
    return NULL;
}

static Decl *find_method(Gen *g, CgType obj, const char *method) {
    if (!g->program || !obj.name || !method || obj.dims != 0 || obj.pointers > 1)
        return NULL;
    for (size_t i = 0; i < g->program->decls.count; i++) {
        Decl *d = g->program->decls.items[i];
        if (d->kind == DECL_FN && d->as.func.is_method &&
            strcmp(d->as.func.name, method) == 0 &&
            d->as.func.recv_ty && d->as.func.recv_ty->name &&
            strcmp(d->as.func.recv_ty->name, obj.name) == 0)
            return d;
    }
    return NULL;
}

static bool infer_expr(Gen *g, Expr *e, CgType *out) {
    if (!e)
        return false;
    switch (e->kind) {
        case EXPR_IDENT:
            return bind_lookup(g, e->as.ident, out);
        case EXPR_NUMBER: {
            bool flt = false;
            for (const char *p = e->as.literal; *p; p++) {
                if (*p == '.' || *p == 'e' || *p == 'E' || *p == 'f' || *p == 'F') {
                    flt = true;
                    break;
                }
            }
            *out = (CgType){ flt ? "f64" : "i32", 0, 0 };
            return true;
        }
        case EXPR_STRING:
            *out = (CgType){ "str", 0, 0 };
            return true;
        case EXPR_CHAR:
            *out = (CgType){ "char", 0, 0 };
            return true;
        case EXPR_TRUE:
        case EXPR_FALSE:
            *out = (CgType){ "bool", 0, 0 };
            return true;
        case EXPR_NIL:
            return false;
        case EXPR_PAREN:
            return infer_expr(g, e->as.paren, out);
        case EXPR_CAST:
            *out = cg_type(e->as.cast.ty);
            return true;
        case EXPR_UNARY: {
            CgType inner;
            Op op = e->as.unary.op;
            if (op == OP_NOT) {
                *out = (CgType){ "bool", 0, 0 };
                return true;
            }
            if (!infer_expr(g, e->as.unary.operand, &inner))
                return false;
            if (op == OP_ADDR) {
                inner.pointers++;
                *out = inner;
                return true;
            }
            if (op == OP_DEREF) {
                if (inner.dims > 0)
                    inner.dims--;
                else if (inner.pointers > 0)
                    inner.pointers--;
                *out = inner;
                return true;
            }
            *out = inner;
            return true;
        }
        case EXPR_POSTFIX:
            return infer_expr(g, e->as.postfix.operand, out);
        case EXPR_BINARY: {
            Op op = e->as.binary.op;
            if (op == OP_EQ || op == OP_NE || op == OP_LT || op == OP_GT ||
                op == OP_LE || op == OP_GE || op == OP_AND || op == OP_OR) {
                *out = (CgType){ "bool", 0, 0 };
                return true;
            }
            return infer_expr(g, e->as.binary.left, out) ||
                   infer_expr(g, e->as.binary.right, out);
        }
        case EXPR_ASSIGN:
            return infer_expr(g, e->as.assign.value, out) ||
                   infer_expr(g, e->as.assign.target, out);
        case EXPR_INDEX: {
            CgType obj;
            if (!infer_expr(g, e->as.index.object, &obj))
                return false;
            if (strcmp(obj.name, "str") == 0 && obj.pointers == 0 && obj.dims == 0) {
                *out = (CgType){ "char", 0, 0 };
                return true;
            }
            if (obj.dims > 0)
                obj.dims--;
            else if (obj.pointers > 0)
                obj.pointers--;
            *out = obj;
            return true;
        }
        case EXPR_MEMBER: {
            CgType obj;
            if (!infer_expr(g, e->as.member.object, &obj))
                return false;
            if (obj.dims != 0 || obj.pointers > 1)
                return false;
            Field *f = find_field(g, obj.name, e->as.member.field);
            if (!f)
                return false;
            *out = cg_type(f->ty);
            return true;
        }
        case EXPR_CALL: {
            Expr *callee = e->as.call.callee;
            if (callee->kind == EXPR_IDENT) {
                Decl *fn = find_function(g, callee->as.ident);
                if (!fn)
                    return false;
                *out = fn->as.func.ret ? cg_type(fn->as.func.ret)
                                       : (CgType){ "void", 0, 0 };
                return true;
            }
            if (callee->kind == EXPR_MEMBER) {
                CgType obj;
                if (!infer_expr(g, callee->as.member.object, &obj))
                    return false;
                Decl *m = find_method(g, obj, callee->as.member.field);
                if (!m)
                    return false;
                *out = m->as.func.ret ? cg_type(m->as.func.ret)
                                      : (CgType){ "void", 0, 0 };
                return true;
            }
            return false;
        }
        case EXPR_LAMBDA:
            return false;
    }
    return false;
}

static void emit_type(Gen *g, Type *type, const char *name) {
    emit(g, "%s", type->name);
    for (int i = 0; i < type->pointers; i++)
        emit(g, "*");
    if (name)
        emit(g, " %s", name);
    for (size_t i = 0; i < type->dims.count; i++) {
        emit(g, "[");
        gen_expr(g, type->dims.items[i]);
        emit(g, "]");
    }
}

static char *lambda_name(Gen *g, Expr *e) {
    for (int i = 0; i < g->lambda_count; i++) {
        if (g->lambdas[i] == e)
            return g->lambda_names[i];
    }
    if (g->lambda_count >= MAX_LAMBDAS) {
        if (!g->failed) {
            fprintf(stderr, "zime: too many function literals in one program\n");
            g->failed = true;
        }
        return NULL;
    }
    char buf[64];
    int n = snprintf(buf, sizeof(buf), "_zime_lambda_%d", g->lambda_count);
    if (n <= 0 || n >= (int)sizeof(buf)) {
        g->failed = true;
        return NULL;
    }
    char *name = malloc((size_t)n + 1);
    if (!name) {
        g->failed = true;
        return NULL;
    }
    memcpy(name, buf, (size_t)n + 1);
    g->lambdas[g->lambda_count] = e;
    g->lambda_names[g->lambda_count] = name;
    g->lambda_count++;
    return name;
}

static void scan_expr(Gen *g, Expr *e);
static void scan_stmt(Gen *g, Stmt *s);

static void scan_stmt_list(Gen *g, StmtList *list) {
    for (size_t i = 0; i < list->count; i++)
        scan_stmt(g, list->items[i]);
}

static void scan_expr(Gen *g, Expr *e) {
    if (!e)
        return;
    switch (e->kind) {
        case EXPR_UNARY:
            scan_expr(g, e->as.unary.operand);
            break;
        case EXPR_POSTFIX:
            scan_expr(g, e->as.postfix.operand);
            break;
        case EXPR_BINARY:
            scan_expr(g, e->as.binary.left);
            scan_expr(g, e->as.binary.right);
            break;
        case EXPR_ASSIGN:
            scan_expr(g, e->as.assign.target);
            scan_expr(g, e->as.assign.value);
            break;
        case EXPR_CALL:
            scan_expr(g, e->as.call.callee);
            for (size_t i = 0; i < e->as.call.args.count; i++)
                scan_expr(g, e->as.call.args.items[i]);
            break;
        case EXPR_INDEX:
            scan_expr(g, e->as.index.object);
            scan_expr(g, e->as.index.index);
            break;
        case EXPR_MEMBER:
            scan_expr(g, e->as.member.object);
            break;
        case EXPR_CAST:
            scan_expr(g, e->as.cast.value);
            break;
        case EXPR_PAREN:
            scan_expr(g, e->as.paren);
            break;
        case EXPR_LAMBDA:
            lambda_name(g, e);
            scan_stmt_list(g, &e->as.lambda.body);
            break;
        default:
            break;
    }
}

static void scan_stmt(Gen *g, Stmt *s) {
    if (!s)
        return;
    switch (s->kind) {
        case STMT_BLOCK:
            scan_stmt_list(g, &s->as.block);
            break;
        case STMT_LOCAL:
            scan_expr(g, s->as.loc.init);
            break;
        case STMT_EXPR:
            scan_expr(g, s->as.expr);
            break;
        case STMT_IF:
            for (size_t i = 0; i < s->as.ifs.count; i++) {
                IfBranch *b = &s->as.ifs.branches[i];
                scan_expr(g, b->cond);
                scan_stmt_list(g, &b->body);
            }
            if (s->as.ifs.has_else)
                scan_stmt_list(g, &s->as.ifs.else_body);
            break;
        case STMT_WHILE:
            scan_expr(g, s->as.whiles.cond);
            scan_stmt_list(g, &s->as.whiles.body);
            break;
        case STMT_FOR:
            scan_stmt(g, s->as.fors.init);
            scan_expr(g, s->as.fors.cond);
            scan_expr(g, s->as.fors.post);
            scan_stmt_list(g, &s->as.fors.body);
            break;
        case STMT_RETURN:
            scan_expr(g, s->as.ret);
            break;
        default:
            break;
    }
}

static void gen_expr_prec(Gen *g, Expr *e, int min_precedence);

static void gen_member_expr(Gen *g, Expr *e) {
    gen_expr_prec(g, e->as.member.object, PREC_POSTFIX);
    CgType obj;
    bool known = infer_expr(g, e->as.member.object, &obj);
    bool arrow = e->as.member.arrow ||
                 (known && obj.dims == 0 && obj.pointers > 0);
    emit(g, arrow ? "->%s" : ".%s", e->as.member.field);
}

static bool gen_method_call(Gen *g, Expr *call) {
    Expr *callee = call->as.call.callee;
    if (callee->kind != EXPR_MEMBER)
        return false;
    CgType obj;
    if (!infer_expr(g, callee->as.member.object, &obj))
        return false;
    Decl *m = find_method(g, obj, callee->as.member.field);
    if (!m)
        return false;

    emit(g, "%s_%s(", m->as.func.recv_ty->name, m->as.func.name);
    Expr *recv = callee->as.member.object;
    if (m->as.func.recv_ty->pointers > 0) {
        if (obj.pointers > 0) {
            gen_expr(g, recv);
        } else {
            emit(g, "&");
            gen_expr_prec(g, recv, PREC_UNARY);
        }
    } else {
        if (obj.pointers > 0) {
            emit(g, "(*");
            gen_expr(g, recv);
            emit(g, ")");
        } else {
            gen_expr(g, recv);
        }
    }
    for (size_t i = 0; i < call->as.call.args.count; i++) {
        emit(g, ", ");
        gen_expr(g, call->as.call.args.items[i]);
    }
    emit(g, ")");
    return true;
}

static void gen_expr_inner(Gen *g, Expr *e) {
    switch (e->kind) {
        case EXPR_IDENT:
            emit(g, "%s", e->as.ident);
            break;
        case EXPR_NUMBER:
        case EXPR_STRING:
        case EXPR_CHAR:
            emit(g, "%s", e->as.literal);
            break;
        case EXPR_TRUE:
            emit(g, "true");
            break;
        case EXPR_FALSE:
            emit(g, "false");
            break;
        case EXPR_NIL:
            emit(g, "nullptr");
            break;
        case EXPR_UNARY: {
            Op op = e->as.unary.op;
            Expr *operand = e->as.unary.operand;
            emit(g, "%s", unary_text(op));
            bool force_parens =
                operand->kind == EXPR_UNARY &&
                (op == OP_NEG || op == OP_POS ||
                 op == OP_PREINC || op == OP_PREDEC);
            if (force_parens) {
                emit(g, "(");
                gen_expr_prec(g, operand, PREC_ASSIGN);
                emit(g, ")");
            } else {
                gen_expr_prec(g, operand, PREC_UNARY);
            }
            break;
        }
        case EXPR_BINARY: {
            int precedence = binary_precedence(e->as.binary.op);
            gen_expr_prec(g, e->as.binary.left, precedence);
            emit(g, "%s", binary_text(e->as.binary.op));
            gen_expr_prec(g, e->as.binary.right, precedence + 1);
            break;
        }
        case EXPR_ASSIGN:
            gen_expr_prec(g, e->as.assign.target, PREC_ASSIGN);
            emit(g, "%s", assign_text(e->as.assign.op));
            gen_expr_prec(g, e->as.assign.value, PREC_ASSIGN);
            break;
        case EXPR_COND:
            gen_expr_prec(g, e->as.cond.cond, PREC_OR);
            emit(g, " ? ");
            gen_expr_prec(g, e->as.cond.then_expr, PREC_ASSIGN);
            emit(g, " : ");
            gen_expr_prec(g, e->as.cond.else_expr, PREC_COND);
            break;
        case EXPR_CALL:
            if (!gen_method_call(g, e)) {
                gen_expr_prec(g, e->as.call.callee, PREC_POSTFIX);
                emit(g, "(");
                for (size_t i = 0; i < e->as.call.args.count; i++) {
                    if (i > 0)
                        emit(g, ", ");
                    gen_expr_prec(g, e->as.call.args.items[i], PREC_ASSIGN);
                }
                emit(g, ")");
            }
            break;
        case EXPR_INDEX:
            gen_expr_prec(g, e->as.index.object, PREC_POSTFIX);
            emit(g, "[");
            gen_expr_prec(g, e->as.index.index, PREC_ASSIGN);
            emit(g, "]");
            break;
        case EXPR_MEMBER:
            gen_member_expr(g, e);
            break;
        case EXPR_CAST:
            emit(g, "(");
            emit_type(g, e->as.cast.ty, NULL);
            emit(g, ")");
            gen_expr_prec(g, e->as.cast.value, PREC_UNARY);
            break;
        case EXPR_POSTFIX:
            gen_expr_prec(g, e->as.postfix.operand, PREC_POSTFIX);
            emit(g, "%s", e->as.postfix.op == OP_POSTINC ? "++" : "--");
            break;
        case EXPR_PAREN:
            emit(g, "(");
            gen_expr_prec(g, e->as.paren, PREC_ASSIGN);
            emit(g, ")");
            break;
        case EXPR_LAMBDA: {
            char *name = lambda_name(g, e);
            emit(g, "%s", name ? name : "_zime_lambda_missing");
            break;
        }
    }
}

static void gen_expr_prec(Gen *g, Expr *e, int min_precedence) {
    bool parens = expr_precedence(e) < min_precedence;
    if (parens)
        emit(g, "(");
    gen_expr_inner(g, e);
    if (parens)
        emit(g, ")");
}

static void gen_expr(Gen *g, Expr *e) {
    gen_expr_prec(g, e, PREC_ASSIGN);
}

static void gen_stmt(Gen *g, Stmt *stmt);

static void gen_stmt_list(Gen *g, StmtList *list) {
    for (size_t i = 0; i < list->count; i++)
        gen_stmt(g, list->items[i]);
}

static void gen_local(Gen *g, Stmt *stmt) {
    NgOwnedLocal *owned = g->ng_plan ?
        ng_fn_plan_find(g->ng_plan, stmt->as.loc.name) : NULL;

    if (stmt->as.loc.ty) {
        emit_type(g, stmt->as.loc.ty, stmt->as.loc.name);
    } else {
        emit(g, "auto %s", stmt->as.loc.name);
    }

    if (owned && owned->cleanup && owned->free_fn)
        emit(g, " __attribute__((cleanup(_ng_%s)))", owned->free_fn);

    if (stmt->as.loc.init) {
        emit(g, " = ");
        gen_expr(g, stmt->as.loc.init);
    }
    emit(g, ";");
    newline(g);

    if (stmt->as.loc.ty) {
        bind_push(g, stmt->as.loc.name, cg_type(stmt->as.loc.ty));
    } else if (stmt->as.loc.init) {
        CgType inferred;
        if (infer_expr(g, stmt->as.loc.init, &inferred))
            bind_push(g, stmt->as.loc.name, inferred);
    }
}

static void gen_if(Gen *g, Stmt *stmt) {
    for (size_t i = 0; i < stmt->as.ifs.count; i++) {
        IfBranch *branch = &stmt->as.ifs.branches[i];
        if (i == 0)
            emit(g, "if (");
        else
            emit(g, "} else if (");
        gen_expr(g, branch->cond);
        emit(g, ") {");
        g->indent++;
        newline(g);
        int saved = g->binding_count;
        gen_stmt_list(g, &branch->body);
        g->binding_count = saved;
        g->indent--;
    }

    if (stmt->as.ifs.has_else) {
        emit(g, "} else {");
        g->indent++;
        newline(g);
        int saved = g->binding_count;
        gen_stmt_list(g, &stmt->as.ifs.else_body);
        g->binding_count = saved;
        g->indent--;
    }

    emit(g, "}");
    newline(g);
}

static void gen_while(Gen *g, Stmt *stmt) {
    emit(g, "while (");
    gen_expr(g, stmt->as.whiles.cond);
    emit(g, ") {");
    g->indent++;
    newline(g);
    int saved = g->binding_count;
    gen_stmt_list(g, &stmt->as.whiles.body);
    g->binding_count = saved;
    g->indent--;
    emit(g, "}");
    newline(g);
}

static void gen_for(Gen *g, Stmt *stmt) {
    int outer = g->binding_count;
    emit(g, "{");
    newline(g);
    g->indent++;
    if (stmt->as.fors.init)
        gen_stmt(g, stmt->as.fors.init);

    emit(g, "for (; ");
    if (stmt->as.fors.cond) {
        gen_expr(g, stmt->as.fors.cond);
    }
    emit(g, "; ");
    if (stmt->as.fors.post) {
        gen_expr(g, stmt->as.fors.post);
    }
    emit(g, ") {");
    g->indent++;
    newline(g);
    int saved = g->binding_count;
    gen_stmt_list(g, &stmt->as.fors.body);
    g->binding_count = saved;
    g->indent--;
    emit(g, "}");
    newline(g);
    g->indent--;
    g->binding_count = outer;
    emit(g, "}");
    newline(g);
}

static void gen_directive(Gen *g, const char *text) {
    fputs(text, g->out);
    size_t len = strlen(text);
    if (len > 0 && text[len - 1] == '\n')
        g->line_start = true;
    else
        newline(g);
}

static void gen_stmt(Gen *g, Stmt *stmt) {
    switch (stmt->kind) {
        case STMT_BLOCK: {
            int saved = g->binding_count;
            emit(g, "{");
            g->indent++;
            newline(g);
            gen_stmt_list(g, &stmt->as.block);
            g->indent--;
            g->binding_count = saved;
            emit(g, "}");
            newline(g);
            break;
        }
        case STMT_LOCAL:
            gen_local(g, stmt);
            break;
        case STMT_EXPR:
            gen_expr(g, stmt->as.expr);
            emit(g, ";");
            newline(g);
            break;
        case STMT_IF:
            gen_if(g, stmt);
            break;
        case STMT_WHILE:
            gen_while(g, stmt);
            break;
        case STMT_FOR:
            gen_for(g, stmt);
            break;
        case STMT_RETURN:
            if (stmt->as.ret) {
                const char *owned_name = NULL;
                if (g->ng_plan && stmt->as.ret->kind == EXPR_IDENT) {
                    NgOwnedLocal *owned = ng_fn_plan_find(
                        g->ng_plan, stmt->as.ret->as.ident);
                    if (owned && owned->cleanup)
                        owned_name = owned->name;
                }
                if (owned_name) {
                    emit(g, "{ __typeof__(%s) __ng_ret = %s; %s = nullptr; "
                            "return __ng_ret; }",
                         owned_name, owned_name, owned_name);
                    newline(g);
                } else {
                    emit(g, "return ");
                    gen_expr(g, stmt->as.ret);
                    emit(g, ";");
                    newline(g);
                }
            } else {
                emit(g, "return;");
                newline(g);
            }
            break;
        case STMT_BREAK:
            emit(g, "break;");
            newline(g);
            break;
        case STMT_CONTINUE:
            emit(g, "continue;");
            newline(g);
            break;
        case STMT_DIRECTIVE:
            gen_directive(g, stmt->as.directive);
            break;
    }
}

static void emit_struct_forward(Gen *g, const char *name) {
    for (int i = 0; i < g->struct_count; i++) {
        if (strcmp(g->struct_names[i], name) == 0)
            return;
    }
    emit(g, "typedef struct %s %s;", name, name);
    newline(g);
    if (g->struct_count < MAX_STRUCTS)
        g->struct_names[g->struct_count++] = name;
}

static void gen_struct_body(Gen *g, Decl *decl) {
    if (decl->as.structure.is_forward)
        return;
    const char *name = decl->as.structure.name;
    emit(g, "struct %s {", name);
    g->indent++;
    newline(g);
    for (size_t i = 0; i < decl->as.structure.field_count; i++) {
        Field *field = &decl->as.structure.fields[i];
        emit_type(g, field->ty, field->name);
        emit(g, ";");
        newline(g);
    }
    g->indent--;
    emit(g, "};");
    newline(g);
    blank_line(g);
}

static void emit_fn_name(Gen *g, Decl *decl) {
    if (decl->as.func.is_method && decl->as.func.recv_ty)
        emit(g, "%s_%s", decl->as.func.recv_ty->name, decl->as.func.name);
    else
        emit(g, "%s", decl->as.func.name);
}

static void emit_fn_params(Gen *g, Decl *decl) {
    bool first = true;
    if (decl->as.func.is_method) {
        emit_type(g, decl->as.func.recv_ty, decl->as.func.recv_name);
        first = false;
    }
    for (size_t i = 0; i < decl->as.func.param_count; i++) {
        if (!first)
            emit(g, ", ");
        Param *param = &decl->as.func.params[i];
        emit_type(g, param->ty, param->name);
        first = false;
    }
    if (first)
        emit(g, "void");
}

static void emit_fn_signature(Gen *g, Decl *decl) {
    if (decl->as.func.ret)
        emit_type(g, decl->as.func.ret, NULL);
    else
        emit(g, "void");
    emit(g, " ");
    emit_fn_name(g, decl);
    emit(g, "(");
    emit_fn_params(g, decl);
    emit(g, ")");
}

static char *fn_plan_name(Decl *decl) {
    if (!decl->as.func.is_method)
        return decl->as.func.name;
    const char *base = decl->as.func.recv_ty ? decl->as.func.recv_ty->name : "";
    size_t n = strlen(base) + 1 + strlen(decl->as.func.name) + 1;
    char *buf = malloc(n);
    if (!buf)
        return decl->as.func.name;
    snprintf(buf, n, "%s_%s", base, decl->as.func.name);
    return buf;
}

static void gen_fn_proto(Gen *g, Decl *decl) {
    emit_fn_signature(g, decl);
    emit(g, ";");
    newline(g);
}

static void gen_fn_def(Gen *g, Decl *decl) {
    char *plan_name = fn_plan_name(decl);
    NgFnPlan *plan = NULL;
    if (g->ng_enabled && !decl->as.func.is_prototype && !decl->as.func.ng_off) {
        plan = ng_plan_set_find(g->ng_plans, plan_name);
        if (plan) {
            for (size_t i = 0; i < plan->count; i++) {
                if (plan->locals[i].cleanup && plan->locals[i].free_fn)
                    emit_ng_helper(g, plan->locals[i].free_fn);
            }
        }
    }
    g->ng_plan = plan;
    g->binding_count = 0;
    if (decl->as.func.is_method)
        bind_push(g, decl->as.func.recv_name, cg_type(decl->as.func.recv_ty));
    for (size_t i = 0; i < decl->as.func.param_count; i++) {
        Param *p = &decl->as.func.params[i];
        bind_push(g, p->name, cg_type(p->ty));
    }

    emit_fn_signature(g, decl);
    emit(g, " {");
    g->indent++;
    newline(g);
    gen_stmt_list(g, &decl->as.func.body);
    g->indent--;
    emit(g, "}");
    newline(g);
    blank_line(g);

    g->ng_plan = NULL;
    g->binding_count = 0;
    if (plan_name != decl->as.func.name)
        free(plan_name);
}

static void emit_lambda_signature(Gen *g, Expr *e, const char *name, bool proto) {
    if (e->as.lambda.ret)
        emit_type(g, e->as.lambda.ret, NULL);
    else
        emit(g, "void");
    emit(g, " %s(", name);
    if (e->as.lambda.param_count == 0) {
        emit(g, "void");
    } else {
        for (size_t i = 0; i < e->as.lambda.param_count; i++) {
            if (i > 0)
                emit(g, ", ");
            Param *p = &e->as.lambda.params[i];
            emit_type(g, p->ty, p->name);
        }
    }
    emit(g, ")");
    if (proto) {
        emit(g, ";");
        newline(g);
    }
}

static void gen_lambda_def(Gen *g, Expr *e, const char *name) {
    g->binding_count = 0;
    for (size_t i = 0; i < e->as.lambda.param_count; i++) {
        Param *p = &e->as.lambda.params[i];
        bind_push(g, p->name, cg_type(p->ty));
    }
    emit_lambda_signature(g, e, name, false);
    emit(g, " {");
    g->indent++;
    newline(g);
    gen_stmt_list(g, &e->as.lambda.body);
    g->indent--;
    emit(g, "}");
    newline(g);
    blank_line(g);
    g->binding_count = 0;
}

static void gen_decl(Gen *g, Decl *decl) {
    switch (decl->kind) {
        case DECL_FN:
            if (decl->as.func.is_prototype)
                gen_fn_proto(g, decl);
            else
                gen_fn_def(g, decl);
            break;
        case DECL_STRUCT:
            gen_struct_body(g, decl);
            break;
        case DECL_TYPE:
            emit(g, "typedef ");
            emit_type(g, decl->as.type_alias.ty, decl->as.type_alias.name);
            emit(g, ";");
            newline(g);
            break;
        case DECL_CIMPORT:
            emit(g, "#include <%s>", decl->as.cimport_path);
            newline(g);
            break;
        case DECL_IMPORT:
            break;
        case DECL_DIRECTIVE:
            gen_directive(g, decl->as.directive);
            break;
    }
}

static void emit_preamble(Gen *g) {
    fputs("#define _XOPEN_SOURCE 700\n", g->out);
    fputs("#define _POSIX_C_SOURCE 200809L\n\n", g->out);
    fputs("#include <stdio.h>\n", g->out);
    fputs("#include <stdint.h>\n", g->out);
    fputs("#include <stdbool.h>\n", g->out);
    fputs("#include <stddef.h>\n\n", g->out);
    fputs("typedef int32_t i32;\n", g->out);
    fputs("typedef int64_t i64;\n", g->out);
    fputs("typedef uint32_t u32;\n", g->out);
    fputs("typedef uint64_t u64;\n", g->out);
    fputs("typedef uint8_t u8;\n", g->out);
    fputs("typedef float f32;\n", g->out);
    fputs("typedef double f64;\n", g->out);
    fputs("typedef const char* str;\n", g->out);
    fputs("typedef size_t usize;\n\n", g->out);
    g->line_start = true;
}

static int transpile_impl(const char *src, const char *filename, FILE *out,
                          bool ng_enabled, bool ng_strict,
                          const char *plan_path) {
    Arena arena;
    arena_init(&arena);

    Program *program = parse_program(src, filename, &arena);
    if (!program) {
        arena_free(&arena);
        return -1;
    }

    NgPlanSet *plans = NULL;
    if (ng_enabled) {
        if (!plan_path) {
            fprintf(stderr, "NeiroG: missing analysis plan path\n");
            arena_free(&arena);
            return -1;
        }
        plans = ng_plan_set_load(plan_path);
        if (!plans) {
            fprintf(stderr, "NeiroG: cannot read analysis plan %s\n", plan_path);
            arena_free(&arena);
            return -1;
        }
    }

    Gen g = {
        .out = out,
        .line_start = true,
        .filename = filename,
        .program = program,
        .ng_enabled = ng_enabled,
        .ng_strict = ng_strict,
        .ng_plans = plans,
    };

    emit_preamble(&g);

    for (size_t i = 0; i < program->decls.count; i++) {
        Decl *d = program->decls.items[i];
        if (d->kind == DECL_CIMPORT || d->kind == DECL_DIRECTIVE)
            gen_decl(&g, d);
    }
    if (g.line_start == false)
        newline(&g);

    for (size_t i = 0; i < program->decls.count; i++) {
        Decl *d = program->decls.items[i];
        if (d->kind == DECL_STRUCT)
            emit_struct_forward(&g, d->as.structure.name);
    }
    if (g.struct_count > 0)
        blank_line(&g);

    for (size_t i = 0; i < program->decls.count; i++) {
        Decl *d = program->decls.items[i];
        if (d->kind == DECL_TYPE)
            gen_decl(&g, d);
    }

    for (size_t i = 0; i < program->decls.count; i++) {
        Decl *d = program->decls.items[i];
        if (d->kind == DECL_STRUCT)
            gen_struct_body(&g, d);
    }

    for (size_t i = 0; i < program->decls.count; i++) {
        Decl *d = program->decls.items[i];
        if (d->kind == DECL_FN) {
            scan_stmt_list(&g, &d->as.func.body);
            gen_fn_proto(&g, d);
        }
    }
    for (int i = 0; i < g.lambda_count; i++) {
        emit_lambda_signature(&g, g.lambdas[i], g.lambda_names[i], true);
    }
    if (g.lambda_count > 0)
        blank_line(&g);

    for (size_t i = 0; i < program->decls.count; i++) {
        Decl *d = program->decls.items[i];
        if (d->kind == DECL_FN && !d->as.func.is_prototype)
            gen_fn_def(&g, d);
    }
    for (int i = 0; i < g.lambda_count; i++)
        gen_lambda_def(&g, g.lambdas[i], g.lambda_names[i]);

    if (!g.line_start)
        newline(&g);

    for (int i = 0; i < g.lambda_count; i++)
        free(g.lambda_names[i]);

    bool failed = g.failed;
    ng_plan_set_free(plans);
    arena_free(&arena);
    return failed ? -1 : 0;
}

int transpile_with_ng_plan(const char *src, const char *filename, FILE *out,
                           bool ng_enabled, bool ng_strict,
                           const char *plan_path) {
    return transpile_impl(src, filename, out, ng_enabled,
                          ng_strict, plan_path);
}

int transpile(const char *src, const char *filename, FILE *out) {
    return transpile_impl(src, filename, out, false, false, NULL);
}
