/*
 * Copyright (c) 2026 Emir (QeZzhi) - Qez Project
 * File: parser.h
 * Created: 2026-12-10 11:30
 */

// ============================================================
// parser.h — заголовок синтаксического анализатора для QCC
// Парсер превращает список токенов в AST (дерево разбора).
// parser.h — parser header for QCC
// Parser converts a list of tokens into an AST (parse tree).
// ============================================================

#ifndef QCC_PARSER_H // Если QCC_PARSER_H ещё не определён | If QCC_PARSER_H is not defined yet
#define QCC_PARSER_H // Определяем QCC_PARSER_H | Define QCC_PARSER_H

#include "../ast/ast.h"        // Нужны типы AST (BlockNode, ASTNode) | Need AST types (BlockNode, ASTNode)
#include "../lexer/token.h"    // Нужны типы Token и TokenType | Need Token and TokenType types

typedef struct {
    char* name;
    char* storage_name;
    ValueType type;
    int scope_depth;
    int initialized;
} ParserSymbol;

typedef struct { // Описывает сигнатуру функции, доступную семантическому анализу.
    char* name; // Хранит имя для поиска вызовов и определения.
    ValueType return_type; // Задаёт проверяемый тип результата.
    ValueType* parameter_types; // Хранит типы аргументов в порядке объявления.
    int parameter_count; // Определяет ожидаемое количество аргументов.
    int defined; // Отличает собранную сигнатуру от реально найденного тела.
} ParserFunction; // Представляет одну функцию исходного файла.

// ------------------------------------------------------------
// Parser — структура парсера
// Хранит массив токенов, позицию и флаг ошибки
// ------------------------------------------------------------
typedef struct { // Структура парсера | Parser struct
    Token* toks; // Массив токенов от лексера | Token array from lexer
    int count; // Количество токенов | Token count
    int pos; // Текущая позиция в массиве | Current position in array
    int had_error; // 1, если парсер уже сообщил об ошибке | 1 if parser already reported an error
    int loop_depth; // Глубина вложенности циклов для проверки break и continue
    ParserSymbol* symbols; // Известные объявления для определения типов выражений
    int symbol_count; // Число сохранённых символов
    int symbol_capacity; // Ёмкость массива символов
    int scope_depth; // Текущая глубина области видимости
    unsigned int next_symbol_id; // Уникальный суффикс для затенённых переменных
    ParserFunction* functions; // Сигнатуры, собранные до разбора тел функций.
    int function_count; // Считает сигнатуры, зарегистрированные для текущего файла.
    int function_capacity; // Хранит выделенную ёмкость массива сигнатур.
    ValueType current_return_type; // Тип результата текущего определения функции.
    const char* current_function_name; // Даёт диагностикам имя функции в разборе её тела.
} Parser; // Конец структуры Parser | End of Parser struct

// ------------------------------------------------------------
// Функции для работы с парсером
// ------------------------------------------------------------

// Создать парсер для массива токенов | Create parser for token array
Parser* parser_create(Token* tokens, int count); // Создаёт парсер для списка токенов

// Освободить память парсера | Free parser memory
void parser_destroy(Parser* parser); // Освобождает память парсера

/* Возвращает NULL при синтаксической ошибке: сообщение уже напечатано
   в stderr, процесс не завершается. */
// Returns NULL on syntax error: message already printed
// to stderr, process does not exit.
// Разобрать весь исходник в блок AST | Parse entire source into AST block
BlockNode* parser_parse(Parser* parser); // Разбирает исходник в корневой блок AST

#endif // Конец include guard | End of include guard