/*
 * Copyright (c) 2026 Emir (QeZzhi) - Qez Project
 * File: token.h
 * Created: 2026-12-10 11:50
 */

// ============================================================
// token.h — заголовок токенов для QCC
// Токен — это минимальная единица кода (число, имя, оператор).
// token.h — token header for QCC
// Token is the smallest unit of code (number, identifier, operator).
// ============================================================

#ifndef QCC_TOKEN_H // Если QCC_TOKEN_H ещё не определён | If QCC_TOKEN_H is not defined yet
#define QCC_TOKEN_H // Определяем QCC_TOKEN_H | Define QCC_TOKEN_H

// ------------------------------------------------------------
// TokenType — типы токенов
// Каждый токен имеет свой тип (число, имя, оператор)
// ------------------------------------------------------------
typedef enum { // Перечисление типов лексических токенов
    TOK_LET, // Ключевое слово объявления переменной
    TOK_INT, // Целочисленный тип int
    TOK_SHORT, // Целочисленный тип short
    TOK_FLOAT, // Вещественный тип float
    TOK_LONG, // Целочисленный тип long
    TOK_DOUBLE, // Вещественный тип double
    TOK_STRING_TYPE, // Тип строковой переменной
    TOK_CHAR_TYPE, // Тип символьной переменной
    TOK_VOID, // Тип без возвращаемого значения
    TOK_RETURN, // Оператор возврата из функции
    TOK_BOOL, // Логический тип bool
    TOK_TRUE, // Логическое значение истина
    TOK_FALSE, // Логическое значение ложь
    TOK_IDENT, // Имя переменной или функции
    TOK_NUMBER, // Числовой литерал
    TOK_STRING, // Строковый литерал
    TOK_CHAR_LITERAL, // ASCII-символ в одинарных кавычках
    TOK_ASSIGN, // Оператор присваивания
    TOK_EQUAL_EQUAL, // Оператор проверки равенства
    TOK_NOT_EQUAL, // Оператор проверки неравенства
    TOK_GREATER, // Оператор больше
    TOK_GREATER_EQUAL, // Оператор больше или равно
    TOK_LESS, // Оператор меньше
    TOK_LESS_EQUAL, // Оператор меньше или равно
    TOK_AND, // Логическое И
    TOK_OR, // Логическое ИЛИ
    TOK_NOT, // Логическое НЕ
    TOK_PLUS, // Оператор сложения
    TOK_MINUS, // Оператор вычитания
    TOK_UMINUS, // Унарный минус, классифицируется парсером
    TOK_STAR, // Оператор умножения
    TOK_SLASH, // Оператор деления
    TOK_PLUS_ASSIGN, // Присваивание с сложением
    TOK_MINUS_ASSIGN, // Присваивание с вычитанием
    TOK_STAR_ASSIGN, // Присваивание с умножением
    TOK_SLASH_ASSIGN, // Присваивание с делением
    TOK_LPAREN, // Левая круглая скобка
    TOK_RPAREN, // Правая круглая скобка
    TOK_PRINT, // Вывод без перевода строки
    TOK_PRINTLN, // Вывод с переводом строки
    TOK_IF, // Условный оператор
    TOK_ELSE, // Альтернативная ветка условия
    TOK_WHILE, // Цикл с предусловием
    TOK_BREAK, // Немедленный выход из цикла
    TOK_CONTINUE, // Переход к следующей проверке цикла
    TOK_LBRACE, // Левая фигурная скобка
    TOK_RBRACE, // Правая фигурная скобка
    TOK_SEMICOLON, // Разделитель конца оператора
    TOK_COMMA, // Разделитель элементов списка
    TOK_END // Маркер конца входного текста
} TokenType; // Конец перечисления типов токенов

// ------------------------------------------------------------
// Token — один токен
// type — что это, value — текст, line — строка в исходнике
// ------------------------------------------------------------
typedef struct { // Структура токена | Token struct
    TokenType type; // Тип токена | Token type
    char* value; /* владеемая копия лексемы, может быть NULL */ // Owned copy of lexeme, may be NULL
    int line; // Номер строки в исходнике | Line number in source
} Token; // Конец структуры Token | End of Token struct

/* Имя типа токена для сообщений об ошибках ("';'", "identifier", ...). */
// Token type name for error messages ("';'", "identifier", ...).
// Вернуть читаемое имя типа токена | Return human-readable token type name
const char* token_type_name(TokenType type); // Возвращает читаемое имя типа токена

// Освободить память одного токена | Free memory of a single token
void token_free(Token* token); // Освобождает память значения одного токена

// Освободить память массива токенов | Free memory of token array
void tokens_free(Token* tokens, int count); // Освобождает массив токенов целиком

#endif // Конец include guard | End of include guard