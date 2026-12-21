/*
 * Copyright (c) 2026 Emir (QeZzhi) - Qez Project
 * File: ast.c
 * Created: 2026-12-10 11:50
 */

// ============================================================
// ast.c — реализация функций для работы с AST (деревом разбора)
// AST (Abstract Syntax Tree) — это дерево, которое представляет
// Код программы в памяти. Каждый узел — это элемент кода:
// Число, переменная, операция, объявление и т.д.
// ============================================================
//
// ast.c — implementation of functions for working with AST (parse tree)
// AST (Abstract Syntax Tree) is a tree that represents
// Program code in memory. Each node is a code element:
// Number, variable, operation, declaration, etc
// ============================================================

#include "ast.h"        // Подключение заголовочного файла QCC/src/ast/ast.h | Connecting the QCC/src/ast/ast.h header file
#include <stdlib.h>         // Подключение основной библиотеки C для malloc/free | Connecting the C core library for malloc/free
#include "../common/xalloc.h"  // Подключение безопасных аллокаторов (xmalloc, xstrdup) | Connecting safe allocators (xmalloc, xstrdup)

// ------------------------------------------------------------
// ast_string_create — создать узел строкового литерала
// Вход: value — текст строки (например, "Hello")
// Выход: указатель на созданный узел
// ------------------------------------------------------------
ASTNode* ast_string_create(const char* value) { // Создаёт узел строкового литерала из текста value.
    StringNode* node = xmalloc(sizeof(StringNode)); // Выделяем память под структуру StringNode | Allocate memory for StringNode struct
    node->base.type = NODE_STRING;                  // Устанавливаем тип узла — строка | Set node type — string
    node->value = xstrdup(value);                   // Копируем строку в память узла | Copy string into node memory
    return (ASTNode*)node;                          // Возвращаем как базовый указатель ASTNode* | Return as base ASTNode* pointer
} // Завершает создание строкового узла.

ASTNode* ast_char_create(unsigned char value) { // Создаёт узел ASCII-символа.
    CharNode* node = xmalloc(sizeof(CharNode)); // Выделяет память для символьного узла.
    node->base.type = NODE_CHAR; // Помечает базовую часть как символьный литерал.
    node->value = value; // Сохраняет ASCII-код символа.
    return (ASTNode*)node; // Возвращает специализированный узел как общий ASTNode.
} // Завершает создание символьного узла.

// ------------------------------------------------------------
// ast_number_create — создать узел числа
// Вход: value — целое число (например, 42)
// Выход: указатель на созданный узел
// ------------------------------------------------------------
ASTNode* ast_number_create(int value) { // Создаёт узел целочисленного литерала.
    NumberNode* node = xmalloc(sizeof(NumberNode)); // Выделяем память под NumberNode | Allocate memory for NumberNode
    node->base.type = NODE_NUMBER;                  // Тип узла — число | Node type — number
    node->value = value;                            // Сохраняем само значение | Store the actual value
    return (ASTNode*)node;                          // Возвращаем как ASTNode* | Return as ASTNode*
} // Завершает создание узла числа.

ASTNode* ast_float_create(float value) { // Создаёт узел для литерала типа float.
    FloatNode* node = xmalloc(sizeof(FloatNode)); // Выделяет память для полей узла float.
    node->base.type = NODE_FLOAT; // Указывает общий обработчик AST на тип float.
    node->value = value; // Сохраняет переданное значение.
    return (ASTNode*)node; // Возвращает специализированный узел как общий ASTNode.
} // Завершает создание узла float.

ASTNode* ast_double_create(double value) { // Создаёт узел для литерала типа double.
    DoubleNode* node = xmalloc(sizeof(DoubleNode)); // Выделяет память для полей узла double.
    node->base.type = NODE_DOUBLE; // Указывает общий обработчик AST на тип double.
    node->value = value; // Сохраняет переданное значение.
    return (ASTNode*)node; // Возвращает специализированный узел как общий ASTNode.
} // Завершает создание узла double.

ASTNode* ast_long_create(int64_t value) { // Создаёт узел для 64-битного целого литерала.
    LongNode* node = xmalloc(sizeof(LongNode)); // Выделяет память для полей узла long.
    node->base.type = NODE_LONG; // Указывает общий обработчик AST на тип long.
    node->value = value; // Сохраняет целое значение.
    return (ASTNode*)node; // Возвращает специализированный узел как общий ASTNode.
} // Завершает создание узла long.

ASTNode* ast_bool_create(int value) { // Создаёт узел для булева литерала.
    BoolNode* node = xmalloc(sizeof(BoolNode)); // Выделяет память для полей узла bool.
    node->base.type = NODE_BOOL; // Указывает общий обработчик AST на тип bool.
    node->value = value != 0; // Преобразует 0 в false, любое другое значение — в true.
    return (ASTNode*)node; // Возвращает специализированный узел как общий ASTNode.
} // Завершает создание узла bool.

ASTNode* ast_return_create(ASTNode* value, ValueType return_type) { // Создаёт узел оператора возврата.
    ReturnNode* node = xmalloc(sizeof(ReturnNode)); // Выделяет память для выражения возврата.
    node->base.type = NODE_RETURN; // Помечает узел как оператор возврата.
    node->value = value; // Сохраняет выражение, результат которого станет кодом завершения.
    node->return_type = return_type; // Сохраняет тип функции для корректного преобразования результата.
    return (ASTNode*)node; // Возвращает специализированный узел как общий ASTNode.
} // Завершает создание узла return.

// ------------------------------------------------------------
// ast_var_create — создать узел ссылки на переменную
// Вход: name — имя переменной (например, "x")
// Выход: указатель на созданный узел
// ------------------------------------------------------------
ASTNode* ast_var_create(const char* name) { // Создаёт узел ссылки на переменную name.
    VarNode* node = xmalloc(sizeof(VarNode)); // Выделяем память под VarNode | Allocate memory for VarNode
    node->base.type = NODE_VAR;               // Тип узла — переменная | Node type — variable
    node->name = xstrdup(name);               // Копируем имя переменной | Copy variable name
    return (ASTNode*)node;                    // Возвращаем как ASTNode* | Return as ASTNode*
} // Завершает создание узла переменной.

ASTNode* ast_param_create(const char* name, ValueType type) { // Создаёт узел одного параметра функции.
    ParamNode* node = xmalloc(sizeof(ParamNode)); // Выделяет структуру параметра.
    node->base.type = NODE_PARAM; // Помечает узел для безопасного обхода AST.
    node->name = xstrdup(name); // Копирует имя, чтобы узел владел собственными данными.
    node->type = type; // Сохраняет тип для семантической проверки вызова.
    return (ASTNode*)node; // Возвращает параметр через общий интерфейс узлов.
} // Завершает создание параметра.

ASTNode* ast_call_create(const char* name, ASTNode** arguments, ValueType* parameter_types, // Создаёт вызов с его типизированными аргументами.
                         int argument_count, ValueType return_type) { // Принимает число аргументов и тип результата.
    CallNode* node = xmalloc(sizeof(CallNode)); // Выделяет память для узла вызова.
    node->base.type = NODE_CALL; // Помечает узел как вызов для парсера и codegen.
    node->name = xstrdup(name); // Копирует имя, чтобы AST владел строкой.
    node->arguments = arguments; // Передаёт узлу владение выражениями аргументов.
    node->parameter_types = parameter_types; // Сохраняет типы для конверсии при генерации байткода.
    node->argument_count = argument_count; // Запоминает число дочерних выражений.
    node->return_type = return_type; // Сохраняет тип для проверки контекста вызова.
    return (ASTNode*)node; // Возвращает вызов через общий интерфейс AST.
} // Завершает создание вызова функции.

ASTNode* ast_function_create(const char* name, ValueType return_type, ASTNode** parameters, // Создаёт AST-узел определения функции.
                             int parameter_count, ASTNode* body) { // Принимает готовые параметры и блок тела.
    FunctionNode* node = xmalloc(sizeof(FunctionNode)); // Выделяет память для структуры определения.
    node->base.type = NODE_FUNC_DECL; // Помечает узел как объявление функции.
    node->name = xstrdup(name); // Копирует имя, чтобы AST владел строкой.
    node->return_type = return_type; // Сохраняет контракт возвращаемого значения.
    node->parameters = parameters; // Передаёт узлу владение параметрами.
    node->parameter_count = parameter_count; // Сохраняет число параметров функции.
    node->body = body; // Передаёт узлу владение телом функции.
    return (ASTNode*)node; // Возвращает определение через общий интерфейс AST.
} // Завершает создание определения функции.

// ------------------------------------------------------------
// ast_binary_create — создать узел бинарной операции
// Вход: op — оператор ("+", "-", "*", "/"), left и right — операнды
// Выход: указатель на созданный узел
// ------------------------------------------------------------
ASTNode* ast_binary_create(const char* op, ASTNode* left, ASTNode* right) { // Создаёт бинарное выражение из оператора и двух операндов.
    BinaryOpNode* node = xmalloc(sizeof(BinaryOpNode)); // Выделяем память | Allocate memory
    node->base.type = NODE_BINARY_OP;                   // Тип узла — операция | Node type — operation
    node->op = xstrdup(op);                             // Копируем символ оператора | Copy operator symbol
    node->left = left;                                  // Сохраняем левый операнд | Store left operand
    node->right = right;                                // Сохраняем правый операнд | Store right operand
    return (ASTNode*)node;                              // Возвращаем как ASTNode* | Return as ASTNode*
} // Завершает создание узла бинарной операциfи.

ASTNode* ast_unary_create(const char* op, ASTNode* operand) { // Создаёт унарное выражение из оператора и операнда.
    UnaryOpNode* node = xmalloc(sizeof(UnaryOpNode)); // Выделяет структуру унарной операции.
    node->base.type = NODE_UNARY_OP; // Помечает AST-узел как унарную операцию.
    node->op = xstrdup(op); // Копирует оператор на срок жизни AST.
    node->operand = operand; // Передаёт узлу владение операндом.
    return (ASTNode*)node; // Возвращает специализированный узел как общий ASTNode.
} // Завершает создание узла унарной операции.

// ------------------------------------------------------------
// ast_let_create — создать узел объявления переменной (let)
// Вход: name — имя переменной, value — выражение для присвоения
// Выход: указатель на созданный узел
// ------------------------------------------------------------
ASTNode* ast_let_create(const char* name, ValueType type, ASTNode* value) { // Создаёт объявление name типа type со значением value.
    LetNode* node = xmalloc(sizeof(LetNode)); // Выделяем память | Allocate memory
    node->base.type = NODE_LET;               // Тип узла — let | Node type — let
    node->name = xstrdup(name);               // Копируем имя переменной | Copy variable name
    node->type = type;                        // Сохраняем тип переменной | Store variable type
    node->value = value;                      // Сохраняем выражение справа | Store right-hand expression
    return (ASTNode*)node;                    // Возвращаем как ASTNode* | Return as ASTNode*
} // Завершает создание узла объявления.

ASTNode* ast_assign_create(const char* name, ValueType type, ASTNode* value) { // Создаёт узел присваивания переменной.
    AssignNode* node = xmalloc(sizeof(AssignNode)); // Выделяет память для имени и правого выражения.
    node->base.type = NODE_ASSIGN; // Помечает базовую часть как присваивание.
    node->name = xstrdup(name); // Копирует имя переменной, которой присваивается значение.
    node->type = type; // Сохраняет тип для генерации требуемого преобразования.
    node->value = value; // Сохраняет AST правой части как дочерний узел.
    return (ASTNode*)node; // Возвращает специализированный узел как общий ASTNode.
} // Завершает создание узла присваивания.

// ------------------------------------------------------------
// ast_print_create — создать узел вывода (print)
// Вход: value — выражение, которое нужно вывести
// Выход: указатель на созданный узел
// ------------------------------------------------------------
static ASTNode* ast_print_create_with_newline(ASTNode* value, int newline) { // Общий конструктор print и println.
    PrintNode* node = xmalloc(sizeof(PrintNode)); // Выделяет память для инструкции вывода.
    node->base.type = NODE_PRINT; // Помечает узел как инструкцию вывода.
    node->value = value; // Сохраняет выражение, которое нужно вывести.
    node->newline = newline; // Сохраняет флаг переноса строки после вывода.
    return (ASTNode*)node; // Возвращает специализированный узел как общий ASTNode.
} // Завершает общий конструктор вывода.

ASTNode* ast_print_create(ASTNode* value) { // Создаёт узел обычного print.
    return ast_print_create_with_newline(value, 0); // Передаёт флаг, запрещающий автоматический перенос.
} // Завершает создание узла print.

ASTNode* ast_println_create(ASTNode* value) { // Создаёт узел println.
    return ast_print_create_with_newline(value, 1); // Передаёт флаг, включающий перенос строки.
} // Завершает создание узла println.

ASTNode* ast_if_create(ASTNode* condition, ASTNode* then_branch, ASTNode* else_branch) { // Создаёт узел условия if.
    IfNode* node = xmalloc(sizeof(IfNode)); // Выделяет память для условия и двух веток.
    node->base.type = NODE_IF; // Помечает узел как условную инструкцию.
    node->condition = condition; // Сохраняет выражение, определяющее выбранную ветку.
    node->then_branch = then_branch; // Сохраняет блок, выполняемый при истинном условии.
    node->else_branch = else_branch; // Сохраняет ветку else или вложенный if; NULL означает, что else нет.
    return (ASTNode*)node; // Возвращает специализированный узел как общий ASTNode.
} // Завершает создание узла условия.

ASTNode* ast_while_create(ASTNode* condition, ASTNode* body) { // Создаёт узел цикла while.
    WhileNode* node = xmalloc(sizeof(WhileNode)); // Выделяет память для условия и тела цикла.
    node->base.type = NODE_WHILE; // Помечает узел как цикл.
    node->condition = condition; // Сохраняет выражение условия цикла.
    node->body = body; // Сохраняет блок тела цикла.
    return (ASTNode*)node; // Возвращает специализированный узел как общий ASTNode.
} // Завершает создание узла цикла.

ASTNode* ast_break_create(void) { // Создаёт узел break.
    ASTNode* node = xmalloc(sizeof(ASTNode)); // Выделяет память для листового узла управления циклом.
    node->type = NODE_BREAK; // Помечает узел как выход из цикла.
    return node; // Возвращает готовый узел.
} // Завершает создание узла break.

ASTNode* ast_continue_create(void) { // Создаёт узел continue.
    ASTNode* node = xmalloc(sizeof(ASTNode)); // Выделяет память для листового узла управления циклом.
    node->type = NODE_CONTINUE; // Помечает узел как переход к следующей итерации.
    return node; // Возвращает готовый узел.
} // Завершает создание узла continue.

ASTNode* ast_expr_stmt_create(ASTNode* expression) { // Создаёт узел самостоятельного выражения-оператора.
    ExprStmtNode* node = xmalloc(sizeof(ExprStmtNode)); // Выделяет память для выражения и его AST-узла.
    node->base.type = NODE_EXPR_STMT; // Помечает узел как expression statement.
    node->expression = expression; // Сохраняет выражение, результат которого нужно удалить со стека.
    return (ASTNode*)node; // Возвращает специализированный узел как общий ASTNode.
} // Завершает создание узла expression statement.

// ------------------------------------------------------------
// ast_block_create — создать пустой блок операторов
// Выход: указатель на созданный BlockNode
// ------------------------------------------------------------
BlockNode* ast_block_create(void) { // Создаёт пустой список операторов для тела функции или ветки условия.
    BlockNode* block = xmalloc(sizeof(BlockNode)); // Выделяет память для структуры блока.
    block->base.type = NODE_BLOCK; // Помечает базовую часть как узел-блок.
    block->capacity = 8; // Задаёт начальное число мест в массиве операторов.
    block->count = 0; // Указывает, что блок пока пуст.
    block->statements = xmalloc(sizeof(ASTNode*) * (size_t)block->capacity); // Выделяет начальный массив указателей на AST-узлы.
    return block; // Возвращает готовый пустой блок.
} // Завершает создание блока.

// ------------------------------------------------------------
// ast_block_add — добавить оператор в блок
// Вход: block — блок, stmt — добавляемый оператор
// ------------------------------------------------------------
void ast_block_add(BlockNode* block, ASTNode* stmt) { // Добавляет оператор stmt в конец блока.
    if (block->count >= block->capacity) { // Проверяет, заполнен ли массив операторов.
        block->capacity *= 2; // Удваивает вместимость, если свободного места не осталось.
        block->statements = xrealloc(block->statements, // Перевыделяет память под массив новой вместимости.
                                     sizeof(ASTNode*) * (size_t)block->capacity); // Сохраняет прежние элементы и добавляет место.
    } // Завершает проверку необходимости расширить массив.
    block->statements[block->count++] = stmt; // Сохраняет узел и увеличивает число операторов.
} // Завершает добавление оператора в блок.

// ------------------------------------------------------------
// ast_free — рекурсивно освободить память узла и всех его потомков
// Вход: node — узел, который нужно удалить
// ------------------------------------------------------------
void ast_free(ASTNode* node) { // Освобождает узел AST и все ресурсы, которыми он владеет.
    if (!node) return; // Ничего не делает для пустого указателя, чтобы поддерживать рекурсивную очистку.
    
    switch (node->type) { // Выбирает поля для очистки по типу конкретного узла.
        case NODE_STRING: // Обрабатывает узел строкового литерала.
            free(((StringNode*)node)->value); // Освобождает отдельно выделенный текст строки.
            break; // Завершает обработку строкового узла.
        
        case NODE_FLOAT: // Значение float хранится внутри структуры узла.
        case NODE_DOUBLE: // Значение double также хранится внутри структуры.
        case NODE_LONG: // Значение long также не выделяется отдельно.
        case NODE_BOOL: // Значение bool не требует отдельной очистки.
        case NODE_CHAR: // ASCII-код символа хранится внутри структуры узла.
            break; // Для этих узлов достаточно освободить саму структуру ниже.

        case NODE_RETURN: // Обрабатывает выражение оператора return.
            ast_free(((ReturnNode*)node)->value); // Освобождает возвращаемое выражение.
            break; // Завершает обработку return.

        case NODE_PARAM: // Освобождает данные отдельного параметра.
            free(((ParamNode*)node)->name); // Удаляет скопированное имя параметра.
            break; // Завершает обработку параметра.

        case NODE_CALL: { // Освобождает вызов и все принадлежащие ему аргументы.
            CallNode* n = (CallNode*)node; // Получает поля узла вызова.
            free(n->name); // Освобождает копию имени функции.
            for (int i = 0; i < n->argument_count; i++) ast_free(n->arguments[i]); // Рекурсивно освобождает выражения аргументов.
            free(n->arguments); // Освобождает массив указателей аргументов.
            free(n->parameter_types); // Освобождает массив типов параметров.
            break; // Завершает обработку вызова.
        } // Завершает область case вызова.

        case NODE_FUNC_DECL: { // Освобождает определение функции вместе с поддеревьями.
            FunctionNode* n = (FunctionNode*)node; // Получает поля определения.
            free(n->name); // Освобождает копию имени функции.
            for (int i = 0; i < n->parameter_count; i++) ast_free(n->parameters[i]); // Освобождает каждый узел параметра.
            free(n->parameters); // Освобождает массив параметров.
            ast_free(n->body); // Рекурсивно освобождает блок тела.
            break; // Завершает обработку определения.
        } // Завершает область case определения.
        
        case NODE_VAR: // Обрабатывает ссылку на переменную.
            free(((VarNode*)node)->name); // Освобождает скопированное имя переменной.
            break; // Завершает обработку узла переменной.
        
        case NODE_BINARY_OP: { // Обрабатывает бинарное выражение с двумя дочерними узлами.
            BinaryOpNode* n = (BinaryOpNode*)node; // Приводит общий указатель к структуре бинарной операции.
            free(n->op); // Освобождает скопированный знак операции.
            ast_free(n->left); // Рекурсивно освобождает левый операнд и его поддерево.
            ast_free(n->right); // Рекурсивно освобождает правый операнд и его поддерево.
            break; // Завершает обработку бинарного узла.
        } // Завершает отдельную ветку NODE_BINARY_OP.

        case NODE_UNARY_OP: { // Обрабатывает унарное выражение.
            UnaryOpNode* n = (UnaryOpNode*)node; // Приводит указатель к структуре унарной операции.
            free(n->op); // Освобождает копию оператора.
            ast_free(n->operand); // Рекурсивно освобождает операнд.
            break; // Завершает обработку унарного узла.
        } // Завершает отдельную ветку NODE_UNARY_OP.
        
        case NODE_ASSIGN: { // Обрабатывает присваивание переменной.
            AssignNode* n = (AssignNode*)node; // Приводит общий указатель к структуре присваивания.
            free(n->name); // Освобождает скопированное имя переменной.
            ast_free(n->value); // Рекурсивно освобождает AST правой части.
            break; // Завершает обработку узла присваивания.
        } // Завершает отдельную ветку NODE_ASSIGN.
        
        case NODE_LET: { // Обрабатывает объявление с инициализирующим выражением.
            LetNode* n = (LetNode*)node; // Приводит общий указатель к структуре объявления.
            free(n->name); // Освобождает скопированное имя переменной.
            ast_free(n->value); // Рекурсивно освобождает AST инициализатора.
            break; // Завершает обработку объявления.
        } // Завершает отдельную ветку NODE_LET.
        
        case NODE_PRINT: { // Обрабатывает инструкцию print или println.
            PrintNode* n = (PrintNode*)node; // Приводит общий указатель к структуре инструкции вывода.
            ast_free(n->value); // Рекурсивно освобождает выражение, которое печаталось.
            break; // Завершает обработку узла вывода.
        } // Завершает отдельную ветку NODE_PRINT.

        case NODE_IF: { // Обрабатывает условную инструкцию и обе её ветки.
            IfNode* n = (IfNode*)node; // Приводит общий указатель к структуре условия.
            ast_free(n->condition); // Освобождает выражение условия.
            ast_free(n->then_branch); // Освобождает блок, выполняемый при true.
            ast_free(n->else_branch); // Освобождает else-блок или вложенный if; NULL безопасен.
            break; // Завершает обработку условного узла.
        } // Завершает отдельную ветку NODE_IF.

        case NODE_WHILE: { // Обрабатывает условие и тело цикла.
            WhileNode* n = (WhileNode*)node; // Приводит общий указатель к структуре цикла.
            ast_free(n->condition); // Освобождает выражение условия.
            ast_free(n->body); // Освобождает тело цикла.
            break; // Завершает обработку узла цикла.
        } // Завершает отдельную ветку NODE_WHILE.

        case NODE_EXPR_STMT: { // Освобождает выражение самостоятельного оператора.
            ExprStmtNode* n = (ExprStmtNode*)node; // Приводит общий указатель к структуре expression statement.
            ast_free(n->expression); // Рекурсивно освобождает выражение.
            break; // Завершает обработку узла expression statement.
        } // Завершает отдельную ветку NODE_EXPR_STMT.
        
        case NODE_BLOCK: { // Обрабатывает список операторов, принадлежащих блоку.
            BlockNode* n = (BlockNode*)node; // Приводит общий указатель к структуре блока.
            for (int i = 0; i < n->count; i++) { // Перебирает только добавленные в блок узлы.
                ast_free(n->statements[i]); // Освобождает текущий оператор и всё его поддерево.
            } // Завершает перебор операторов блока.
            free(n->statements); // Освобождает массив указателей после очистки его элементов.
            break; // Завершает обработку узла-блока.
        } // Завершает отдельную ветку NODE_BLOCK.
        
        case NODE_NUMBER: // Целое значение хранится прямо в структуре узла.
        default: // Для остальных типов здесь не задана отдельная очистка полей.
            break; // Завершает switch без дополнительной очистки полей.
    } // Завершает выбор очистки по типу узла.
    
    free(node); // Освобождает саму структуру после её полей и дочерних узлов.
} // Завершает рекурсивное освобождение одного узла AST.