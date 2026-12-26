#include "codegen.h"
#include "ast.h"
#include "ng_plan.h"
#include "parser.h"

#include <stdarg.h>
#include <stdbool.h>
#include <string.h>

#define MAX_STRUCTS 64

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

#define MAX_EMITTED_HELPERS 256

typedef struct {
    FILE *out;
    int indent;
    bool line_start;
    const char *filename;

    const char *struct_names[MAX_STRUCTS];
    int struct_count;

    bool ng_enabled;
    bool ng_strict;
    bool failed;
    NgFnPlan *ng_plan;
    NgPlanSet *ng_plans;
    char emitted_helpers[MAX_EMITTED_HELPERS][256];
    int helper_count;
} Gen;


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
        case EXPR_COND:    return PREC_COND;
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


static void gen_expr_prec(Gen *g, Expr *e, int min_precedence);

static void emit_type(Gen *g, Type *type, const char *name) {
    emit(g, "%s", type->name);

    for (int i = 0; i < type->pointers; i++)
        emit(g, "*");

    if (name)
        emit(g, " %s", name);

    for (size_t i = 0; i < type->dims.count; i++) {
        emit(g, "[");
        gen_expr_prec(g, type->dims.items[i], PREC_ASSIGN);
        emit(g, "]");
    }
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
            gen_expr_prec(g, e->as.call.callee, PREC_POSTFIX);
            emit(g, "(");
            for (size_t i = 0; i < e->as.call.args.count; i++) {
                if (i > 0)
                    emit(g, ", ");
                gen_expr_prec(g, e->as.call.args.items[i], PREC_ASSIGN);
            }
            emit(g, ")");
            break;

        case EXPR_INDEX:
            gen_expr_prec(g, e->as.index.object, PREC_POSTFIX);
            emit(g, "[");
            gen_expr_prec(g, e->as.index.index, PREC_ASSIGN);
            emit(g, "]");
            break;

        case EXPR_MEMBER:
            gen_expr_prec(g, e->as.member.object, PREC_POSTFIX);
            emit(g, e->as.member.arrow ? "->%s" : ".%s", e->as.member.field);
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

static void gen_body(Gen *g, StmtList *body) {
    emit(g, "{");
    g->indent++;
    newline(g);
    gen_stmt_list(g, body);
    g->indent--;
    emit(g, "}");
    newline(g);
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
        gen_stmt_list(g, &branch->body);
        g->indent--;
    }

    if (stmt->as.ifs.has_else) {
        emit(g, "} else {");
        g->indent++;
        newline(g);
        gen_stmt_list(g, &stmt->as.ifs.else_body);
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
    gen_stmt_list(g, &stmt->as.whiles.body);
    g->indent--;
    emit(g, "}");
    newline(g);
}

static void gen_for(Gen *g, Stmt *stmt) {
    Type default_type = { .name = "i32" };
    Type *type = stmt->as.fors.ty ? stmt->as.fors.ty : &default_type;

    emit(g, "for (");
    emit_type(g, type, stmt->as.fors.var);
    emit(g, " = ");
    gen_expr(g, stmt->as.fors.start);
    emit(g, "; %s %s ", stmt->as.fors.var,
         stmt->as.fors.inclusive ? "<=" : "<");
    gen_expr(g, stmt->as.fors.end_expr);
    emit(g, "; %s", stmt->as.fors.var);

    if (stmt->as.fors.step_expr) {
        emit(g, " += ");
        gen_expr(g, stmt->as.fors.step_expr);
    } else {
        emit(g, "++");
    }

    emit(g, ") {");
    g->indent++;
    newline(g);
    gen_stmt_list(g, &stmt->as.fors.body);
    g->indent--;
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
        case STMT_BLOCK:
            gen_body(g, &stmt->as.block);
            break;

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


static void emit_struct_typedef(Gen *g, const char *name) {
    for (int i = 0; i < g->struct_count; i++) {
        if (strcmp(g->struct_names[i], name) == 0)
            return;
    }

    emit(g, "typedef struct %s %s;", name, name);
    newline(g);

    if (g->struct_count < MAX_STRUCTS)
        g->struct_names[g->struct_count++] = name;
}

static void gen_struct(Gen *g, Decl *decl) {
    const char *name = decl->as.structure.name;

    emit_struct_typedef(g, name);

    if (decl->as.structure.is_forward)
        return;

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

static void gen_fn(Gen *g, Decl *decl) {
    NgFnPlan *plan = NULL;
    if (g->ng_enabled && !decl->as.func.is_prototype &&
        !decl->as.func.ng_off) {
        plan = ng_plan_set_find(g->ng_plans, decl->as.func.name);
        if (plan) {
            for (size_t i = 0; i < plan->count; i++) {
                if (plan->locals[i].cleanup && plan->locals[i].free_fn)
                    emit_ng_helper(g, plan->locals[i].free_fn);
            }
        }
    }
    g->ng_plan = plan;

    if (decl->as.func.ret)
        emit_type(g, decl->as.func.ret, decl->as.func.name);
    else
        emit(g, "void %s", decl->as.func.name);

    emit(g, "(");

    if (decl->as.func.param_count == 0) {
        emit(g, "void");
    } else {
        for (size_t i = 0; i < decl->as.func.param_count; i++) {
            if (i > 0)
                emit(g, ", ");
            Param *param = &decl->as.func.params[i];
            emit_type(g, param->ty, param->name);
        }
    }

    emit(g, ")");

    if (decl->as.func.is_prototype) {
        emit(g, ";");
        newline(g);
        return;
    }

    emit(g, " {");
    g->indent++;
    newline(g);
    gen_stmt_list(g, &decl->as.func.body);
    g->indent--;
    emit(g, "}");
    newline(g);
    blank_line(g);

    g->ng_plan = NULL;
}

static void gen_decl(Gen *g, Decl *decl) {
    switch (decl->kind) {
        case DECL_FN:
            gen_fn(g, decl);
            break;

        case DECL_STRUCT:
            gen_struct(g, decl);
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
        .ng_enabled = ng_enabled,
        .ng_strict = ng_strict,
        .ng_plans = plans,
    };

    emit_preamble(&g);

    for (size_t i = 0; i < program->decls.count; i++)
        gen_decl(&g, program->decls.items[i]);

    if (!g.line_start)
        newline(&g);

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
