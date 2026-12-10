/*
 * Copyright (c) 2026 Emir (QeZzhi) - Qez Project
 * File: codegen.c
 * Created: 2026-12-10 11:50
 */

// ============================================================
// codegen.c — генератор байт-кода для QCC
// Превращает AST (дерево разбора) в байт-код для QezVM.
// codegen.c — bytecode generator for QCC
// Converts AST (parse tree) into bytecode for QezVM.
// ============================================================

#include "codegen.h" // Подключение заголовка codegen | Connecting codegen header

#include <stdio.h>  // fprintf, snprintf | fprintf, snprintf
#include <string.h> // strcmp | strcmp

// 0 — успех, -1 — ошибка (сообщение уже напечатано)
// 0 — success, -1 — error (message already printed)
// ------------------------------------------------------------
// gen_node — рекурсивно генерирует байт-код для одного узла AST
// ------------------------------------------------------------
static int gen_node(Bytecode* bc, const ASTNode* node) { // Генерация байт-кода для узла | Generate bytecode for node
    switch (node->type) { // Смотрим тип узла | Check node type
        
        // ----- Узел-число -----
        case NODE_NUMBER: { // Число | Number
            const NumberNode* n = (const NumberNode*)node; // Приводим к NumberNode | Cast to NumberNode
            char buf[32]; // Буфер для числа | Buffer for number
            snprintf(buf, sizeof(buf), "%d", n->value); // Превращаем число в строку | Convert number to string
            bytecode_add(bc, OP_PUSH, buf); // Добавляем инструкцию PUSH | Add PUSH instruction
            return 0; // Успех | Success
        }

        case NODE_FLOAT: {
            const FloatNode* n = (const FloatNode*)node;
            char buf[32];
            snprintf(buf, sizeof(buf), "%.17g", (double)n->value);
            bytecode_add(bc, OP_PUSH_FLOAT, buf);
            return 0;
        }

        case NODE_DOUBLE: {
            const DoubleNode* n = (const DoubleNode*)node;
            char buf[32];
            snprintf(buf, sizeof(buf), "%.17g", n->value);
            bytecode_add(bc, OP_PUSH_DOUBLE, buf);
            return 0;
        }

        case NODE_LONG: {
            const LongNode* n = (const LongNode*)node;
            char buf[32];
            snprintf(buf, sizeof(buf), "%lld", (long long)n->value);
            bytecode_add(bc, OP_PUSH_LONG, buf);
            return 0;
        }

        case NODE_BOOL: {
            const BoolNode* n = (const BoolNode*)node;
            bytecode_add(bc, OP_PUSH_BOOL, n->value ? "1" : "0");
            return 0;
        }

        case NODE_RETURN: {
            const ReturnNode* n = (const ReturnNode*)node;
            char buf[32];
            snprintf(buf, sizeof(buf), "%d", n->value);
            bytecode_add(bc, OP_EXIT, buf);
            return 0;
        }
        
        case NODE_STRING: {
            const StringNode* n = (const StringNode*)node;
            // Мы просто кладем строку в байткод как аргумент
            bytecode_add(bc, OP_PRINT_STR, n->value);
            return 0;
        }
        
        // ----- Узел-переменная -----
        case NODE_VAR: { // Переменная | Variable
            const VarNode* n = (const VarNode*)node; // Приводим к VarNode | Cast to VarNode
            bytecode_add(bc, OP_LOAD, n->name); // Добавляем инструкцию LOAD | Add LOAD instruction
            return 0; // Успех | Success
        }
        
        // ----- Узел-объявление переменной (let) -----
        case NODE_LET: { // Let | Let
            const LetNode* n = (const LetNode*)node; // Приводим к LetNode | Cast to LetNode
            if (gen_node(bc, n->value) != 0) return -1; // Сначала генерируем выражение справа | First generate right expression
            if (n->type == TYPE_FLOAT) bytecode_add(bc, OP_TO_FLOAT, "");
            if (n->type == TYPE_LONG) bytecode_add(bc, OP_TO_LONG, "");
            if (n->type == TYPE_BOOL) bytecode_add(bc, OP_TO_BOOL, "");
            if (n->type == TYPE_DOUBLE) bytecode_add(bc, OP_TO_DOUBLE, "");
            bytecode_add(bc, OP_STORE, n->name); // Потом сохраняем в переменную | Then store to variable
            return 0; // Успех | Success
        }

        case NODE_ASSIGN: {
            const AssignNode* n = (const AssignNode*)node;
            if (gen_node(bc, n->value) != 0) return -1;
            bytecode_add(bc, OP_STORE, n->name);
            return 0;
        }

        case NODE_BLOCK: {
            const BlockNode* n = (const BlockNode*)node;
            for (int i = 0; i < n->count; i++) {
                if (gen_node(bc, n->statements[i]) != 0) return -1;
            }
            return 0;
        }

        case NODE_IF: {
            const IfNode* n = (const IfNode*)node;
            if (gen_node(bc, n->condition) != 0) return -1;

            int false_jump = bc->count;
            bytecode_add(bc, OP_JUMP_IF_FALSE, "0");
            if (gen_node(bc, n->then_branch) != 0) return -1;

            if (n->else_branch) {
                int end_jump = bc->count;
                bytecode_add(bc, OP_JUMP, "0");
                if (!bytecode_patch_jump(bc, false_jump, bc->count)) {
                    fprintf(stderr, "error: could not patch if branch\n");
                    return -1;
                }
                if (gen_node(bc, n->else_branch) != 0) return -1;
                if (!bytecode_patch_jump(bc, end_jump, bc->count)) {
                    fprintf(stderr, "error: could not patch else branch\n");
                    return -1;
                }
            } else if (!bytecode_patch_jump(bc, false_jump, bc->count)) {
                fprintf(stderr, "error: could not patch if branch\n");
                return -1;
            }
            return 0;
        }
        
        // ----- Узел-вывод (print) -----
        case NODE_PRINT: { // Print | Print
            const PrintNode* n = (const PrintNode*)node; // Приводим к PrintNode | Cast to PrintNode
            if (gen_node(bc, n->value) != 0) return -1; // Генерируем выражение | Generate expression
            
            // Если это была строка, она уже добавила PRINT_STR.
            // Поэтому добавляем OP_PRINT только для чисел/выражений.
            if (n->value->type != NODE_STRING) {
                bytecode_add(bc, OP_PRINT, ""); // Добавляем инструкцию PRINT | Add PRINT instruction
            }
            if (n->newline) {
                bytecode_add(bc, OP_NEWLINE, "");
            }
            return 0; // Успех | Success
        }
        
        // ----- Узел-бинарная операция -----
        case NODE_BINARY_OP: { // Операция | Operation
            const BinaryOpNode* n = (const BinaryOpNode*)node; // Приводим к BinaryOpNode | Cast to BinaryOpNode
            if (gen_node(bc, n->left) != 0) return -1; // Генерируем левый операнд | Generate left operand
            if (gen_node(bc, n->right) != 0) return -1; // Генерируем правый операнд | Generate right operand
            
            OpCode op; // Код операции | Operation code
            if (strcmp(n->op, "+") == 0)       op = OP_ADD; // Сложение | Addition
            else if (strcmp(n->op, "-") == 0)  op = OP_SUB; // Вычитание | Subtraction
            else if (strcmp(n->op, "*") == 0)  op = OP_MUL; // Умножение | Multiplication
            else if (strcmp(n->op, "/") == 0)  op = OP_DIV; // Деление | Division
            else if (strcmp(n->op, "==") == 0) op = OP_EQ;
            else if (strcmp(n->op, ">") == 0)  op = OP_GT;
            else if (strcmp(n->op, "<") == 0)  op = OP_LT;
            else { // Неизвестный оператор | Unknown operator
                fprintf(stderr, "error: unknown binary operator '%s'\n", n->op); // Вывод ошибки | Print error
                return -1; // Ошибка | Error
            }
            bytecode_add(bc, op, ""); // Добавляем инструкцию операции | Add operation instruction
            return 0; // Успех | Success
        }
        
        // ----- Неизвестный узел -----
        default: // По умолчанию | Default
            fprintf(stderr, "error: codegen cannot handle node type %d\n", (int)node->type); // Вывод ошибки | Print error
            return -1; // Ошибка | Error
    }
}

// ------------------------------------------------------------
// codegen_generate — генерирует байт-код для всего блока
// ------------------------------------------------------------
Bytecode* codegen_generate(BlockNode* block) { // Генерация байт-кода для блока | Generate bytecode for block
    Bytecode* bc = bytecode_create(); // Создаём пустой байт-код | Create empty bytecode
    
    for (int i = 0; i < block->count; i++) { // Проходим по всем операторам | Loop over all statements
        if (gen_node(bc, block->statements[i]) != 0) { // Генерируем байт-код для оператора | Generate bytecode for statement
            bytecode_free(bc); // Если ошибка — освобождаем память | If error — free memory
            return NULL; // Возвращаем NULL | Return NULL
        }
    }
    
    if (block->count == 0 ||
        block->statements[block->count - 1]->type != NODE_RETURN) {
        bytecode_add(bc, OP_EXIT, "0"); // Возврат по умолчанию из main | Default return from main
    }
    return bc; // Возвращаем готовый байт-код | Return ready bytecode
}