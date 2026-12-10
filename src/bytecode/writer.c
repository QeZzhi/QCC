/*
 * Copyright (c) 2026 Emir (QeZzhi) - Qez Project
 * File: writer.c
 * Created: 2026-12-10 11:50
 */

#include "writer.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define QEZVM_MAGIC 0x515A564D // "QZVM"

static int write_u32_le(FILE* file, uint32_t value) {
    uint8_t bytes[4] = {
        (uint8_t)(value),
        (uint8_t)(value >> 8),
        (uint8_t)(value >> 16),
        (uint8_t)(value >> 24)
    };
    return fwrite(bytes, sizeof(bytes), 1, file) == 1;
}

static int write_u64_le(FILE* file, uint64_t value) {
    uint8_t bytes[8];
    for (unsigned int i = 0; i < 8; i++) {
        bytes[i] = (uint8_t)(value >> (i * 8));
    }
    return fwrite(bytes, sizeof(bytes), 1, file) == 1;
}

static uint64_t instruction_size(const Instruction* ins) {
    switch (ins->op) {
        case OP_PUSH:
        case OP_PUSH_FLOAT:
        case OP_EXIT:
        case OP_JUMP:
        case OP_JUMP_IF_FALSE:
            return 5;
        case OP_PUSH_DOUBLE:
        case OP_PUSH_LONG:
            return 9;
        case OP_PUSH_BOOL:
            return 2;
        case OP_LOAD:
        case OP_STORE:
        case OP_PRINT_STR:
            return 5 + (ins->arg ? strlen(ins->arg) : 0);
        default:
            return 1;
    }
}

static int jump_target_offset(const Bytecode* bc, const Instruction* ins,
                              uint32_t* offset) {
    if (!ins->arg) return 0;
    char* end = NULL;
    long target = strtol(ins->arg, &end, 10);
    if (!end || *end != '\0' || target < 0 || target > bc->count) return 0;

    uint64_t result = 0;
    for (long i = 0; i < target; i++) {
        result += instruction_size(&bc->instructions[i]);
        if (result > UINT32_MAX) return 0;
    }
    *offset = (uint32_t)result;
    return 1;
}

int bytecode_write_file(const Bytecode* bc, const char* filename) {
    FILE* file = fopen(filename, "wb");
    if (!file) return 0;

    // 1. Записываем магию
    uint32_t magic = QEZVM_MAGIC;
    fwrite(&magic, sizeof(uint32_t), 1, file);

    // 2. Записываем количество инструкций
    uint32_t count = bc->count;
    fwrite(&count, sizeof(uint32_t), 1, file);

    // 3. Записываем инструкции
    for (int i = 0; i < bc->count; i++) {
        const Instruction* ins = &bc->instructions[i];
        
        // Записываем ТОЛЬКО опкод (1 байт)
        uint8_t op = (uint8_t)ins->op;
        fwrite(&op, sizeof(uint8_t), 1, file);

        // Записываем аргумент ТОЛЬКО если он есть в опкоде
        if (ins->op == OP_PUSH) {
            int32_t val = (int32_t)strtol(ins->arg ? ins->arg : "0", NULL, 10);
            if (!write_u32_le(file, (uint32_t)val)) {
                fclose(file);
                return 0;
            }
        } else if (ins->op == OP_EXIT) {
            int32_t value = (int32_t)strtol(ins->arg ? ins->arg : "0", NULL, 10);
            if (!write_u32_le(file, (uint32_t)value)) {
                fclose(file);
                return 0;
            }
        } else if (ins->op == OP_JUMP || ins->op == OP_JUMP_IF_FALSE) {
            uint32_t target_offset;
            if (!jump_target_offset(bc, ins, &target_offset) ||
                !write_u32_le(file, target_offset)) {
                fclose(file);
                return 0;
            }
        } else if (ins->op == OP_PUSH_FLOAT) {
            float value = strtof(ins->arg ? ins->arg : "0", NULL);
            uint32_t bits;
            memcpy(&bits, &value, sizeof(bits));
            if (!write_u32_le(file, bits)) {
                fclose(file);
                return 0;
            }
        } else if (ins->op == OP_PUSH_DOUBLE) {
            double value = strtod(ins->arg ? ins->arg : "0", NULL);
            uint64_t bits;
            memcpy(&bits, &value, sizeof(bits));
            if (!write_u64_le(file, bits)) {
                fclose(file);
                return 0;
            }
        } else if (ins->op == OP_PUSH_LONG) {
            int64_t value = (int64_t)strtoll(ins->arg ? ins->arg : "0", NULL, 10);
            uint64_t bits;
            memcpy(&bits, &value, sizeof(bits));
            if (!write_u64_le(file, bits)) {
                fclose(file);
                return 0;
            }
        } else if (ins->op == OP_PUSH_BOOL) {
            uint8_t value = (uint8_t)(ins->arg && ins->arg[0] == '1');
            if (fwrite(&value, sizeof(value), 1, file) != 1) {
                fclose(file);
                return 0;
            }
        } 
        // === ОБНОВЛЕНО: Добавлен OP_PRINT_STR ===
        else if (ins->op == OP_LOAD || ins->op == OP_STORE || ins->op == OP_PRINT_STR) {
            uint32_t len = ins->arg ? (uint32_t)strlen(ins->arg) : 0;
            if (!write_u32_le(file, len)) {
                fclose(file);
                return 0;
            }
            if (len > 0) {
                if (fwrite(ins->arg, 1, len, file) != len) {
                    fclose(file);
                    return 0;
                }
            }
        }
        // Для OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_PRINT, OP_NEWLINE, OP_HALT
        // МЫ НИЧЕГО НЕ ПИШЕМ. Опкод закончился, идем к следующему.
    }

    fclose(file);
    return 1;
}