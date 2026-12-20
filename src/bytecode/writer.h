/*
 * Copyright (c) 2026 Emir (QeZzhi) - Qez Project
 * File: writer.h
 * Created: 2026-12-10 11:30
 */

#ifndef QCC_BYTECODE_WRITER_H // Защита заголовка от повторного подключения
#define QCC_BYTECODE_WRITER_H // Определяем идентификатор include guard

#include "bytecode.h" // Подключаем определения байт-кода
#include <stdio.h> // Подключаем тип FILE и операции ввода-вывода

// Сохранить байткод в бинарный файл .qc
// Возвращает 0 при успехе, ненулевое значение при ошибке
int bytecode_write_file(const Bytecode* bc, const char* filename); // Записывает байт-код в бинарный файл формата .qc

#endif // Завершаем include guard