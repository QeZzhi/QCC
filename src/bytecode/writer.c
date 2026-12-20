/*
 * Copyright (c) 2026 Emir (QeZzhi) - Qez Project
 * File: writer.c
 * Created: 2026-12-10 11:50
 */

#include "writer.h" // Подключаем интерфейс сериализатора байт-кода
#include <stdint.h> // Подключаем фиксированные целочисленные типы
#include <stdlib.h> // Подключаем преобразование строк и общие определения
#include <string.h> // Подключаем функции копирования и длины строк

#define QEZVM_MAGIC 0x515A564D // Определяем магическое число формата QZVM

static int write_u32_le(FILE* file, uint32_t value) { // Записывает uint32 в формате little-endian
    uint8_t bytes[4] = { // Готовим 32-битное значение в формате little-endian
        (uint8_t)(value), // Младший байт значения
        (uint8_t)(value >> 8), // Следующий байт значения
        (uint8_t)(value >> 16), // Предпоследний байт значения
        (uint8_t)(value >> 24) // Старший байт значения
    }; // Завершаем массив байтов uint32
    return fwrite(bytes, sizeof(bytes), 1, file) == 1; // Записываем байты и сообщаем об успехе
} // Завершаем запись uint32

static int write_u64_le(FILE* file, uint64_t value) { // Записывает uint64 в формате little-endian
    uint8_t bytes[8]; // Резервируем восемь байтов для 64-битного значения
    for (unsigned int i = 0; i < 8; i++) { // Извлекаем байты от младшего к старшему
        bytes[i] = (uint8_t)(value >> (i * 8)); // Записываем очередной байт
    } // Завершаем разложение 64-битного значения на байты
    return fwrite(bytes, sizeof(bytes), 1, file) == 1; // Записываем байты и сообщаем об успехе
} // Завершаем запись uint64

static uint64_t instruction_size(const Instruction* ins) { // Вычисляет размер сериализованной инструкции
    switch (ins->op) { // Выбираем размер инструкции по её опкоду
        case OP_PUSH: // Код инструкции целочисленного пуша
        case OP_PUSH_FLOAT: // Код инструкции пуша float
        case OP_EXIT: // Код инструкции завершения
        case OP_JUMP: // Код безусловного перехода
        case OP_JUMP_IF_FALSE: // Код условного перехода
            return 5; // Опкод и 32-битный аргумент
        case OP_PUSH_DOUBLE: // Код инструкции пуша double
        case OP_PUSH_LONG: // Код инструкции пуша long
            return 9; // Опкод и 64-битный аргумент
        case OP_PUSH_BOOL: // Код инструкции пуша bool
            return 2; // Опкод и 8-битный булев аргумент
        case OP_LOAD: // Код загрузки переменной
        case OP_STORE: // Код сохранения переменной
        case OP_PRINT_STR: // Код вывода строки
        case OP_PUSH_STRING: // Код помещения строки на стек
            return 5 + (ins->arg ? strlen(ins->arg) : 0); // Опкод, длина строки и текст
        case OP_PUSH_CHAR: // Код помещения ASCII-символа на стек
            return 2; // Опкод и один байт символа
        default: // Инструкции без аргумента занимают один байт
            return 1; // Инструкция состоит только из опкода
    } // Завершаем выбор размера по опкоду
} // Завершаем вычисление размера инструкции

static int jump_target_offset(const Bytecode* bc, const Instruction* ins,
                              uint32_t* offset) { // Переводит индекс цели перехода в байтовое смещение
    if (!ins->arg) return 0; // Без аргумента индекс цели определить нельзя
    char* end = NULL; // Указатель для проверки конца числа
    long target = strtol(ins->arg, &end, 10); // Разбираем индекс цели из текста
    if (!end || *end != '\0' || target < 0 || target > bc->count) return 0; // Проверяем корректность цели

    uint64_t result = 0; // Накопленный байтовый смещение целей
    for (long i = 0; i < target; i++) { // Суммируем размеры предшествующих инструкций
        result += instruction_size(&bc->instructions[i]); // Добавляем размер очередной инструкции
        if (result > UINT32_MAX) return 0; // Отсекаем смещение вне диапазона uint32
    } // Завершаем суммирование размеров предшествующих инструкций
    *offset = (uint32_t)result; // Записываем итоговое смещение
    return 1; // Сообщаем об успешном вычислении
} // Завершаем вычисление смещения перехода

int bytecode_write_file(const Bytecode* bc, const char* filename) { // Сериализует байт-код в бинарный файл
    FILE* file = fopen(filename, "wb"); // Открываем файл для бинарной записи
    if (!file) return 1; // Сообщаем об ошибке открытия

    // 1. Записываем магию
    uint32_t magic = QEZVM_MAGIC; // Загружаем магическое число формата
    if (fwrite(&magic, sizeof(uint32_t), 1, file) != 1) { // Проверяем запись магии
        fclose(file); // Закрываем файл после ошибки записи
        return 1; // Сообщаем об ошибке
    } // Завершаем проверку записи магии

    // 2. Записываем количество инструкций
    uint32_t count = bc->count; // Получаем число инструкций
    if (fwrite(&count, sizeof(uint32_t), 1, file) != 1) { // Проверяем запись числа инструкций
        fclose(file); // Закрываем файл после ошибки записи
        return 1; // Сообщаем об ошибке
    } // Завершаем проверку записи числа инструкций

    // 3. Записываем инструкции
    for (int i = 0; i < bc->count; i++) { // Перебираем все инструкции байт-кода
        const Instruction* ins = &bc->instructions[i]; // Получаем указатель на текущую инструкцию
        
        // Записываем ТОЛЬКО опкод (1 байт)
        uint8_t op = (uint8_t)ins->op; // Приводим опкод к однобайтовому представлению
        if (fwrite(&op, sizeof(uint8_t), 1, file) != 1) { // Проверяем запись опкода
            fclose(file); // Закрываем файл после ошибки записи
            return 1; // Сообщаем об ошибке
        } // Завершаем проверку записи опкода

        // Записываем аргумент ТОЛЬКО если он есть в опкоде
        if (ins->op == OP_PUSH) { // Обрабатываем инструкцию целочисленного пуша
            int32_t val = (int32_t)strtol(ins->arg ? ins->arg : "0", NULL, 10); // Разбираем целое значение
            if (!write_u32_le(file, (uint32_t)val)) { // Проверяем ошибку записи PUSH
                fclose(file); // Закрываем файл при ошибке записи
                return 1; // Сообщаем об ошибке записи
            } // Завершаем обработку ошибки записи PUSH
        } else if (ins->op == OP_EXIT) { // Обрабатываем инструкцию завершения
            int32_t value = (int32_t)strtol(ins->arg ? ins->arg : "0", NULL, 10); // Разбираем код завершения
            if (!write_u32_le(file, (uint32_t)value)) { // Проверяем ошибку записи EXIT
                fclose(file); // Закрываем файл при ошибке записи
                return 1; // Сообщаем об ошибке записи
            } // Завершаем обработку ошибки записи EXIT
        } else if (ins->op == OP_JUMP || ins->op == OP_JUMP_IF_FALSE) { // Обрабатываем инструкции перехода
            uint32_t target_offset; // Сюда попадёт байтовое смещение цели
            if (!jump_target_offset(bc, ins, &target_offset) ||
                !write_u32_le(file, target_offset)) {
                fclose(file); // Закрываем файл при ошибке перехода
                return 1; // Сообщаем об ошибке записи
            } // Завершаем обработку ошибки записи перехода
        } else if (ins->op == OP_PUSH_FLOAT) { // Обрабатываем инструкцию пуша float
            float value = strtof(ins->arg ? ins->arg : "0", NULL); // Разбираем значение float
            uint32_t bits; // Буфер для битового представления
            memcpy(&bits, &value, sizeof(bits)); // Копируем IEEE-биты значения
            if (!write_u32_le(file, bits)) { // Проверяем ошибку записи битов float
                fclose(file); // Закрываем файл при ошибке записи
                return 1; // Сообщаем об ошибке записи
            } // Завершаем обработку ошибки записи float
        } else if (ins->op == OP_PUSH_DOUBLE) { // Обрабатываем инструкцию пуша double
            double value = strtod(ins->arg ? ins->arg : "0", NULL); // Разбираем значение double
            uint64_t bits; // Буфер для битового представления
            memcpy(&bits, &value, sizeof(bits)); // Копируем IEEE-биты значения
            if (!write_u64_le(file, bits)) { // Проверяем ошибку записи битов double
                fclose(file); // Закрываем файл при ошибке записи
                return 1; // Сообщаем об ошибке записи
            } // Завершаем обработку ошибки записи double
        } else if (ins->op == OP_PUSH_LONG) { // Обрабатываем инструкцию пуша long
            int64_t value = (int64_t)strtoll(ins->arg ? ins->arg : "0", NULL, 10); // Разбираем 64-битное целое
            uint64_t bits; // Буфер для битового представления
            memcpy(&bits, &value, sizeof(bits)); // Копируем биты значения
            if (!write_u64_le(file, bits)) { // Проверяем ошибку записи битов long
                fclose(file); // Закрываем файл при ошибке записи
                return 1; // Сообщаем об ошибке записи
            } // Завершаем обработку ошибки записи long
        } else if (ins->op == OP_PUSH_BOOL) { // Обрабатываем инструкцию пуша bool
            uint8_t value = (uint8_t)(ins->arg && ins->arg[0] == '1'); // Преобразуем текстовое значение в 0 или 1
            if (fwrite(&value, sizeof(value), 1, file) != 1) { // Проверяем ошибку записи bool
                fclose(file); // Закрываем файл при ошибке записи
                return 1; // Сообщаем об ошибке записи
            } // Завершаем обработку ошибки записи bool
        } // Завершаем ветку сериализации bool
        else if (ins->op == OP_PUSH_CHAR) { // Обрабатывает ASCII-символ
            char* end = NULL; // Подготавливает проверку полного преобразования кода
            unsigned long parsed = strtoul(ins->arg ? ins->arg : "", &end, 10); // Разбирает ASCII-код из аргумента
            if (!ins->arg || !end || *end != '\0' || parsed > 0x7f) { // Проверяет допустимость ASCII-кода
                fclose(file); // Закрывает файл при неверном коде символа
                return 1; // Сообщает об ошибке сериализации
            } // Завершает проверку допустимости ASCII-кода
            uint8_t value = (uint8_t)parsed; // Преобразует код в один байт
            if (fwrite(&value, sizeof(value), 1, file) != 1) { // Проверяет ошибку записи символа
                fclose(file); // Закрывает файл при ошибке записи
                return 1; // Сообщает об ошибке записи символа
            } // Завершает обработку ошибки записи символа
        } // Завершает обработку ASCII-символа
        // === ОБНОВЛЕНО: Добавлен OP_PRINT_STR ===
        else if (ins->op == OP_LOAD || ins->op == OP_STORE || // Обрабатывает строковые имена переменных
                 ins->op == OP_PRINT_STR || ins->op == OP_PUSH_STRING) { // Обрабатывает аргументы строковых инструкций
            uint32_t len = ins->arg ? (uint32_t)strlen(ins->arg) : 0; // Вычисляем длину строкового аргумента
            if (!write_u32_le(file, len)) { // Проверяем ошибку записи длины строки
                fclose(file); // Закрываем файл при ошибке записи длины
                return 1; // Сообщаем об ошибке записи
            } // Завершаем обработку ошибки записи длины строки
            if (len > 0) { // Записываем данные только для непустой строки
                if (fwrite(ins->arg, 1, len, file) != len) {
                    fclose(file); // Закрываем файл при ошибке записи текста
                    return 1; // Сообщаем об ошибке записи
                } // Завершаем обработку ошибки записи текста
            } // Завершаем условие непустой строки
        } // Завершаем ветку строкового аргумента
        // Для OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_PRINT, OP_NEWLINE, OP_HALT
        // МЫ НИЧЕГО НЕ ПИШЕМ. Опкод закончился, идем к следующему.
    } // Завершаем перебор инструкций при сериализации

    if (fclose(file) != 0) return 1; // Проверяем сбой сброса буфера или закрытия файла
    return 0; // Сообщаем об успешной сериализации
} // Завершаем сериализацию байт-кода