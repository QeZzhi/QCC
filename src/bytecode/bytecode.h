/*
 * Copyright (c) 2026 Emir (QeZzhi) - Qez Project
 * File: bytecode.h
 * Created: 2026-12-10 11:50
 */

// ============================================================
// bytecode.h — заголовок байт-кода для QCC
// Здесь описаны типы и функции для работы с байт-кодом.
// bytecode.h — bytecode header for QCC
// This file describes types and functions for working with bytecode.
// ============================================================

#ifndef QCC_BYTECODE_H // Если QCC_BYTECODE_H ещё не определён | If QCC_BYTECODE_H is not defined yet
#define QCC_BYTECODE_H // Определяем QCC_BYTECODE_H | Define QCC_BYTECODE_H

// ------------------------------------------------------------
// OpCode — коды операций байт-кода
// Каждая инструкция имеет свой код операции
// ------------------------------------------------------------
typedef enum { // Перечисление опкодов инструкций VM
    OP_PUSH, // Поместить значение на стек
    OP_LOAD, // Загрузить значение переменной
    OP_STORE, // Сохранить значение в переменную
    OP_ADD, // Сложить два значения
    OP_SUB, // Вычесть два значения
    OP_MUL, // Умножить два значения
    OP_DIV, // Разделить два значения
    OP_PRINT,  // Вывод числа
    OP_PRINT_STR, // Вывод строки
    OP_HALT, // Остановить выполнение
    OP_PUSH_FLOAT, // Поместить значение float
    OP_TO_FLOAT, // Преобразовать значение к float
    OP_PUSH_LONG, // Поместить значение long
    OP_TO_LONG, // Преобразовать значение к long
    OP_PUSH_BOOL, // Поместить булево значение
    OP_TO_BOOL, // Преобразовать значение к bool
    OP_PUSH_DOUBLE, // Поместить значение double
    OP_TO_DOUBLE, // Преобразовать значение к double
    OP_EXIT, // Завершить выполнение с кодом
    OP_NEWLINE, // Вывести перевод строки
    OP_EQ, // Проверить равенство
    OP_GT, // Проверить больше
    OP_LT, // Проверить меньше
    OP_JUMP, // Безусловно перейти к смещению
    OP_JUMP_IF_FALSE, // Перейти, если условие ложно
    OP_PUSH_STRING, // Поместить строку на стек
    OP_PUSH_CHAR, // Поместить ASCII-символ на стек
    OP_POP = 27, // Удалить верхнее значение стека
    OP_NE, // Проверить неравенство
    OP_LE, // Проверить меньше или равно
    OP_GE, // Проверить больше или равно
    OP_AND, // Логическое И
    OP_OR, // Логическое ИЛИ
    OP_NOT, // Логическое НЕ
    OP_NEG, // Унарный минус
    OP_RET, // Вернуться вызывающей функции или завершить main
    OP_CALL, // Вызвать функцию по адресу с числом аргументов
    OP_ENTER, // Создать область локальных переменных кадра
    OP_LEAVE // Освободить локальные переменные текущего кадра
} OpCode; // Завершаем тип перечисления OpCode
// ------------------------------------------------------------
// Instruction — одна инструкция байт-кода
// op — что делать, arg — с чем (число, имя переменной)
// ------------------------------------------------------------
typedef struct { // Структура одной инструкции | Struct of a single instruction
    OpCode op; // Код операции | Operation code
    char* arg; // Аргумент (число или имя переменной) | Argument (number or variable name)
    int operand; // Второй операнд для CALL: число аргументов.
} Instruction; // Конец структуры Instruction | End of Instruction struct

// ------------------------------------------------------------
// Bytecode — весь байт-код программы
// Это массив инструкций + счётчик + ёмкость
// ------------------------------------------------------------
typedef struct { // Структура байт-кода | Bytecode struct
    Instruction* instructions; // Массив инструкций | Array of instructions
    int count; // Сколько инструкций сейчас | Number of instructions now
    int capacity; // Сколько инструкций влезает | How many instructions fit
} Bytecode; // Конец структуры Bytecode | End of Bytecode struct

// ------------------------------------------------------------
// Функции для работы с байт-кодом
// ------------------------------------------------------------

// Создать пустой байт-код | Create empty bytecode
Bytecode* bytecode_create(void); // Создаёт пустую структуру байт-кода

// Добавить инструкцию в байт-код | Add instruction to bytecode
void bytecode_add(Bytecode* bc, OpCode op, const char* arg); // Добавляет инструкцию с необязательным аргументом
void bytecode_add_call(Bytecode* bc, const char* function_name, int argument_count); // Добавляет вызов до разрешения адреса функции.
int bytecode_patch_jump(Bytecode* bc, int instruction_index, int target_index); // Исправить адрес перехода инструкции
int bytecode_patch_call(Bytecode* bc, int instruction_index, int target_index); // Подставляет адрес функции в CALL.

// Освободить память байт-кода | Free bytecode memory
void bytecode_free(Bytecode* bc); // Освобождает байт-код и аргументы инструкций

/* Печатает дизассемблированный байткод в stdout.
   Пока это единственный способ увидеть результат компиляции — VM ещё нет. */
// Печатает байт-код в stdout для отладки | Prints bytecode to stdout for debugging
void bytecode_dump(const Bytecode* bc); // Выводит содержимое байт-кода в stdout

#endif // Конец include guard | End of include guard