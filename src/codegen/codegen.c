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
#include <stdlib.h> // free | free
#include "../common/xalloc.h" // xrealloc | xrealloc

typedef struct LoopContext { // Контекст переходов для текущего вложенного цикла.
    int continue_target; // Адрес начала проверки условия для continue.
    int* break_jumps; // Индексы переходов, которые выходят из этого цикла.
    int break_count; // Число отложенных переходов break.
    int break_capacity; // Выделенная ёмкость списка переходов break.
} LoopContext; // Контекст управления циклом.

static void loop_add_break(LoopContext* loop, int jump_index) { // Сохраняет переход break до определения конца цикла.
    if (loop->break_count >= loop->break_capacity) { // Проверяет, осталось ли место в списке.
        loop->break_capacity = loop->break_capacity ? loop->break_capacity * 2 : 4; // Увеличивает список по мере необходимости.
        loop->break_jumps = xrealloc(loop->break_jumps,
                                     sizeof(int) * (size_t)loop->break_capacity); // Выделяет место для новых переходов.
    } // Завершает проверку ёмкости списка.
    loop->break_jumps[loop->break_count++] = jump_index; // Добавляет индекс перехода к списку.
} // Завершает сохранение перехода break.

// 0 — успех, -1 — ошибка (сообщение уже напечатано)
// 0 — success, -1 — error (message already printed)
// ------------------------------------------------------------
// gen_node — рекурсивно генерирует байт-код для одного узла AST
// ------------------------------------------------------------
static int gen_node(Bytecode* bc, const ASTNode* node, LoopContext* loop) { // Генерация байт-кода с контекстом цикла
    switch (node->type) { // Смотрим тип узла | Check node type
        
        // ----- Узел-число -----
        case NODE_NUMBER: { // Число | Number
            const NumberNode* n = (const NumberNode*)node; // Приводим к NumberNode | Cast to NumberNode
            char buf[32]; // Буфер для числа | Buffer for number
            snprintf(buf, sizeof(buf), "%d", n->value); // Превращаем число в строку | Convert number to string
            bytecode_add(bc, OP_PUSH, buf); // Добавляем инструкцию PUSH | Add PUSH instruction
            return 0; // Успех | Success
        } // Завершаем ветку обработки узла-числа

        case NODE_FLOAT: { // Обрабатываем узел числа с одинарной точностью
            const FloatNode* n = (const FloatNode*)node; // Получаем данные узла FLOAT
            char buf[32]; // Резервируем текстовый буфер для значения
            snprintf(buf, sizeof(buf), "%.17g", (double)n->value); // Форматируем значение float
            bytecode_add(bc, OP_PUSH_FLOAT, buf); // Помещаем float в стек байт-кода
            return 0; // Сообщаем об успешной генерации
        } // Завершаем ветку обработки узла float

        case NODE_DOUBLE: { // Обрабатываем узел числа двойной точности
            const DoubleNode* n = (const DoubleNode*)node; // Получаем данные узла DOUBLE
            char buf[32]; // Резервируем текстовый буфер для значения
            snprintf(buf, sizeof(buf), "%.17g", n->value); // Форматируем значение double
            bytecode_add(bc, OP_PUSH_DOUBLE, buf); // Помещаем double в стек байт-кода
            return 0; // Сообщаем об успешной генерации
        } // Завершаем ветку обработки узла double

        case NODE_LONG: { // Обрабатываем узел 64-битного целого
            const LongNode* n = (const LongNode*)node; // Получаем данные узла LONG
            char buf[32]; // Резервируем текстовый буфер для значения
            snprintf(buf, sizeof(buf), "%lld", (long long)n->value); // Форматируем 64-битное целое
            bytecode_add(bc, OP_PUSH_LONG, buf); // Помещаем long в стек байт-кода
            return 0; // Сообщаем об успешной генерации
        } // Завершаем ветку обработки узла long

        case NODE_BOOL: { // Обрабатываем булев узел
            const BoolNode* n = (const BoolNode*)node; // Получаем данные узла BOOL
            bytecode_add(bc, OP_PUSH_BOOL, n->value ? "1" : "0"); // Кодируем булево значение как 1 или 0
            return 0; // Сообщаем об успешной генерации
        } // Завершаем ветку обработки узла bool

        case NODE_RETURN: { // Обрабатываем узел возврата
            const ReturnNode* n = (const ReturnNode*)node; // Получаем код возврата узла
            char buf[32]; // Резервируем буфер для кода возврата
            snprintf(buf, sizeof(buf), "%d", n->value); // Преобразуем код возврата в текст
            bytecode_add(bc, OP_EXIT, buf); // Добавляем инструкцию завершения
            return 0; // Сообщаем об успешной генерации
        } // Завершаем ветку обработки узла возврата
        
        case NODE_STRING: { // Обрабатываем узел строкового литерала
            const StringNode* n = (const StringNode*)node; // Получаем данные строкового узла
            bytecode_add(bc, OP_PUSH_STRING, n->value); // Помещает строковое значение на стек
            return 0; // Сообщает об успешной генерации
        } // Завершает ветку обработки строки

        case NODE_CHAR: { // Обрабатывает ASCII-символ
            const CharNode* n = (const CharNode*)node; // Получает данные символьного узла
            char value[4]; // Резервирует буфер для десятичного ASCII-кода
            snprintf(value, sizeof(value), "%u", (unsigned int)n->value); // Преобразует код символа в текст
            bytecode_add(bc, OP_PUSH_CHAR, value); // Помещает символ на стек
            return 0; // Сообщаем об успешной генерации
        } // Завершает ветку обработки символа
        
        // ----- Узел-переменная -----
        case NODE_VAR: { // Переменная | Variable
            const VarNode* n = (const VarNode*)node; // Приводим к VarNode | Cast to VarNode
            bytecode_add(bc, OP_LOAD, n->name); // Добавляем инструкцию LOAD | Add LOAD instruction
            return 0; // Успех | Success
        } // Завершаем ветку обработки вывода строки
        
        // ----- Узел-объявление переменной (let) -----
        case NODE_LET: { // Let | Let
            const LetNode* n = (const LetNode*)node; // Приводим к LetNode | Cast to LetNode
            if (gen_node(bc, n->value, loop) != 0) return -1; // Сначала генерируем выражение справа | First generate right expression
            if (n->type == TYPE_FLOAT) bytecode_add(bc, OP_TO_FLOAT, ""); // Приводим значение к float
            if (n->type == TYPE_LONG) bytecode_add(bc, OP_TO_LONG, ""); // Приводим значение к long
            if (n->type == TYPE_BOOL) bytecode_add(bc, OP_TO_BOOL, ""); // Приводим значение к bool
            if (n->type == TYPE_DOUBLE) bytecode_add(bc, OP_TO_DOUBLE, ""); // Приводим значение к double
            bytecode_add(bc, OP_STORE, n->name); // Потом сохраняем в переменную | Then store to variable
            return 0; // Успех | Success
        } // Завершаем ветку объявления переменной

        case NODE_ASSIGN: { // Обрабатываем узел присваивания
            const AssignNode* n = (const AssignNode*)node; // Получаем данные узла присваивания
            if (gen_node(bc, n->value, loop) != 0) return -1; // Генерируем новое значение или прерываемся при ошибке
            bytecode_add(bc, OP_STORE, n->name); // Сохраняем значение в указанную переменную
            return 0; // Сообщаем об успешной генерации
        } // Завершаем ветку присваивания

        case NODE_BLOCK: { // Обрабатываем узел блока операторов
            const BlockNode* n = (const BlockNode*)node; // Получаем данные блока операторов
            for (int i = 0; i < n->count; i++) { // Перебираем все операторы блока
                if (gen_node(bc, n->statements[i], loop) != 0) return -1; // Генерируем оператор или прерываемся при ошибке
            } // Завершаем перебор операторов блока
            return 0; // Сообщаем об успешной генерации блока
        } // Завершаем ветку блока

        case NODE_IF: { // Обрабатываем узел условного оператора
            const IfNode* n = (const IfNode*)node; // Получаем данные условного узла
            if (gen_node(bc, n->condition, loop) != 0) return -1; // Генерируем вычисление условия

            int false_jump = bc->count; // Запоминаем место перехода при ложном условии
            bytecode_add(bc, OP_JUMP_IF_FALSE, "0"); // Добавляем временный условный переход
            if (gen_node(bc, n->then_branch, loop) != 0) return -1; // Генерируем ветку при истинном условии

            if (n->else_branch) { // Есть ветка else
                int end_jump = bc->count; // Запоминаем место перехода после ветки then
                bytecode_add(bc, OP_JUMP, "0"); // Добавляем временный переход к концу if
                if (!bytecode_patch_jump(bc, false_jump, bc->count)) {
                    fprintf(stderr, "error: could not patch if branch\n"); // Сообщаем об ошибке исправления перехода
                    return -1; // Прерываем генерацию
                } // Завершаем проверку исправления перехода ветки if
                if (gen_node(bc, n->else_branch, loop) != 0) return -1; // Генерируем ветку else
                if (!bytecode_patch_jump(bc, end_jump, bc->count)) {
                    fprintf(stderr, "error: could not patch else branch\n"); // Сообщаем об ошибке исправления перехода else
                    return -1; // Прерываем генерацию
                } // Завершаем проверку исправления перехода ветки else
            } else if (!bytecode_patch_jump(bc, false_jump, bc->count)) { // Исправляем переход при отсутствии ветки else
                fprintf(stderr, "error: could not patch if branch\n"); // Сообщаем об ошибке исправления ветки if
                return -1; // Прерываем генерацию
            } // Завершаем ветку исправления перехода без else
            return 0; // Сообщаем об успешной генерации условного узла
        } // Завершаем ветку обработки if

        case NODE_WHILE: { // Генерирует цикл с проверкой условия перед итерацией.
            const WhileNode* n = (const WhileNode*)node; // Получает условие и тело цикла.
            int loop_start = bc->count; // Запоминает адрес повторной проверки условия.
            if (gen_node(bc, n->condition, loop) != 0) return -1; // Вычисляет условие на каждой итерации.

            int false_jump = bc->count; // Запоминает переход для выхода при ложном условии.
            bytecode_add(bc, OP_JUMP_IF_FALSE, "0"); // Временно оставляет адрес выхода незаполненным.

            LoopContext current = {loop_start, NULL, 0, 0}; // Устанавливает контекст переходов этого цикла.
            if (gen_node(bc, n->body, &current) != 0) { // Генерирует тело с контекстом текущего цикла.
                free(current.break_jumps); // Освобождает список переходов при ошибке.
                return -1; // Прерывает генерацию.
            } // Завершает генерацию тела.

            bytecode_add(bc, OP_JUMP, "0"); // Добавляет обратный переход для следующей итерации.
            if (!bytecode_patch_jump(bc, bc->count - 1, loop_start)) { // Устанавливает адрес проверки условия.
                fprintf(stderr, "error: could not patch while loop\n"); // Сообщает об ошибке адреса цикла.
                free(current.break_jumps); // Освобождает список переходов.
                return -1; // Прерывает генерацию.
            } // Завершает исправление обратного перехода.

            int loop_end = bc->count; // Запоминает первую инструкцию после цикла.
            if (!bytecode_patch_jump(bc, false_jump, loop_end)) { // Направляет ложное условие за цикл.
                fprintf(stderr, "error: could not patch while condition\n"); // Сообщает об ошибке условия цикла.
                free(current.break_jumps); // Освобождает список переходов.
                return -1; // Прерывает генерацию.
            } // Завершает исправление условного перехода.
            for (int i = 0; i < current.break_count; i++) { // Исправляет все break текущего цикла.
                if (!bytecode_patch_jump(bc, current.break_jumps[i], loop_end)) { // Направляет break за цикл.
                    fprintf(stderr, "error: could not patch break\n"); // Сообщает об ошибке адреса break.
                    free(current.break_jumps); // Освобождает список переходов.
                    return -1; // Прерывает генерацию.
                } // Завершает исправление одного break.
            } // Завершает исправление всех переходов break.
            free(current.break_jumps); // Освобождает список после исправления адресов.
            return 0; // Сообщает об успешной генерации цикла.
        } // Завершает обработку while.

        case NODE_BREAK: { // Генерирует выход из ближайшего цикла.
            if (!loop) { // Защищает генератор от некорректного AST.
                fprintf(stderr, "error: break outside loop\n"); // Сообщает об отсутствии цикла.
                return -1; // Прерывает генерацию.
            } // Завершает проверку контекста цикла.
            int jump = bc->count; // Запоминает индекс будущего перехода.
            bytecode_add(bc, OP_JUMP, "0"); // Создаёт переход, адрес которого задаст конец цикла.
            loop_add_break(loop, jump); // Сохраняет переход в ближайшем цикле.
            return 0; // Сообщает об успешной генерации.
        } // Завершает обработку break.

        case NODE_CONTINUE: { // Генерирует переход к проверке условия ближайшего цикла.
            if (!loop) { // Защищает генератор от некорректного AST.
                fprintf(stderr, "error: continue outside loop\n"); // Сообщает об отсутствии цикла.
                return -1; // Прерывает генерацию.
            } // Завершает проверку контекста цикла.
            char target[32]; // Резервирует текстовый буфер адреса проверки.
            snprintf(target, sizeof(target), "%d", loop->continue_target); // Направляет переход на повторную проверку условия.
            bytecode_add(bc, OP_JUMP, target); // Возвращает управление на проверку условия.
            return 0; // Сообщает об успешной генерации.
        } // Завершает обработку continue.

        case NODE_EXPR_STMT: { // Генерирует выражение-оператор с удалением его результата со стека.
            const ExprStmtNode* n = (const ExprStmtNode*)node; // Получает выражение из узла оператора.
            if (gen_node(bc, n->expression, loop) != 0) return -1; // Генерирует выражение.
            bytecode_add(bc, OP_POP, ""); // Не оставляет неиспользуемое значение на стеке.
            return 0; // Сообщает об успешной генерации оператора.
        } // Завершает обработку expression statement.
        
        // ----- Узел-вывод (print) -----
        case NODE_PRINT: { // Print | Print
            const PrintNode* n = (const PrintNode*)node; // Приводим к PrintNode | Cast to PrintNode
            if (gen_node(bc, n->value, loop) != 0) return -1; // Генерируем выражение | Generate expression
            
            bytecode_add(bc, OP_PRINT, ""); // Выводит верхнее значение стека любого поддерживаемого типа
            if (n->newline) {
                bytecode_add(bc, OP_NEWLINE, ""); // Добавляем инструкцию перевода строки
            } // Завершаем условие перевода строки
            return 0; // Успех | Success
        } // Завершаем ветку обработки вывода
        
        // ----- Узел-бинарная операция -----
        case NODE_BINARY_OP: { // Операция | Operation
            const BinaryOpNode* n = (const BinaryOpNode*)node; // Приводим к BinaryOpNode | Cast to BinaryOpNode
            if (strcmp(n->op, "&&") == 0 || strcmp(n->op, "||") == 0) { // Логические операторы вычисляют правую часть по необходимости.
                if (gen_node(bc, n->left, loop) != 0) return -1; // Сначала проверяет левый операнд.
                int branch = bc->count; // Запоминает переход по значению левого операнда.
                bytecode_add(bc, OP_JUMP_IF_FALSE, "0"); // Условный переход потребляет значение условия.

                if (strcmp(n->op, "&&") == 0) { // При false для И результат уже известен.
                    if (gen_node(bc, n->right, loop) != 0) return -1; // Вычисляет правый операнд только при true.
                    bytecode_add(bc, OP_NOT, ""); // Нормализует правую часть к bool через инверсию.
                    bytecode_add(bc, OP_NOT, ""); // Восстанавливает truthiness как bool.
                    int end_jump = bc->count; // Запоминает переход мимо false-ветки.
                    bytecode_add(bc, OP_JUMP, "0"); // Перепрыгивает через результат false.
                    int false_label = bc->count; // Адрес результата short-circuit false.
                    bytecode_add(bc, OP_PUSH_BOOL, "0"); // Возвращает каноническое false.
                    if (!bytecode_patch_jump(bc, branch, false_label) ||
                        !bytecode_patch_jump(bc, end_jump, bc->count)) {
                        fprintf(stderr, "error: could not patch logical AND\n"); // Сообщает о неверном переходе.
                        return -1; // Прерывает генерацию.
                    }
                } else { // При true для ИЛИ вычисление завершается без правого операнда.
                    bytecode_add(bc, OP_PUSH_BOOL, "1"); // Возвращает каноническое true.
                    int end_jump = bc->count; // Запоминает переход мимо правой ветки.
                    bytecode_add(bc, OP_JUMP, "0"); // Пропускает правый операнд.
                    int right_label = bc->count; // Адрес вычисления правой части при false слева.
                    if (!bytecode_patch_jump(bc, branch, right_label)) {
                        fprintf(stderr, "error: could not patch logical OR\n"); // Сообщает о неверном условном переходе.
                        return -1; // Прерывает генерацию.
                    }
                    if (gen_node(bc, n->right, loop) != 0) return -1; // Вычисляет правую часть только при false.
                    bytecode_add(bc, OP_NOT, ""); // Нормализует правую часть к bool через инверсию.
                    bytecode_add(bc, OP_NOT, ""); // Восстанавливает truthiness как bool.
                    if (!bytecode_patch_jump(bc, end_jump, bc->count)) {
                        fprintf(stderr, "error: could not patch logical OR end\n"); // Сообщает о неверном переходе в конец.
                        return -1; // Прерывает генерацию.
                    }
                }
                return 0; // Возвращает результат короткого вычисления.
            }
            if (gen_node(bc, n->left, loop) != 0) return -1; // Генерируем левый операнд | Generate left operand
            if (gen_node(bc, n->right, loop) != 0) return -1; // Генерируем правый операнд | Generate right operand
            
            OpCode op; // Код операции | Operation code
            if (strcmp(n->op, "+") == 0)       op = OP_ADD; // Сложение | Addition
            else if (strcmp(n->op, "-") == 0)  op = OP_SUB; // Вычитание | Subtraction
            else if (strcmp(n->op, "*") == 0)  op = OP_MUL; // Умножение | Multiplication
            else if (strcmp(n->op, "/") == 0)  op = OP_DIV; // Деление | Division
            else if (strcmp(n->op, "==") == 0) op = OP_EQ; // Сопоставляем оператор равенства
            else if (strcmp(n->op, "!=") == 0) op = OP_NE; // Сопоставляем оператор неравенства
            else if (strcmp(n->op, ">") == 0)  op = OP_GT; // Сопоставляем оператор больше
            else if (strcmp(n->op, ">=") == 0) op = OP_GE; // Сопоставляем оператор больше или равно
            else if (strcmp(n->op, "<") == 0)  op = OP_LT; // Сопоставляем оператор меньше
            else if (strcmp(n->op, "<=") == 0) op = OP_LE; // Сопоставляем оператор меньше или равно
            else if (strcmp(n->op, "&&") == 0) op = OP_AND; // Сопоставляем логическое И
            else if (strcmp(n->op, "||") == 0) op = OP_OR; // Сопоставляем логическое ИЛИ
            else { // Неизвестный оператор | Unknown operator
                fprintf(stderr, "error: unknown binary operator '%s'\n", n->op); // Вывод ошибки | Print error
                return -1; // Ошибка | Error
            } // Завершаем проверку известных операторов
            bytecode_add(bc, op, ""); // Добавляем инструкцию операции | Add operation instruction
            return 0; // Успех | Success
        } // Завершаем ветку бинарной операции

        case NODE_UNARY_OP: { // Генерирует логическое НЕ или унарный минус.
            const UnaryOpNode* n = (const UnaryOpNode*)node; // Получает оператор и операнд.
            if (gen_node(bc, n->operand, loop) != 0) return -1; // Сначала вычисляет операнд.
            if (strcmp(n->op, "!") == 0) bytecode_add(bc, OP_NOT, ""); // Инвертирует truthiness операнда.
            else if (strcmp(n->op, "u-") == 0) bytecode_add(bc, OP_NEG, ""); // Меняет знак числового операнда.
            else {
                fprintf(stderr, "error: unknown unary operator '%s'\n", n->op); // Сообщает о неизвестном операторе.
                return -1; // Прерывает генерацию.
            }
            return 0; // Сообщает об успешной генерации унарного выражения.
        } // Завершает обработку унарной операции.
        
        // ----- Неизвестный узел -----
        default: // По умолчанию | Default
            fprintf(stderr, "error: codegen cannot handle node type %d\n", (int)node->type); // Вывод ошибки | Print error
            return -1; // Ошибка | Error
    } // Завершаем выбор типа AST-узла
} // Завершаем рекурсивную генерацию узла

// ------------------------------------------------------------
// codegen_generate — генерирует байт-код для всего блока
// ------------------------------------------------------------
Bytecode* codegen_generate(BlockNode* block) { // Генерация байт-кода для блока | Generate bytecode for block
    Bytecode* bc = bytecode_create(); // Создаём пустой байт-код | Create empty bytecode
    
    for (int i = 0; i < block->count; i++) { // Проходим по всем операторам | Loop over all statements
        if (gen_node(bc, block->statements[i], NULL) != 0) { // Генерируем байт-код для оператора | Generate bytecode for statement
            bytecode_free(bc); // Если ошибка — освобождаем память | If error — free memory
            return NULL; // Возвращаем NULL | Return NULL
        } // Завершаем ветку ошибки генерации оператора
    } // Завершаем перебор операторов блока
    
    if (block->count == 0 || // Блок не содержит операторов
        block->statements[block->count - 1]->type != NODE_RETURN) { // Последний оператор не является возвратом
        bytecode_add(bc, OP_EXIT, "0"); // Возврат по умолчанию из main | Default return from main
    } // Завершаем проверку наличия явного возврата
    return bc; // Возвращаем готовый байт-код | Return ready bytecode
} // Завершаем генерацию байт-кода всего блока