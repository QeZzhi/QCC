/*
 * Copyright (c) 2026 Emir (QeZzhi) - Qez Project
 * File: parser.c
 * Created: 2026-12-10 11:50
 */

#include "parser.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../common/xalloc.h"

Parser* parser_create(Token* tokens, int count) {
    Parser* p = xmalloc(sizeof(Parser));
    p->toks = tokens;
    p->count = count;
    p->pos = 0;
    p->had_error = 0;
    return p;
}

void parser_destroy(Parser* p) { free(p); }

static Token peek(const Parser* p) {
    if (p->pos >= p->count) return p->toks[p->count - 1];
    return p->toks[p->pos];
}

static Token previous(const Parser* p) { return p->toks[p->pos - 1]; }

static Token advance(Parser* p) {
    Token token = peek(p);
    if (p->pos < p->count) p->pos++;
    return token;
}

static int check(const Parser* p, TokenType type) { return peek(p).type == type; }

static int match(Parser* p, TokenType type) {
    if (!check(p, type)) return 0;
    advance(p);
    return 1;
}

static int is_assignment_operator(TokenType type) {
    return type == TOK_ASSIGN || type == TOK_PLUS_ASSIGN ||
           type == TOK_MINUS_ASSIGN || type == TOK_STAR_ASSIGN ||
           type == TOK_SLASH_ASSIGN;
}

static void parser_error(Parser* p, int line, const char* message) {
    if (!p->had_error) {
        fprintf(stderr, "error:%d: %s\n", line, message);
    }
    p->had_error = 1;
}

static void parser_error_expected(Parser* p, TokenType expected) {
    char message[128];
    snprintf(message, sizeof(message), "expected %s but found %s",
             token_type_name(expected), token_type_name(peek(p).type));
    parser_error(p, peek(p).line, message);
}

static int expect(Parser* p, TokenType type, Token* out) {
    if (!check(p, type)) {
        parser_error_expected(p, type);
        return 0;
    }
    Token token = advance(p);
    if (out) *out = token;
    return 1;
}

static ASTNode* parse_expression(Parser* p);
static ASTNode* parse_term(Parser* p);
static ASTNode* parse_factor(Parser* p);
static ASTNode* parse_primary(Parser* p);

static ASTNode* parse_binary_right(Parser* p, ASTNode* left, ASTNode* (*operand)(Parser*)) {
    char* op = advance(p).value;
    ASTNode* right = operand(p);
    if (!right) {
        ast_free(left);
        return NULL;
    }
    return ast_binary_create(op, left, right);
}

static ASTNode* parse_expression(Parser* p) {
    ASTNode* left = parse_term(p);
    if (!left) return NULL;

    if (check(p, TOK_EQUAL_EQUAL) || check(p, TOK_GREATER) || check(p, TOK_LESS)) {
        return parse_binary_right(p, left, parse_term);
    }
    return left;
}

static ASTNode* parse_term(Parser* p) {
    ASTNode* left = parse_factor(p);
    if (!left) return NULL;

    while (check(p, TOK_PLUS) || check(p, TOK_MINUS)) {
        ASTNode* node = parse_binary_right(p, left, parse_factor);
        if (!node) return NULL;
        left = node;
    }
    return left;
}

static ASTNode* parse_factor(Parser* p) {
    ASTNode* left = parse_primary(p);
    if (!left) return NULL;

    while (check(p, TOK_STAR) || check(p, TOK_SLASH)) {
        ASTNode* node = parse_binary_right(p, left, parse_primary);
        if (!node) return NULL;
        left = node;
    }
    return left;
}

// === ОБНОВЛЕНО: Добавлена обработка строк ===
static ASTNode* parse_primary(Parser* p) {
    if (match(p, TOK_NUMBER)) {
        Token number = previous(p);
        if (strchr(number.value, '.') != NULL) {
            char* end = NULL;
            errno = 0;
            double value = strtod(number.value, &end);
            if (errno == ERANGE || !end || *end != '\0' || !isfinite(value)) {
                parser_error(p, number.line, "floating-point literal is out of range");
                return NULL;
            }
            return ast_double_create(value);
        }
        char* end = NULL;
        errno = 0;
        long long value = strtoll(number.value, &end, 10);
        if (errno == ERANGE || !end || *end != '\0') {
            parser_error(p, number.line, "integer literal is out of range");
            return NULL;
        }
        if (value < INT_MIN || value > INT_MAX) {
            return ast_long_create((int64_t)value);
        }
        return ast_number_create((int)value);
    }

    if (match(p, TOK_TRUE)) return ast_bool_create(1);
    if (match(p, TOK_FALSE)) return ast_bool_create(0);

    // Обработка строки "Hello"
    if (match(p, TOK_STRING)) {
        return ast_string_create(previous(p).value);
    }

    if (match(p, TOK_IDENT)) {
        return ast_var_create(previous(p).value);
    }

    if (match(p, TOK_LPAREN)) {
        ASTNode* expr = parse_expression(p);
        if (!expr) return NULL;
        if (!expect(p, TOK_RPAREN, NULL)) {
            ast_free(expr);
            return NULL;
        }
        return expr;
    }

    char message[128];
    snprintf(message, sizeof(message), "expected expression but found %s",
             token_type_name(peek(p).type));
    parser_error(p, peek(p).line, message);
    return NULL;
}

static ASTNode* parse_statement(Parser* p);

static BlockNode* parse_block(Parser* p) {
    if (!expect(p, TOK_LBRACE, NULL)) return NULL;
    BlockNode* block = ast_block_create();

    while (!check(p, TOK_RBRACE) && !check(p, TOK_END)) {
        ASTNode* statement = parse_statement(p);
        if (!statement) {
            ast_free((ASTNode*)block);
            return NULL;
        }
        ast_block_add(block, statement);
    }

    if (!expect(p, TOK_RBRACE, NULL)) {
        ast_free((ASTNode*)block);
        return NULL;
    }
    return block;
}

static ASTNode* parse_if_statement(Parser* p) {
    if (!expect(p, TOK_LPAREN, NULL)) return NULL;
    ASTNode* condition = parse_expression(p);
    if (!condition) return NULL;
    if (!expect(p, TOK_RPAREN, NULL)) {
        ast_free(condition);
        return NULL;
    }

    BlockNode* then_branch = parse_block(p);
    if (!then_branch) {
        ast_free(condition);
        return NULL;
    }

    ASTNode* else_branch = NULL;
    if (match(p, TOK_ELSE)) {
        if (match(p, TOK_IF)) {
            else_branch = parse_if_statement(p);
        } else {
            else_branch = (ASTNode*)parse_block(p);
        }
        if (!else_branch) {
            ast_free(condition);
            ast_free((ASTNode*)then_branch);
            return NULL;
        }
    }
    return ast_if_create(condition, (ASTNode*)then_branch, else_branch);
}

// === ОБНОВЛЕНО: print теперь требует скобки () ===
static ASTNode* parse_statement(Parser* p) {
    if (match(p, TOK_IF)) return parse_if_statement(p);

    if (match(p, TOK_RETURN)) {
        int sign = match(p, TOK_MINUS) ? -1 : 1;
        Token number;
        if (!expect(p, TOK_NUMBER, &number)) return NULL;

        char* end = NULL;
        errno = 0;
        long value = strtol(number.value, &end, 10);
        if (errno == ERANGE || !end || *end != '\0' ||
            (sign > 0 && value > INT_MAX) ||
            (sign < 0 && value > (long)INT_MAX + 1)) {
            parser_error(p, number.line, "main return code must be a 32-bit integer literal");
            return NULL;
        }
        if (!expect(p, TOK_SEMICOLON, NULL)) return NULL;
        return ast_return_create((int)(sign * value));
    }

    if (match(p, TOK_LET)) {
        Token name;
        if (!expect(p, TOK_IDENT, &name)) return NULL;
        if (!expect(p, TOK_ASSIGN, NULL)) return NULL;

        ASTNode* value = parse_expression(p);
        if (!value) return NULL;
        if (!expect(p, TOK_SEMICOLON, NULL)) {
            ast_free(value);
            return NULL;
        }
        return ast_let_create(name.value, TYPE_UNKNOWN, value);
    }

    if (match(p, TOK_INT)) {
        Token name;
        if (!expect(p, TOK_IDENT, &name)) return NULL;
        if (!expect(p, TOK_ASSIGN, NULL)) return NULL;

        ASTNode* value = parse_expression(p);
        if (!value) return NULL;
        if (!expect(p, TOK_SEMICOLON, NULL)) {
            ast_free(value);
            return NULL;
        }
        return ast_let_create(name.value, TYPE_INT, value);
    }

    if (match(p, TOK_SHORT)) {
        Token name;
        if (!expect(p, TOK_IDENT, &name)) return NULL;
        if (!expect(p, TOK_ASSIGN, NULL)) return NULL;

        ASTNode* value = parse_expression(p);
        if (!value) return NULL;
        if (!expect(p, TOK_SEMICOLON, NULL)) {
            ast_free(value);
            return NULL;
        }
        return ast_let_create(name.value, TYPE_SHORT, value);
    }

    if (match(p, TOK_FLOAT)) {
        Token name;
        if (!expect(p, TOK_IDENT, &name)) return NULL;
        if (!expect(p, TOK_ASSIGN, NULL)) return NULL;

        ASTNode* value = parse_expression(p);
        if (!value) return NULL;
        if (!expect(p, TOK_SEMICOLON, NULL)) {
            ast_free(value);
            return NULL;
        }
        return ast_let_create(name.value, TYPE_FLOAT, value);
    }

    if (match(p, TOK_LONG)) {
        Token name;
        if (!expect(p, TOK_IDENT, &name)) return NULL;
        if (!expect(p, TOK_ASSIGN, NULL)) return NULL;

        ASTNode* value = parse_expression(p);
        if (!value) return NULL;
        if (!expect(p, TOK_SEMICOLON, NULL)) {
            ast_free(value);
            return NULL;
        }
        return ast_let_create(name.value, TYPE_LONG, value);
    }

    if (match(p, TOK_BOOL)) {
        Token name;
        if (!expect(p, TOK_IDENT, &name)) return NULL;
        if (!expect(p, TOK_ASSIGN, NULL)) return NULL;

        ASTNode* value = parse_expression(p);
        if (!value) return NULL;
        if (!expect(p, TOK_SEMICOLON, NULL)) {
            ast_free(value);
            return NULL;
        }
        return ast_let_create(name.value, TYPE_BOOL, value);
    }

    if (match(p, TOK_DOUBLE)) {
        Token name;
        if (!expect(p, TOK_IDENT, &name)) return NULL;
        if (!expect(p, TOK_ASSIGN, NULL)) return NULL;

        ASTNode* value = parse_expression(p);
        if (!value) return NULL;
        if (!expect(p, TOK_SEMICOLON, NULL)) {
            ast_free(value);
            return NULL;
        }
        return ast_let_create(name.value, TYPE_DOUBLE, value);
    }

    if (check(p, TOK_PRINT) || check(p, TOK_PRINTLN)) {
        int newline = match(p, TOK_PRINTLN);
        if (!newline) match(p, TOK_PRINT);
        // Если после print идет число/строка/переменная, 
        // мы можем сделать необязательные скобки (как в Python).
        // Но ты просил print("Hello"); — значит, ждем скобку.
        if (!expect(p, TOK_LPAREN, NULL)) return NULL;
        
        ASTNode* value = parse_expression(p);
        if (!value) return NULL;
        
        if (!expect(p, TOK_RPAREN, NULL)) {
            ast_free(value);
            return NULL;
        }
        if (!expect(p, TOK_SEMICOLON, NULL)) {
            ast_free(value);
            return NULL;
        }
        return newline ? ast_println_create(value) : ast_print_create(value);
    }

    if (check(p, TOK_IDENT) && p->pos + 1 < p->count &&
        is_assignment_operator(p->toks[p->pos + 1].type)) {
        Token name = advance(p);
        Token op = advance(p);

        ASTNode* value = parse_expression(p);
        if (!value) return NULL;
        if (!expect(p, TOK_SEMICOLON, NULL)) {
            ast_free(value);
            return NULL;
        }

        if (op.type != TOK_ASSIGN) {
            const char* binary_op =
                op.type == TOK_PLUS_ASSIGN ? "+" :
                op.type == TOK_MINUS_ASSIGN ? "-" :
                op.type == TOK_STAR_ASSIGN ? "*" : "/";
            value = ast_binary_create(binary_op, ast_var_create(name.value), value);
        }
        return ast_assign_create(name.value, value);
    }

    ASTNode* expr = parse_expression(p);
    if (!expr) return NULL;
    if (!expect(p, TOK_SEMICOLON, NULL)) {
        ast_free(expr);
        return NULL;
    }
    return expr;
}

BlockNode* parser_parse(Parser* p) {
    BlockNode* block = ast_block_create();

    if (!expect(p, TOK_INT, NULL)) {
        ast_free((ASTNode*)block);
        return NULL;
    }

    Token function_name;
    if (!expect(p, TOK_IDENT, &function_name)) {
        ast_free((ASTNode*)block);
        return NULL;
    }
    if (strcmp(function_name.value, "main") != 0) {
        parser_error(p, function_name.line, "only the main function is supported");
        ast_free((ASTNode*)block);
        return NULL;
    }

    if (!expect(p, TOK_LPAREN, NULL)) {
        ast_free((ASTNode*)block);
        return NULL;
    }
    if (match(p, TOK_VOID) && !check(p, TOK_RPAREN)) {
        parser_error_expected(p, TOK_RPAREN);
        ast_free((ASTNode*)block);
        return NULL;
    }
    if (!expect(p, TOK_RPAREN, NULL) || !expect(p, TOK_LBRACE, NULL)) {
        ast_free((ASTNode*)block);
        return NULL;
    }

    while (!check(p, TOK_RBRACE) && !check(p, TOK_END)) {
        ASTNode* stmt = parse_statement(p);
        if (!stmt) {
            ast_free((ASTNode*)block);
            return NULL;
        }
        ast_block_add(block, stmt);
    }

    if (!expect(p, TOK_RBRACE, NULL) || !expect(p, TOK_END, NULL)) {
        ast_free((ASTNode*)block);
        return NULL;
    }

    return block;
}