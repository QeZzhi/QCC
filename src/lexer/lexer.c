/*
 * Copyright (c) 2026 Emir (QeZzhi) - Qez Project
 * File: lexer.c
 * Created: 2026-12-10 11:50
 */

// ============================================================
// lexer.c — лексический анализатор (лексер) для QCC
// Превращает исходный код Qora в список токенов.
// lexer.c — lexical analyzer (lexer) for QCC
// Converts Qora source code into a list of tokens.
// ============================================================

#include "lexer.h" // Подключает объявление лексера
#include <ctype.h> // Подключает проверки символов
#include <stdio.h> // Подключает вывод ошибок
#include <string.h> // Подключает операции со строками
#include "../common/xalloc.h" // Подключает проверяемые функции выделения памяти

#define LEXER_INITIAL_CAPACITY 16 // Начальный размер массива токенов

Lexer* lexer_create(const char* source) { // Создаёт лексер для исходника
    Lexer* lexer = xmalloc(sizeof(Lexer)); // Выделяет память для состояния лексера
    lexer->src = xstrdup(source); // Сохраняет собственную копию исходного текста
    lexer->len = strlen(lexer->src); // Запоминает длину исходного текста
    lexer->pos = 0; // Начинает чтение с первого символа
    lexer->line = 1; // Нумерация строк начинается с единицы
    lexer->had_error = 0; // Сбрасывает флаг ошибки
    return lexer; // Возвращает инициализированный лексер
} // Конец функции создания лексера

void lexer_destroy(Lexer* lexer) { // Освобождает состояние лексера
    if (!lexer) return; // Игнорирует пустой указатель
    free(lexer->src); // Освобождает копию исходного текста
    free(lexer); // Освобождает структуру лексера
} // Конец функции освобождения лексера

static int is_digit(char c) { return isdigit((unsigned char)c) != 0; } // Проверяет цифру
static int is_ident_start(char c) { return isalpha((unsigned char)c) != 0 || c == '_'; } // Проверяет допустимое начало имени
static int is_ident_char(char c) { return isalnum((unsigned char)c) != 0 || c == '_'; } // Проверяет допустимый символ имени

static char peek(const Lexer* l) { // Возвращает текущий символ без продвижения
    return l->pos < l->len ? l->src[l->pos] : '\0'; // Выдаёт символ или признак конца
} // Конец функции чтения текущего символа

static char advance(Lexer* l) { // Читает символ и сдвигает позицию
    if (l->pos >= l->len) return '\0'; // Не выходит за пределы исходника
    char c = l->src[l->pos++]; // Получает и потребляет символ
    if (c == '\n') l->line++; // Увеличивает номер строки на переводе строки
    return c; // Возвращает прочитанный символ
} // Конец функции чтения и продвижения

static int is_at_end(const Lexer* l) { return l->pos >= l->len; } // Проверяет достижение конца исходника

static void skip_whitespace(Lexer* l) { // Пропускает пробельные символы
    while (!is_at_end(l)) { // Проверяет символы до конца исходника
        char c = peek(l); // Читает очередной символ
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') { // Пропускает пробельные символы
            advance(l); // Потребляет пробел или перевод строки
            continue; // Проверяет следующий символ
        } // Завершает обработку пробела
        if (c == '/' && l->pos + 1 < l->len && l->src[l->pos + 1] == '/') { // Распознаёт однострочный комментарий
            while (!is_at_end(l) && peek(l) != '\n') advance(l); // Пропускает текст до конца строки
            continue; // Продолжает обработку пробелов после комментария
        } // Завершает обработку однострочного комментария
        break; // Останавливается на значимом символе
    } // Конец цикла пропуска пробелов
} // Конец функции пропуска пробелов

static void lexer_error_unexpected(Lexer* l, char c) { // Сообщает о недопустимом символе
    fprintf(stderr, "error:%d: unexpected character '%c' (0x%02X)\n", // Начинает формирование сообщения об ошибке
            l->line, isprint((unsigned char)c) ? c : '?', (unsigned char)c); // Выводит номер строки и код символа
    l->had_error = 1; // Запоминает наличие лексической ошибки
} // Конец функции отчёта об ошибке

static void lexer_error_invalid_char(Lexer* l, int line) { // Сообщает об ошибке символьного литерала
    fprintf(stderr, "error:%d: character literal must contain one ASCII character\n", line); // Объясняет ожидаемый формат
    l->had_error = 1; // Запоминает наличие лексической ошибки
} // Конец функции отчёта об ошибке символьного литерала

static char* substr_dup(const Lexer* l, size_t start, size_t len) { // Копирует фрагмент исходника
    char* text = xmalloc(len + 1); // Выделяет место для текста и завершающего нуля
    memcpy(text, l->src + start, len); // Копирует символы фрагмента
    text[len] = '\0'; // Завершает строку нулём
    return text; // Возвращает копию фрагмента
} // Конец функции копирования фрагмента

static Token make_token(TokenType type, const char* value, int line) { // Создаёт токен с копируемым значением
    Token token; // Резервирует структуру токена
    token.type = type; // Устанавливает тип токена
    token.value = xstrdup(value); // Копирует текст лексемы
    token.line = line; // Устанавливает номер исходной строки
    return token; // Возвращает готовый токен
} // Конец функции копирующего создания токена

static Token make_token_owned(TokenType type, char* value, int line) { // Создаёт токен с переданной памятью
    Token token; // Резервирует структуру токена
    token.type = type; // Устанавливает тип токена
    token.value = value; // Передаёт токену владение строкой
    token.line = line; // Устанавливает номер исходной строки
    return token; // Возвращает готовый токен
} // Конец функции создания токена с владением

static Token read_number(Lexer* l) { // Читает целое или вещественное число
    int line = l->line; // Запоминает строку начала числа
    size_t start = l->pos; // Запоминает позицию начала числа
    while (!is_at_end(l) && is_digit(peek(l))) { // Читает цифры целой части
        advance(l); // Потребляет очередную цифру
    } // Конец чтения целой части числа
    if (!is_at_end(l) && peek(l) == '.' && // Проверяет наличие десятичной точки
        l->pos + 1 < l->len && is_digit(l->src[l->pos + 1])) { // Проверяет цифру после точки
        advance(l); // Потребляет десятичную точку
        while (!is_at_end(l) && is_digit(peek(l))) { // Читает дробную часть
            advance(l); // Потребляет очередную цифру дроби
        } // Конец чтения дробной части
    } // Конец ветки вещественного числа
    return make_token_owned(TOK_NUMBER, substr_dup(l, start, l->pos - start), line); // Возвращает числовой токен
} // Конец функции чтения числа

static int read_char_value(Lexer* l, int line, unsigned char* value) { // Читает один ASCII-символ после открывающей кавычки
    if (is_at_end(l) || peek(l) == '\n' || peek(l) == '\r' || peek(l) == '\'') { // Отклоняет пустой или незавершённый литерал
        if (peek(l) == '\'') advance(l); // Потребляет закрывающую кавычку пустого литерала
        lexer_error_invalid_char(l, line); // Сообщает о неверном количестве символов
        return 0; // Не создаёт токен для неверного литерала
    } // Завершает проверку пустого или незавершённого литерала

    unsigned char decoded; // Хранит декодированный ASCII-код
    int valid = 1; // Отмечает допустимость содержимого литерала
    char current = advance(l); // Потребляет символ или начало escape-последовательности
    if (current == '\\') { // Обрабатывает escape-последовательность
        if (is_at_end(l) || peek(l) == '\n' || peek(l) == '\r') { // Проверяет обрыв после обратного слэша
            lexer_error_invalid_char(l, line); // Сообщает о незавершённом литерале
            return 0; // Прерывает чтение литерала
        } // Завершает проверку обрыва escape-последовательности
        current = advance(l); // Потребляет код escape-последовательности
        switch (current) { // Преобразует поддерживаемую escape-последовательность
            case '0': decoded = '\0'; break; // Кодирует нулевой символ
            case 'n': decoded = '\n'; break; // Кодирует перевод строки
            case 'r': decoded = '\r'; break; // Кодирует возврат каретки
            case 't': decoded = '\t'; break; // Кодирует табуляцию
            case '\\': decoded = '\\'; break; // Кодирует обратный слэш
            case '\'': decoded = '\''; break; // Кодирует одинарную кавычку
            default: decoded = 0; valid = 0; break; // Помечает неизвестное escape-последовательность ошибочной
        } // Завершает выбор escape-последовательности
    } else { // Обрабатывает обычный символ
        decoded = (unsigned char)current; // Получает ASCII-код исходного символа
        if (decoded > 0x7f) valid = 0; // Запрещает не-ASCII символы в char
    } // Завершает выбор обычного символа или escape-последовательности

    if (peek(l) != '\'') { // Проверяет, что после одного символа сразу идёт закрывающая кавычка
        while (!is_at_end(l) && peek(l) != '\'' && peek(l) != '\n') advance(l); // Пропускает остаток ошибочного литерала
        if (peek(l) == '\'') advance(l); // Потребляет закрывающую кавычку ошибочного литерала
        lexer_error_invalid_char(l, line); // Сообщает о неверном количестве символов
        return 0; // Не создаёт токен для неверного литерала
    } // Завершает проверку закрывающей кавычки
    advance(l); // Потребляет закрывающую кавычку

    if (!valid) { // Проверяет допустимость ASCII-кода и escape-последовательности
        lexer_error_invalid_char(l, line); // Сообщает о неверном символьном литерале
        return 0; // Не создаёт токен для неверного литерала
    } // Завершает проверку допустимости символа
    *value = decoded; // Возвращает код разобранного символа
    return 1; // Подтверждает успешный разбор
} // Завершает чтение символьного литерала

static TokenType keyword_type(const char* text) { // Определяет тип ключевого слова
    if (strcmp(text, "let") == 0)   return TOK_LET; // распознаёт объявление переменной
    if (strcmp(text, "int") == 0)   return TOK_INT; // распознаёт целый тип
    if (strcmp(text, "short") == 0) return TOK_SHORT; // распознаёт короткий целый тип
    if (strcmp(text, "float") == 0) return TOK_FLOAT; // распознаёт вещественный тип
    if (strcmp(text, "long") == 0)  return TOK_LONG; // распознаёт длинный целый тип
    if (strcmp(text, "double") == 0) return TOK_DOUBLE; // распознаёт двойной вещественный тип
    if (strcmp(text, "string") == 0) return TOK_STRING_TYPE; // распознаёт строковый тип
    if (strcmp(text, "char") == 0) return TOK_CHAR_TYPE; // распознаёт символьный тип
    if (strcmp(text, "void") == 0)  return TOK_VOID; // распознаёт тип без результата
    if (strcmp(text, "return") == 0) return TOK_RETURN; // распознаёт оператор возврата
    if (strcmp(text, "bool") == 0)  return TOK_BOOL; // распознаёт логический тип
    if (strcmp(text, "true") == 0)  return TOK_TRUE; // распознаёт логическую истину
    if (strcmp(text, "false") == 0) return TOK_FALSE; // распознаёт логическую ложь
    if (strcmp(text, "print") == 0) return TOK_PRINT; // распознаёт вывод без перевода строки
    if (strcmp(text, "println") == 0) return TOK_PRINTLN; // распознаёт вывод с переводом строки
    if (strcmp(text, "if") == 0)    return TOK_IF; // распознаёт условный оператор
    if (strcmp(text, "else") == 0)  return TOK_ELSE; // распознаёт ветку альтернативы
    if (strcmp(text, "while") == 0) return TOK_WHILE; // распознаёт цикл с условием
    if (strcmp(text, "break") == 0) return TOK_BREAK; // распознаёт выход из цикла
    if (strcmp(text, "continue") == 0) return TOK_CONTINUE; // распознаёт переход к следующей итерации
    return TOK_IDENT; // Считает прочий текст идентификатором
} // Конец функции определения ключевого слова

static Token read_ident(Lexer* l) { // Читает идентификатор или ключевое слово
    int line = l->line; // Запоминает строку начала имени
    size_t start = l->pos; // Запоминает позицию начала имени
    while (!is_at_end(l) && is_ident_char(peek(l))) { // Читает допустимые символы имени
        advance(l); // Потребляет очередной символ
    } // Конец чтения символов идентификатора
    char* text = substr_dup(l, start, l->pos - start); // Копирует прочитанное имя
    return make_token_owned(keyword_type(text), text, line); // Классифицирует имя и создаёт токен
} // Конец функции чтения идентификатора

Token* lexer_tokenize(Lexer* l, int* out_count) { // Разбирает исходник на токены
    int capacity = LEXER_INITIAL_CAPACITY; // Устанавливает начальную ёмкость массива
    int count = 0; // Считает размещённые токены
    Token* tokens = xmalloc(sizeof(Token) * (size_t)capacity); // Выделяет начальный массив токенов
    
    while (!is_at_end(l)) { // Продолжает до конца исходника
        skip_whitespace(l); // Пропускает разделители
        if (is_at_end(l)) break; // Завершает цикл после пробелов
        
        if (count + 1 >= capacity) { // Проверяет необходимость увеличить массив
            capacity *= 2; // Удваивает ёмкость
            tokens = xrealloc(tokens, sizeof(Token) * (size_t)capacity); // Перераспределяет память массива
        } // Конец ветки расширения массива
        
        char c = peek(l); // Берёт следующий значимый символ
        
        if (is_digit(c)) { // Определяет начало числа
            tokens[count++] = read_number(l); // Читает число и сохраняет токен
            continue; // Переходит к следующему символу
        } // Конец ветки числового токена
        
        if (is_ident_start(c)) { // Определяет начало имени
            tokens[count++] = read_ident(l); // Читает имя и сохраняет токен
            continue; // Переходит к следующему символу
        } // Конец ветки идентификатора
        
        int line = l->line; // Запоминает строку оператора или знака
        advance(l); // Потребляет символ-разделитель
        
        switch (c) { // Разбирает одиночные символы и составные операторы
            case '=': // Разбирает знак равенства
                if (!is_at_end(l) && peek(l) == '=') { // Проверяет оператор равенства
                    advance(l); // Потребляет второй знак равенства
                    tokens[count++] = make_token(TOK_EQUAL_EQUAL, "==", line); // Создаёт токен сравнения
                } else { // Обрабатывает простое присваивание
                    tokens[count++] = make_token(TOK_ASSIGN, "=", line); // Создаёт токен присваивания
                } // Конец веток знака равенства
                break; // Завершает ветку знака равенства
            case '!': // Разбирает логическое отрицание и неравенство.
                if (!is_at_end(l) && peek(l) == '=') {
                    advance(l);
                    tokens[count++] = make_token(TOK_NOT_EQUAL, "!=", line);
                } else {
                    tokens[count++] = make_token(TOK_NOT, "!", line);
                }
                break;
            case '>': // Разбирает больше и больше или равно.
                if (!is_at_end(l) && peek(l) == '=') {
                    advance(l);
                    tokens[count++] = make_token(TOK_GREATER_EQUAL, ">=", line);
                } else {
                    tokens[count++] = make_token(TOK_GREATER, ">", line);
                }
                break;
            case '<': // Разбирает меньше и меньше или равно.
                if (!is_at_end(l) && peek(l) == '=') {
                    advance(l);
                    tokens[count++] = make_token(TOK_LESS_EQUAL, "<=", line);
                } else {
                    tokens[count++] = make_token(TOK_LESS, "<", line);
                }
                break;
            case '&': // Поддерживает только логическое И из двух амперсандов.
                if (!is_at_end(l) && peek(l) == '&') {
                    advance(l);
                    tokens[count++] = make_token(TOK_AND, "&&", line);
                } else {
                    lexer_error_unexpected(l, c);
                }
                break;
            case '|': // Поддерживает только логическое ИЛИ из двух вертикальных черт.
                if (!is_at_end(l) && peek(l) == '|') {
                    advance(l);
                    tokens[count++] = make_token(TOK_OR, "||", line);
                } else {
                    lexer_error_unexpected(l, c);
                }
                break;
            case '+': // Разбирает знак сложения
                if (!is_at_end(l) && peek(l) == '=') { // Проверяет присваивание сложением
                    advance(l); // Потребляет знак равенства
                    tokens[count++] = make_token(TOK_PLUS_ASSIGN, "+=", line); // Создаёт присваивание сложением
                } else { // Обрабатывает обычное сложение
                    tokens[count++] = make_token(TOK_PLUS, "+", line); // Создаёт токен сложения
                } // Конец веток знака сложения
                break; // Завершает ветку сложения
            case '-': // Разбирает знак вычитания
                if (!is_at_end(l) && peek(l) == '=') { // Проверяет присваивание вычитанием
                    advance(l); // Потребляет знак равенства
                    tokens[count++] = make_token(TOK_MINUS_ASSIGN, "-=", line); // Создаёт присваивание вычитанием
                } else { // Обрабатывает обычное вычитание
                    tokens[count++] = make_token(TOK_MINUS, "-", line); // Создаёт токен вычитания
                } // Конец веток знака вычитания
                break; // Завершает ветку вычитания
            case '*': // Разбирает знак умножения
                if (!is_at_end(l) && peek(l) == '=') { // Проверяет присваивание умножением
                    advance(l); // Потребляет знак равенства
                    tokens[count++] = make_token(TOK_STAR_ASSIGN, "*=", line); // Создаёт присваивание умножением
                } else { // Обрабатывает обычное умножение
                    tokens[count++] = make_token(TOK_STAR, "*", line); // Создаёт токен умножения
                } // Конец веток знака умножения
                break; // Завершает ветку умножения
            case '/': // Разбирает знак деления
                if (!is_at_end(l) && peek(l) == '=') { // Проверяет присваивание делением
                    advance(l); // Потребляет знак равенства
                    tokens[count++] = make_token(TOK_SLASH_ASSIGN, "/=", line); // Создаёт присваивание делением
                } else { // Обрабатывает обычное деление
                    tokens[count++] = make_token(TOK_SLASH, "/", line); // Создаёт токен деления
                } // Конец веток знака деления
                break; // Завершает ветку деления
            case '(': tokens[count++] = make_token(TOK_LPAREN, "(", line); break; // Создаёт левую скобку
            case ')': tokens[count++] = make_token(TOK_RPAREN, ")", line); break; // Создаёт правую скобку
            case '{': tokens[count++] = make_token(TOK_LBRACE, "{", line); break; // Создаёт левую фигурную скобку
            case '}': tokens[count++] = make_token(TOK_RBRACE, "}", line); break; // Создаёт правую фигурную скобку
            case ';': tokens[count++] = make_token(TOK_SEMICOLON, ";", line); break; // Создаёт точку с запятой
            case ',': tokens[count++] = make_token(TOK_COMMA, ",", line); break; // Создаёт запятую

            case '\'': { // Начинает чтение символьного литерала
                unsigned char value; // Резервирует переменную для кода символа
                if (read_char_value(l, line, &value)) { // Проверяет и декодирует ASCII-символ
                    char text[4]; // Резервирует место для десятичного кода ASCII
                    snprintf(text, sizeof(text), "%u", (unsigned int)value); // Сохраняет код как текст токена
                    tokens[count++] = make_token(TOK_CHAR_LITERAL, text, line); // Создаёт токен символьного литерала
                } // Завершает обработку допустимого символьного литерала
                break; // Завершает ветку символьного литерала
            } // Завершает ветку обработки одинарных кавычек
            
            // === ОБНОВЛЕННАЯ ОБРАБОТКА СТРОК ===
            case '"': { // Начинает чтение строкового литерала
                size_t start = l->pos; // Запоминает начало содержимого строки
                // 1. Читаем сырую строку, учитывая экранирование
                while (!is_at_end(l) && peek(l) != '"') { // Ищет закрывающую кавычку строки
                    if (peek(l) == '\\') { // Обрабатывает начало экранирования
                        advance(l); // Пропускаем слэш
                        if (is_at_end(l)) break; // Останавливаем чтение на обрыве строки
                    } // Конец ветки обратного слэша
                    advance(l); // Читаем следующий символ содержимого
                } // Конец цикла чтения сырой строки
                if (is_at_end(l)) { // Проверяет отсутствие закрывающей кавычки
                    lexer_error_unexpected(l, '"'); // Сообщает о незакрытой строке
                    break; // Прерывает обработку литерала
                } // Конец ветки незакрытой строки
                
                char* raw = substr_dup(l, start, l->pos - start); // Копирует сырое содержимое строки
                advance(l); // Пропускаем закрывающую кавычку

                // 2. Обрабатываем экранированные последовательности (\n, \", \\)
                char* processed = xmalloc(strlen(raw) + 1); // Выделяет буфер для обработанной строки
                int j = 0; // Содержит позицию записи в буфер
                for (int i = 0; raw[i] != '\0'; i++) { // Обходит все символы сырой строки
                    if (raw[i] == '\\' && raw[i+1] == 'n') { // Обрабатывает перевод строки
                        processed[j++] = '\n'; // Записывает символ перевода строки
                        i++; // Пропускает символ n
                    } else if (raw[i] == '\\' && raw[i+1] == '"') { // Обрабатывает экранированную кавычку
                        processed[j++] = '"'; // Записывает кавычку
                        i++; // Пропускает символ кавычки
                    } else if (raw[i] == '\\' && raw[i+1] == '\\') { // Обрабатывает экранированный обратный слэш
                        processed[j++] = '\\'; // Записывает обратный слэш
                        i++; // Пропускает второй слэш
                    } else { // Обрабатывает обычный символ строки
                        processed[j++] = raw[i]; // Копирует обычный символ без изменений
                    } // Конец ветки обработки символа строки
                } // Конец цикла обработки экранирования
                processed[j] = '\0'; // Завершает обработанную строку нулём
                free(raw); // Освобождает временное сырое содержимое

                tokens[count++] = make_token_owned(TOK_STRING, processed, line); // Сохраняет строковый токен
                break; // Завершает ветку строкового литерала
            } // Конец ветки строкового литерала
            
            default:  lexer_error_unexpected(l, c); break; // Сообщает о непредвиденном символе
        } // Конец переключателя символов
    } // Конец цикла токенизации исходника
    
    tokens[count++] = make_token(TOK_END, "", l->line); // Добавляет завершающий токен конца файла
    *out_count = count; // Передаёт наружу число токенов
    return tokens; // Возвращает сформированный массив
} // Конец функции лексического анализа