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
typedef enum {
    OP_PUSH,   
    OP_LOAD,   
    OP_STORE,  
    OP_ADD,    
    OP_SUB,    
    OP_MUL,    
    OP_DIV,    
    OP_PRINT,  // Вывод числа
    OP_PRINT_STR, // Вывод строки
    OP_HALT,
    OP_PUSH_FLOAT,
    OP_TO_FLOAT,
    OP_PUSH_LONG,
    OP_TO_LONG,
    OP_PUSH_BOOL,
    OP_TO_BOOL,
    OP_PUSH_DOUBLE,
    OP_TO_DOUBLE,
    OP_EXIT,
    OP_NEWLINE,
    OP_EQ,
    OP_GT,
    OP_LT,
    OP_JUMP,
    OP_JUMP_IF_FALSE
} OpCode;
// ------------------------------------------------------------
// Instruction — одна инструкция байт-кода
// op — что делать, arg — с чем (число, имя переменной)
// ------------------------------------------------------------
typedef struct { // Структура одной инструкции | Struct of a single instruction
    OpCode op; // Код операции | Operation code
    char* arg; // Аргумент (число или имя переменной) | Argument (number or variable name)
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
Bytecode* bytecode_create(void);

// Добавить инструкцию в байт-код | Add instruction to bytecode
void bytecode_add(Bytecode* bc, OpCode op, const char* arg);
int bytecode_patch_jump(Bytecode* bc, int instruction_index, int target_index);

// Освободить память байт-кода | Free bytecode memory
void bytecode_free(Bytecode* bc);

/* Печатает дизассемблированный байткод в stdout.
   Пока это единственный способ увидеть результат компиляции — VM ещё нет. */
// Печатает байт-код в stdout для отладки | Prints bytecode to stdout for debugging
void bytecode_dump(const Bytecode* bc);

#endif // Конец include guard | End of include guard