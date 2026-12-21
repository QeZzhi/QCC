/*
 * Copyright (c) 2026 Emir (QeZzhi) - Qez Project
 * File: bytecode.c
 * Created: 2026-12-10 11:50
 */

// ============================================================
// bytecode.c — реализация байт-кода для QCC
// Байт-код — это список инструкций для QezVM (PUSH, ADD, PRINT и т.д.)
// bytecode.c — implementation of bytecode for QCC
// Bytecode is a list of instructions for QezVM (PUSH, ADD, PRINT, etc.)
// ============================================================


#include "bytecode.h" // Подключение заголовка байт-кода | Connecting bytecode header
#include <stdio.h>  // printf для отладки | printf for debugging
#include <stdlib.h> // free для освобождения памяти | free for memory release
#include "../common/xalloc.h" // xmalloc, xrealloc, xstrdup | xmalloc, xrealloc, xstrdup

#define BYTECODE_INITIAL_CAPACITY 16 // Начальная ёмкость массива инструкций | Initial instruction array capacity

// ------------------------------------------------------------
// bytecode_create — создать пустой байт-код
// ------------------------------------------------------------
Bytecode* bytecode_create(void) { // Функция создания байт-кода | Function to create bytecode
    Bytecode* bc = xmalloc(sizeof(Bytecode)); // Выделяем память под структуру Bytecode | Allocate memory for Bytecode struct
    bc->capacity = BYTECODE_INITIAL_CAPACITY; // Устанавливаем начальную ёмкость — 16 | Set initial capacity — 16
    bc->count = 0; // Инструкций пока нет | No instructions yet
    bc->instructions = xmalloc(sizeof(Instruction) * (size_t)bc->capacity); // Выделяем память под массив инструкций | Allocate memory for instruction array
    return bc; // Возвращаем указатель на байт-код | Return pointer to bytecode
} // Скобка закрывающая тело функции bytecode_create | Bracket covering the body of the function bytecode_create

// ------------------------------------------------------------
// bytecode_add — добавить инструкцию в байт-код
// op — код операции (PUSH, ADD и т.д.)
// arg — аргумент (число, имя переменной) или NULL
// ------------------------------------------------------------
void bytecode_add(Bytecode* bc, OpCode op, const char* arg) { // Функция добавления инструкции | Function to add instruction
    if (bc->count >= bc->capacity) { // Если места в массиве нет | If no space in array
        bc->capacity *= 2; // Увеличиваем ёмкость в 2 раза | Double the capacity
        bc->instructions = xrealloc(bc->instructions,
                                    sizeof(Instruction) * (size_t)bc->capacity); // Выделяем память большего размера и заменяем массив
    } // Скобка закрывающая тело if проверки | Bracket covering the body of the check if
    bc->instructions[bc->count].op = op; // Записываем код операции | Write operation code
    bc->instructions[bc->count].arg = xstrdup(arg); // Копируем аргумент | Copy argument
    bc->instructions[bc->count].operand = 0; // Инициализирует дополнительный операнд.
    bc->count++; // Увеличиваем счётчик инструкций | Increment instruction counter
} // Скобка закрывающая тело функции bytecode_add | Bracket covering the body of the function bytecode_add

void bytecode_add_call(Bytecode* bc, const char* function_name, int argument_count) { // Добавляет вызов до вычисления его адреса.
    bytecode_add(bc, OP_CALL, function_name); // Сохраняет имя для последующего разрешения функции.
    bc->instructions[bc->count - 1].operand = argument_count; // Кодирует число аргументов рядом с вызовом.
} // Завершает добавление инструкции CALL.

int bytecode_patch_jump(Bytecode* bc, int instruction_index, int target_index) { // Исправляет аргумент условного или безусловного перехода
    if (!bc || instruction_index < 0 || instruction_index >= bc->count || // Проверяем указатель и индекс инструкции
        target_index < 0 || target_index > bc->count) { // Проверяем допустимость целевого индекса
        return 0; // Сообщаем об ошибке исправления
    } // Завершаем проверку индексов и указателя

    OpCode op = bc->instructions[instruction_index].op; // Получаем тип инструкции перехода
    if (op != OP_JUMP && op != OP_JUMP_IF_FALSE) return 0; // Исправлять можно только переходы

    char target[32]; // Резервируем буфер номера цели
    snprintf(target, sizeof(target), "%d", target_index); // Преобразуем индекс цели в текст
    free(bc->instructions[instruction_index].arg); // Освобождаем старый аргумент перехода
    bc->instructions[instruction_index].arg = xstrdup(target); // Записываем новый аргумент цели
    return 1; // Сообщаем об успешном исправлении
} // Завершаем исправление аргумента перехода

int bytecode_patch_call(Bytecode* bc, int instruction_index, int target_index) { // Подставляет индекс уже сгенерированной функции.
    if (!bc || instruction_index < 0 || instruction_index >= bc->count || // Проверяет указатель и позицию инструкции.
        target_index < 0 || target_index >= bc->count || // Проверяет индексы до обращения к массиву.
        bc->instructions[instruction_index].op != OP_CALL) { // Не допускает патчить другую инструкцию.
        return 0; // Сообщает вызывающему коду, что патч невозможен.
    } // Завершает проверку корректности аргументов.
    char target[32]; // Подготавливает строковое представление индекса.
    snprintf(target, sizeof(target), "%d", target_index); // Форматирует индекс для временного операнда.
    free(bc->instructions[instruction_index].arg); // Освобождает имя функции, сохранённое до разрешения.
    bc->instructions[instruction_index].arg = xstrdup(target); // Заменяет имя на индекс целевой инструкции.
    return 1; // Подтверждает успешную подстановку адреса.
} // Завершает патчинг инструкции CALL.

// ------------------------------------------------------------
// bytecode_free — освободить память байт-кода
// ------------------------------------------------------------
void bytecode_free(Bytecode* bc) { // Функция освобождения памяти | Function to free memory
    if (!bc) return; // Защита от NULL | NULL protection
    for (int i = 0; i < bc->count; i++) { // Проходим по всем инструкциям | Loop over all instructions
        free(bc->instructions[i].arg); // Освобождаем аргумент каждой инструкции | Free argument of each instruction
    } // Скобка закрывающая тело цикла for | Bracket covering the body of the for loop
    free(bc->instructions); // Освобождаем массив инструкций | Free instruction array
    free(bc); // Освобождаем саму структуру Bytecode | Free Bytecode struct itself
} // Скобка закрывающая тело функции bytecode_free | Bracket covering the body of the function bytecode_free

// ------------------------------------------------------------
// opcode_name — вернуть имя операции по её коду
// Используется для отладки (bytecode_dump)
// ------------------------------------------------------------
static const char* opcode_name(OpCode op) { // Функция получения имени операции | Function to get operation name
    switch (op) { // Смотрим на код операции | Check operation code
        case OP_PUSH:  return "PUSH"; // Положить на стек | Push to stack
        case OP_LOAD:  return "LOAD"; // Загрузить переменную | Load variable
        case OP_STORE: return "STORE"; // Сохранить в переменную | Store to variable
        case OP_ADD:   return "ADD"; // Сложение | Addition
        case OP_SUB:   return "SUB"; // Вычитание | Subtraction
        case OP_MUL:   return "MUL"; // Умножение | Multiplication
        case OP_DIV:   return "DIV"; // Деление | Division
        case OP_PRINT: return "PRINT"; // Вывод | Print
        case OP_PRINT_STR: return "PRINT_STR"; // Вывод строки | Print string
        case OP_HALT:  return "HALT"; // Остановка | Halt
        case OP_PUSH_FLOAT: return "PUSH_FLOAT"; // Поместить float
        case OP_TO_FLOAT: return "TO_FLOAT"; // Преобразовать к float
        case OP_PUSH_LONG: return "PUSH_LONG"; // Поместить long
        case OP_TO_LONG: return "TO_LONG"; // Преобразовать к long
        case OP_PUSH_BOOL: return "PUSH_BOOL"; // Поместить bool
        case OP_TO_BOOL: return "TO_BOOL"; // Преобразовать к bool
        case OP_PUSH_DOUBLE: return "PUSH_DOUBLE"; // Поместить double
        case OP_TO_DOUBLE: return "TO_DOUBLE"; // Преобразовать к double
        case OP_EXIT: return "EXIT"; // Завершить выполнение
        case OP_NEWLINE: return "NEWLINE"; // Перевести строку
        case OP_EQ: return "EQ"; // Сравнить на равенство
        case OP_NE: return "NE"; // Сравнить на неравенство
        case OP_GT: return "GT"; // Сравнить больше
        case OP_GE: return "GE"; // Сравнить больше или равно
        case OP_LT: return "LT"; // Сравнить меньше
        case OP_LE: return "LE"; // Сравнить меньше или равно
        case OP_AND: return "AND"; // Логическое И
        case OP_OR: return "OR"; // Логическое ИЛИ
        case OP_NOT: return "NOT"; // Логическое НЕ
        case OP_NEG: return "NEG"; // Унарный минус
        case OP_RET: return "RET"; // Завершить выполнение значением со стека
        case OP_CALL: return "CALL"; // Вызвать функцию
        case OP_ENTER: return "ENTER"; // Начать стековый кадр
        case OP_LEAVE: return "LEAVE"; // Завершить область локальных значений
        case OP_JUMP: return "JUMP"; // Выполнить переход
        case OP_JUMP_IF_FALSE: return "JUMP_IF_FALSE"; // Перейти при ложном значении
        case OP_PUSH_STRING: return "PUSH_STRING"; // Поместить строку на стек
        case OP_PUSH_CHAR: return "PUSH_CHAR"; // Поместить ASCII-символ на стек
        case OP_POP: return "POP"; // Удалить значение со стека
    } // Скобка закрывающая проверку switch | Bracket that closes the switch check |
    return "???"; // Неизвестная операция | Unknown operation
} // Скобка закрывающая тело массива opcode_name | Bracket covering the body of the opcode_name array

// ------------------------------------------------------------
// bytecode_dump — вывести все инструкции на экран
// Для отладки: смотрим, что сгенерировал QCC
// ------------------------------------------------------------
void bytecode_dump(const Bytecode* bc) { // Функция вывода байт-кода | Function to dump bytecode
    for (int i = 0; i < bc->count; i++) { // Проходим по всем инструкциям | Loop over all instructions
        const Instruction* ins = &bc->instructions[i]; // Берём текущую инструкцию | Get current instruction
        printf("%4d  %-5s", i, opcode_name(ins->op)); // Печатаем номер и имя операции | Print index and operation name
        if (ins->op == OP_CALL) { // Показывает оба аргумента вызова в дампе для отладки.
            printf(" %s %d", ins->arg ? ins->arg : "?", ins->operand); // Выводит цель и число параметров.
        } else if (ins->arg && ins->arg[0] != '\0') { // Если аргумент есть и не пустой | If argument exists and not empty
            printf(" %s", ins->arg); // Печатаем аргумент | Print argument
        } // Скобка закрывающая тело if проверки | Bracket covering the body of the check if
        printf("\n"); // Перенос строки | New line
    } // Скобка закрывающая тело цикла for | Bracket covering the body of the for loop
} // Скобка закрывающая тело функции bytecode_dump | Bracket covering the body of the function bytecode_dump