/*
 * Copyright (c) 2026 Emir (QeZzhi) - Qez Project
 * File: parser.c
 * Created: 2026-12-10 11:50
 */

#include "parser.h" // Подключает объявление самого парсера
#include <errno.h> // Подключает проверку ошибок преобразования чисел
#include <limits.h> // Подключает границы целочисленных типов
#include <math.h> // Подключает проверку вещественных значений
#include <stdio.h> // Подключает вывод диагностических сообщений
#include <stdlib.h> // Подключает преобразования чисел и управление памятью
#include <string.h> // Подключает операции со строками токенов
#include "../common/xalloc.h" // Подключает безопасный выделитель памяти

Parser* parser_create(Token* tokens, int count) { // Создаёт экземпляр парсера
    Parser* p = xmalloc(sizeof(Parser)); // Выделяет память для состояния парсера
    p->toks = tokens; // Связывает парсер с массивом токенов
    p->count = count; // Запоминает число доступных токенов
    p->pos = 0; // Устанавливает начальную позицию анализа
    p->had_error = 0; // Сбрасывает флаг обнаруженной ошибки
    p->loop_depth = 0; // Начинает разбор вне циклов
    p->symbols = NULL; // Таблица типов переменных пока пуста
    p->symbol_count = 0; // Нет объявленных переменных
    p->symbol_capacity = 0; // Массив символов выделится при первом объявлении
    p->scope_depth = 0; // Начинает разбор в области тела main
    p->next_symbol_id = 0; // Начинает уникальную нумерацию затенённых переменных
    p->functions = NULL; // Начинает таблицу сигнатур пустой для текущего файла.
    p->function_count = 0; // Устанавливает число зарегистрированных функций в ноль.
    p->function_capacity = 0; // Отмечает, что массив сигнатур ещё не выделен.
    p->current_return_type = TYPE_UNKNOWN; // До разбора функции тип возврата не задан.
    p->current_function_name = NULL; // До разбора тела нет имени для return-диагностик.
    return p; // Возвращает созданный парсер
} // Завершает создание экземпляра парсера

void parser_destroy(Parser* p) { // Освобождает состояние парсера и его таблицу символов
    for (int i = 0; i < p->symbol_count; i++) { // Освобождает имена оставшихся символов
        free(p->symbols[i].name); // Освобождает исходное имя переменной
        free(p->symbols[i].storage_name); // Освобождает имя переменной в байткоде
    }
    free(p->symbols); // Освобождает массив символов
    for (int i = 0; i < p->function_count; i++) { // Освобождает данные каждой собранной сигнатуры.
        free(p->functions[i].name); // Удаляет скопированное имя функции.
        free(p->functions[i].parameter_types); // Удаляет массив типов параметров.
    } // Завершает очистку сигнатур.
    free(p->functions); // Освобождает общий массив функций.
    free(p); // Освобождает сам парсер
} // Завершает освобождение парсера

static Token peek(const Parser* p) { // Просматривает текущий токен
    if (p->pos >= p->count) return p->toks[p->count - 1]; // Возвращает последний токен за концом потока
    return p->toks[p->pos]; // Возвращает токен в текущей позиции
} // Завершает просмотр текущего токена

static Token previous(const Parser* p) { return p->toks[p->pos - 1]; } // Возвращает только что потребленный токен

static Token advance(Parser* p) { // Потребляет текущий токен
    Token token = peek(p); // Запоминает просмотренный токен
    if (p->pos < p->count) p->pos++; // Продвигает позицию внутри потока
    return token; // Возвращает потребленный токен
} // Завершает потребление токена

static int check(const Parser* p, TokenType type) { return peek(p).type == type; } // Проверяет тип текущего токена

static int match(Parser* p, TokenType type) { // Потребляет токен заданного типа
    if (!check(p, type)) return 0; // Отказывает при несовпадении типа
    advance(p); // Потребляет совпавший токен
    return 1; // Сообщает об успешном совпадении
} // Завершает проверку совпадения токена

static int is_assignment_operator(TokenType type) { // Проверяет операторы присваивания
    return type == TOK_ASSIGN || type == TOK_PLUS_ASSIGN || // Учитывает обычное и присваивание с плюсом
           type == TOK_MINUS_ASSIGN || type == TOK_STAR_ASSIGN || // Учитывает присваивания с минусом и умножением
           type == TOK_SLASH_ASSIGN; // Завершает проверку присваивания с делением
} // Завершает проверку типов операторов присваивания

static void parser_error(Parser* p, int line, const char* message) { // Регистрирует синтаксическую ошибку
    if (!p->had_error) { // Выводит только первое диагностическое сообщение
        fprintf(stderr, "error:%d: %s\n", line, message); // Формирует строку ошибки
    } // Завершает вывод первого диагностического сообщения
    p->had_error = 1; // Запоминает наличие ошибки
} // Завершает регистрацию синтаксической ошибки

static void parser_error_expected(Parser* p, TokenType expected) { // Формирует ошибку несоответствия типа
    char message[128]; // Резервирует текст диагностики
    snprintf(message, sizeof(message), "expected %s but found %s", // Формирует описание ожидания
             token_type_name(expected), token_type_name(peek(p).type)); // Подставляет типы токенов
    parser_error(p, peek(p).line, message); // Сообщает об ошибке на строке токена
} // Завершает формирование стандартной ошибки типа

static int expect(Parser* p, TokenType type, Token* out) { // Требует заданный токен
    if (!check(p, type)) { // Проверяет обязательный тип
        parser_error_expected(p, type); // Сообщает о несоответствии
        return 0; // Сигнализирует об ошибке
    } // Завершает текущую конструкцию или блок
    Token token = advance(p); // Потребляет и сохраняет токен
    if (out) *out = token; // Передает токен вызывающему коду
    return 1; // Подтверждает успешное требование
} // Завершает проверку обязательного типа токена

static ASTNode* parse_expression(Parser* p); // Предварительно объявляет разбор выражения
static ASTNode* parse_logical_or(Parser* p); // Предварительно объявляет разбор логического ИЛИ
static ASTNode* parse_logical_and(Parser* p); // Предварительно объявляет разбор логического И
static ASTNode* parse_comparison(Parser* p); // Предварительно объявляет разбор сравнений
static ASTNode* parse_term(Parser* p); // Предварительно объявляет разбор слагаемых
static ASTNode* parse_factor(Parser* p); // Предварительно объявляет разбор множителей
static ASTNode* parse_primary(Parser* p); // Предварительно объявляет разбор атомарных элементов
static ASTNode* parse_statement(Parser* p); // Предварительно объявляет разбор операторов

static const char* value_type_name(ValueType type) { // Возвращает имя типа для диагностики.
    switch (type) {
        case TYPE_UNKNOWN: return "unknown";
        case TYPE_INT: return "int";
        case TYPE_STRING: return "string";
        case TYPE_CHAR: return "char";
        case TYPE_SHORT: return "short";
        case TYPE_FLOAT: return "float";
        case TYPE_LONG: return "long";
        case TYPE_BOOL: return "bool";
        case TYPE_DOUBLE: return "double";
        case TYPE_VOID: return "void"; // Показывает ключевое слово void в сообщениях об ошибках.
    }
    return "unknown";
} // Завершает получение имени типа.

static ValueType token_value_type(TokenType type, int allow_void) { // Преобразует типовой токен в тип AST.
    switch (type) { // Сопоставляет синтаксис декларации внутреннему перечислению.
        case TOK_INT: return TYPE_INT; // Сохраняет тип int для проверки и codegen.
        case TOK_SHORT: return TYPE_SHORT; // Сохраняет тип short из объявления.
        case TOK_FLOAT: return TYPE_FLOAT; // Сохраняет тип float из объявления.
        case TOK_LONG: return TYPE_LONG; // Сохраняет тип long из объявления.
        case TOK_DOUBLE: return TYPE_DOUBLE; // Сохраняет тип double из объявления.
        case TOK_STRING_TYPE: return TYPE_STRING; // Разрешает строковые параметры и результаты.
        case TOK_CHAR_TYPE: return TYPE_CHAR; // Разрешает символьные параметры и результаты.
        case TOK_BOOL: return TYPE_BOOL; // Разрешает логические параметры и результаты.
        case TOK_VOID: return allow_void ? TYPE_VOID : TYPE_UNKNOWN; // Запрещает void там, где нужен тип значения.
        default: return TYPE_UNKNOWN; // Сигнализирует о токене, не являющемся типом.
    } // Завершает сопоставление токенов.
} // Завершает преобразование типового токена.

static ParserFunction* find_function(Parser* p, const char* name) { // Ищет сигнатуру по имени функции.
    for (int i = 0; i < p->function_count; i++) { // Перебирает уже собранные функции файла.
        if (strcmp(p->functions[i].name, name) == 0) return &p->functions[i]; // Возвращает совпавшую сигнатуру.
    } // Завершает поиск по таблице.
    return NULL; // Показывает, что функция не объявлена.
} // Завершает поиск функции.

static ParserFunction* register_function(Parser* p, const char* name, // Принимает имя функции для таблицы сигнатур.
                                         ValueType return_type, // Принимает объявленный тип результата.
                                         const ValueType* parameter_types, // Принимает типы всех параметров.
                                         int parameter_count) { // Добавляет функцию в таблицу сигнатур.
    ParserFunction* existing = find_function(p, name); // Проверяет, не зарегистрировано ли имя ранее.
    if (existing) return existing; // Не создаёт второй объект для уже известного имени.
    if (p->function_count == p->function_capacity) { // Проверяет необходимость расширить массив.
        p->function_capacity = p->function_capacity ? p->function_capacity * 2 : 8; // Выбирает начальную или удвоенную ёмкость.
        p->functions = xrealloc(p->functions, // Сохраняет ранее собранные сигнатуры при росте.
                                sizeof(ParserFunction) * (size_t)p->function_capacity); // Выделяет место для новых элементов.
    } // Завершает расширение массива.
    ParserFunction* function = &p->functions[p->function_count++]; // Выделяет следующий элемент таблицы.
    function->name = xstrdup(name); // Копирует имя для независимого владения строкой.
    function->return_type = return_type; // Запоминает тип результата функции.
    function->parameter_count = parameter_count; // Запоминает число ожидаемых аргументов.
    function->defined = 0; // Помечает, что тело ещё не обработано основным парсером.
    function->parameter_types = NULL; // Инициализирует массив типов до возможного выделения.
    if (parameter_count > 0) { // Выделяет массив только для непустой сигнатуры.
        function->parameter_types = xmalloc(sizeof(ValueType) * (size_t)parameter_count); // Резервирует тип для каждого параметра.
        memcpy(function->parameter_types, parameter_types, // Копирует сигнатуру для последующей проверки вызовов.
               sizeof(ValueType) * (size_t)parameter_count); // Ограничивает копирование числом параметров.
    } // Завершает копирование типов.
    return function; // Возвращает зарегистрированную запись.
} // Завершает регистрацию функции.

static void collect_function_signatures(Parser* p) { // Предварительно собирает сигнатуры для прямых и последующих вызовов.
    int pos = 0; // Начинает просмотр с первого токена программы.
    while (pos < p->count && p->toks[pos].type != TOK_END) { // Идёт до конца потока токенов.
        ValueType return_type = token_value_type(p->toks[pos++].type, 1); // Читает тип результата очередной функции.
        if (return_type == TYPE_UNKNOWN || pos + 1 >= p->count || // Прерывает предварительный просмотр при неверном начале.
            p->toks[pos].type != TOK_IDENT || p->toks[pos + 1].type != TOK_LPAREN) { // Проверяет начало объявления функции.
            return; // Оставляет синтаксическую диагностику основному парсеру.
        } // Завершает распознавание заголовка.
        Token name = p->toks[pos++]; // Сохраняет имя функции для записи сигнатуры.
        pos++; // Пропускает открывающую скобку списка параметров.

        ValueType* parameter_types = NULL; // Хранит типы параметров до регистрации функции.
        int parameter_count = 0; // Считает распознанные параметры.
        int parameter_capacity = 0; // Отслеживает выделенную ёмкость временного массива.
        int valid = 1; // Позволяет прервать предварительный проход на неверном заголовке.
        if (p->toks[pos].type == TOK_VOID) { // Принимает void как обозначение пустого списка параметров.
            pos++; // Пропускает токен void.
            if (p->toks[pos].type != TOK_RPAREN) valid = 0; // Проверяет, что после void сразу закрывающая скобка.
        } else if (p->toks[pos].type != TOK_RPAREN) { // Разбирает список, если параметры присутствуют.
            for (;;) { // Читает параметры до конца списка.
                if (pos >= p->count) { valid = 0; break; } // Защищает просмотр при неполном файле.
                ValueType type = token_value_type(p->toks[pos++].type, 0); // Читает тип параметра, запрещая void.
                if (type == TYPE_UNKNOWN || pos >= p->count || // Проверяет тип и наличие следующего токена.
                    p->toks[pos].type != TOK_IDENT) { // Требует имя после корректного типа.
                    valid = 0; // Помечает заголовок непригодным для предварительной регистрации.
                    break; // Передаёт восстановление ошибок основному парсеру.
                } // Завершает проверку имени параметра.
                pos++; // Пропускает имя параметра.
                if (parameter_count == parameter_capacity) { // Расширяет временный массив при необходимости.
                    parameter_capacity = parameter_capacity ? parameter_capacity * 2 : 4; // Удваивает ёмкость с небольшой начальной базой.
                    parameter_types = xrealloc(parameter_types, // Сохраняет накопленные типы при изменении размера.
                        sizeof(ValueType) * (size_t)parameter_capacity); // Выделяет место для дополнительного параметра.
                } // Завершает расширение списка типов.
                parameter_types[parameter_count++] = type; // Добавляет тип текущего параметра в сигнатуру.
                if (p->toks[pos].type != TOK_COMMA) break; // Останавливается, если список достиг закрывающей скобки.
                pos++; // Переходит к типу следующего параметра.
            } // Завершает просмотр списка параметров.
        } // Завершает обработку списка параметров.
        if (!valid || pos >= p->count || p->toks[pos].type != TOK_RPAREN) { // Проверяет завершённость заголовка.
            free(parameter_types); // Очищает временную память при ошибочном списке.
            return; // Оставляет точную диагностику основному парсеру.
        } // Завершает проверку закрывающей скобки.
        pos++; // Пропускает закрывающую скобку параметров.
        if (pos >= p->count || p->toks[pos].type != TOK_LBRACE) { // Предварительно регистрирует только определения с телом.
            free(parameter_types); // Освобождает типы неподдерживаемой декларации-прототипа.
            return; // Передаёт обработку неподдерживаемого синтаксиса основному парсеру.
        } // Завершает проверку начала тела.
        register_function(p, name.value, return_type, parameter_types, parameter_count); // Делает сигнатуру доступной последующим вызовам.
        free(parameter_types); // Освобождает временный массив после копирования в таблицу.

        int depth = 0; // Считает вложенные фигурные скобки тела функции.
        do { // Пропускает тело целиком, не разбирая его на этом проходе.
            if (p->toks[pos].type == TOK_LBRACE) depth++; // Учитывает начало вложенного блока.
            else if (p->toks[pos].type == TOK_RBRACE) depth--; // Учитывает конец вложенного блока.
            pos++; // Переходит к следующему токену тела.
        } while (pos < p->count && depth > 0); // Продолжает, пока не закрыто тело функции.
        if (depth != 0) return; // Останавливается, если исходник закончился внутри блока.
    } // Завершает сбор сигнатур файла.
} // Завершает предварительный проход по функциям.

static ParserSymbol* find_symbol(Parser* p, const char* name) { // Ищет активную переменную по исходному имени.
    for (int i = p->symbol_count - 1; i >= 0; i--) { // Ищет с конца, чтобы учитывать повторное объявление.
        if (strcmp(p->symbols[i].name, name) == 0) return &p->symbols[i]; // Возвращает ближайшее объявление.
    }
    return NULL; // Переменная не объявлена в доступной области.
} // Завершает поиск типа переменной.

static ValueType lookup_storage_type(const Parser* p, const char* name) { // Ищет тип переменной по имени в AST.
    for (int i = p->symbol_count - 1; i >= 0; i--) { // Ищет только активные объявления.
        if (strcmp(p->symbols[i].storage_name, name) == 0) return p->symbols[i].type; // Возвращает тип найденной переменной.
    }
    return TYPE_UNKNOWN; // Неизвестный тип для отсутствующего символа.
} // Завершает поиск типа переменной AST.

static int has_symbol_in_scope(const Parser* p, const char* name) { // Проверяет повторное объявление в текущем блоке.
    for (int i = p->symbol_count - 1; i >= 0; i--) { // Проходит активные объявления от ближайшего к внешнему.
        if (p->symbols[i].scope_depth < p->scope_depth) return 0; // Дальше находятся только внешние области.
        if (strcmp(p->symbols[i].name, name) == 0) return 1; // Имя уже занято в этой области.
    }
    return 0; // Повторного объявления в текущем блоке нет.
} // Завершает проверку повторного объявления.

static void begin_scope(Parser* p) { // Входит в новую область видимости блока.
    p->scope_depth++; // Увеличивает глубину для локальных объявлений.
} // Завершает вход в область.

static void end_scope(Parser* p) { // Удаляет символы блока после выхода из него.
    while (p->symbol_count > 0 &&
           p->symbols[p->symbol_count - 1].scope_depth == p->scope_depth) { // Удаляет только объявления текущего блока.
        p->symbol_count--; // Исключает символ из дальнейшего поиска.
        free(p->symbols[p->symbol_count].name); // Освобождает исходное имя.
        free(p->symbols[p->symbol_count].storage_name); // Освобождает имя для байткода.
    }
    p->scope_depth--; // Возвращается к внешней области.
} // Завершает выход из области.

static int begin_variable_declaration(Parser* p, Token name, ValueType type) { // Регистрирует имя до разбора инициализатора.
    if (has_symbol_in_scope(p, name.value)) { // Запрещает повторное имя только в текущем блоке.
        char message[128]; // Резервирует текст диагностики.
        snprintf(message, sizeof(message), "variable '%s' is already declared in this scope",
                 name.value); // Указывает конфликтующее имя.
        parser_error(p, name.line, message); // Сообщает о дублирующем объявлении.
        return -1; // Не продолжает разбор неверного объявления.
    }

    if (p->symbol_count == p->symbol_capacity) { // Проверяет, нужно ли увеличить массив.
        p->symbol_capacity = p->symbol_capacity ? p->symbol_capacity * 2 : 8; // Удваивает массив или выделяет первую ёмкость.
        p->symbols = xrealloc(p->symbols,
                              sizeof(ParserSymbol) * (size_t)p->symbol_capacity); // Расширяет хранилище символов.
    }
    ParserSymbol* shadowed = find_symbol(p, name.value); // Проверяет, скрывает ли новое объявление внешнее.
    ParserSymbol* symbol = &p->symbols[p->symbol_count]; // Выбирает место нового символа.
    symbol->name = xstrdup(name.value); // Копирует исходное имя для поиска и диагностики.
    if (shadowed) { // Разводит хранилище одноимённых переменных из разных областей.
        char storage_name[64]; // Буфер внутреннего имени, недоступного синтаксису Qora.
        snprintf(storage_name, sizeof(storage_name), "@qcc_var_%u", p->next_symbol_id++); // Делает VM-ключ уникальным.
        symbol->storage_name = xstrdup(storage_name); // Сохраняет отдельное имя для codegen.
    } else {
        symbol->storage_name = xstrdup(name.value); // Не меняет имена обычных переменных в байткоде.
    }
    symbol->type = type; // Сохраняет объявленный или выводимый тип.
    symbol->scope_depth = p->scope_depth; // Запоминает область объявления.
    symbol->initialized = 0; // Инициализатор ещё не разобран.
    return p->symbol_count++; // Возвращает индекс для завершения объявления.
} // Завершает регистрацию объявления.

static int is_numeric_type(ValueType type) { // Проверяет типы, которые VM считает числовыми.
    return type == TYPE_INT || type == TYPE_SHORT || type == TYPE_FLOAT ||
           type == TYPE_LONG || type == TYPE_BOOL || type == TYPE_DOUBLE ||
           type == TYPE_CHAR;
} // Завершает проверку числового типа.

static ValueType promote_numeric_types(ValueType left, ValueType right) { // Выбирает тип результата арифметики VM.
    if (!is_numeric_type(left) || !is_numeric_type(right)) return TYPE_UNKNOWN; // Отклоняет нечисловые операнды.
    if (left == TYPE_DOUBLE || right == TYPE_DOUBLE) return TYPE_DOUBLE; // Double имеет наивысший приоритет.
    if (left == TYPE_FLOAT || right == TYPE_FLOAT) return TYPE_FLOAT; // Затем следует float.
    if (left == TYPE_LONG || right == TYPE_LONG) return TYPE_LONG; // Затем следует 64-битное целое.
    if (left == TYPE_INT || right == TYPE_INT || left == TYPE_SHORT || right == TYPE_SHORT) return TYPE_INT; // Bool/char арифметика VM становится int.
    return TYPE_INT; // Арифметика двух bool/char также возвращает int.
} // Завершает определение типа результата арифметики.

static ValueType expression_type(const Parser* p, const ASTNode* expression) { // Выводит тип узла AST для проверки инициализатора.
    if (!expression) return TYPE_UNKNOWN; // Защищает проверку от отсутствующего выражения.
    switch (expression->type) {
        case NODE_NUMBER: return TYPE_INT;
        case NODE_FLOAT: return TYPE_FLOAT;
        case NODE_LONG: return TYPE_LONG;
        case NODE_BOOL: return TYPE_BOOL;
        case NODE_DOUBLE: return TYPE_DOUBLE;
        case NODE_STRING: return TYPE_STRING;
        case NODE_CHAR: return TYPE_CHAR;
        case NODE_VAR: return lookup_storage_type(p, ((const VarNode*)expression)->name);
        case NODE_CALL: return ((const CallNode*)expression)->return_type; // Использует объявленный тип результата вызванной функции.
        case NODE_BINARY_OP: {
            const BinaryOpNode* binary = (const BinaryOpNode*)expression;
            if (strcmp(binary->op, "==") == 0 || strcmp(binary->op, "!=") == 0 ||
                strcmp(binary->op, ">") == 0 || strcmp(binary->op, ">=") == 0 ||
                strcmp(binary->op, "<") == 0 || strcmp(binary->op, "<=") == 0 ||
                strcmp(binary->op, "&&") == 0 || strcmp(binary->op, "||") == 0) return TYPE_BOOL;
            return promote_numeric_types(expression_type(p, binary->left),
                                         expression_type(p, binary->right));
        }
        case NODE_UNARY_OP: {
            const UnaryOpNode* unary = (const UnaryOpNode*)expression;
            if (strcmp(unary->op, "!") == 0) return TYPE_BOOL;
            if (strcmp(unary->op, "u-") == 0) {
                ValueType operand_type = expression_type(p, unary->operand);
                if (operand_type == TYPE_BOOL || operand_type == TYPE_CHAR ||
                    operand_type == TYPE_SHORT) return TYPE_INT;
                return is_numeric_type(operand_type) ? operand_type : TYPE_UNKNOWN;
            }
            return TYPE_UNKNOWN;
        }
        default: return TYPE_UNKNOWN;
    }
} // Завершает вывод типа выражения.

static int can_initialize(ValueType target, ValueType source) { // Разрешает только реализованные типовые преобразования.
    if (target == source) return 1; // Точное совпадение не требует преобразования.
    if (source == TYPE_UNKNOWN) return 0; // Неизвестный тип нельзя считать безопасно совместимым.
    if ((target == TYPE_INT || target == TYPE_SHORT) &&
        (source == TYPE_INT || source == TYPE_SHORT)) return 1; // Оба типа хранятся как VM int.
    if (target == TYPE_FLOAT || target == TYPE_DOUBLE) return is_numeric_type(source); // Codegen/VM поддерживают числовое преобразование.
    if (target == TYPE_LONG) { // OP_TO_LONG поддерживает все типы, кроме double.
        return source == TYPE_INT || source == TYPE_SHORT || source == TYPE_FLOAT ||
               source == TYPE_LONG || source == TYPE_BOOL || source == TYPE_CHAR;
    }
    if (target == TYPE_BOOL) return is_numeric_type(source); // OP_TO_BOOL проверяет, что значение равно 0 или 1.
    return 0; // Строки и символы не преобразуются из других типов.
} // Завершает проверку совместимости типов.

static ASTNode* finish_variable_declaration(Parser* p, Token name, int symbol_index,
                                            ValueType declared_type, ASTNode* value) { // Проверяет тип и завершает объявление.
    ParserSymbol* symbol = &p->symbols[symbol_index]; // Получает зарезервированный символ.
    ValueType source_type = expression_type(p, value); // Определяет статический тип значения.
    ValueType variable_type = declared_type == TYPE_UNKNOWN ? source_type : declared_type; // Для let выводит тип из инициализатора.
    if (source_type == TYPE_UNKNOWN || source_type == TYPE_VOID) { // Запрещает инициализировать переменную вызовом без значения.
        parser_error(p, name.line, "initializer must produce a value"); // Объясняет отсутствие допустимого значения.
        ast_free(value); // Освобождает выражение, которое не попадёт в AST.
        return NULL; // Останавливает разбор неверного объявления.
    } // Завершает проверку результата инициализатора.
    if (declared_type != TYPE_UNKNOWN && !can_initialize(declared_type, source_type)) { // Проверяет явное объявление.
        char message[128]; // Резервирует текст диагностики.
        snprintf(message, sizeof(message), "cannot initialize %s with %s",
                 value_type_name(declared_type), value_type_name(source_type)); // Указывает оба несовместимых типа.
        parser_error(p, name.line, message); // Сообщает пользователю об ошибке компиляции.
        ast_free(value); // Освобождает выражение, которое не попадёт в AST.
        return NULL; // Не допускает генерацию байткода для неверного объявления.
    }

    symbol->type = variable_type; // Сохраняет окончательный тип объявления.
    symbol->initialized = 1; // Инициализатор завершён, чтение переменной разрешено.
    return ast_let_create(symbol->storage_name, declared_type, value); // Создаёт AST-узел с VM-именем переменной.
} // Завершает проверку объявления.

static ASTNode* parse_variable_declaration(Parser* p, ValueType declared_type) { // Разбирает объявление с проверкой области видимости.
    Token name; // Резервирует исходное имя переменной.
    if (!expect(p, TOK_IDENT, &name)) return NULL; // Требует имя переменной.
    int symbol_index = begin_variable_declaration(p, name, declared_type); // Регистрирует имя до чтения инициализатора.
    if (symbol_index < 0) return NULL; // Прерывает разбор при повторном объявлении.
    if (!expect(p, TOK_ASSIGN, NULL)) return NULL; // Требует инициализатор.

    ASTNode* value = parse_expression(p); // Разбирает выражение инициализатора.
    if (!value) return NULL; // Прерывает разбор при ошибке выражения.
    if (!expect(p, TOK_SEMICOLON, NULL)) { // Требует завершение объявления.
        ast_free(value); // Освобождает выражение при синтаксической ошибке.
        return NULL; // Передаёт признак ошибки.
    }

    return finish_variable_declaration(p, name, symbol_index, declared_type, value); // Проверяет тип и помечает переменную инициализированной.
} // Завершает разбор объявления.

static ASTNode* parse_binary_right(Parser* p, ASTNode* left, ASTNode* (*operand)(Parser*)) { // Собирает бинарную операцию
    Token operator = advance(p); // Сохраняет оператор для проверки типов и диагностики.
    ASTNode* right = operand(p); // Разбирает правый операнд
    if (!right) { // Проверяет сбой правого операнда
        ast_free(left); // Освобождает уже собранную левую часть
        return NULL; // Передаёт признак ошибки
    } // Завершает разбор бинарной операции
    ValueType left_type = expression_type(p, left); // Получает тип левого операнда для проверки оператора.
    ValueType right_type = expression_type(p, right); // Получает тип правого операнда.
    int valid = 0; // До проверки считает пару типов недопустимой.
    if (operator.type == TOK_PLUS || operator.type == TOK_MINUS || // Распознаёт арифметические операторы.
        operator.type == TOK_STAR || operator.type == TOK_SLASH) { // Проверяет умножение и деление.
        valid = is_numeric_type(left_type) && is_numeric_type(right_type); // Требует числа для арифметики.
    } else if (operator.type == TOK_AND || operator.type == TOK_OR) { // Разрешает логические операнды любого значения.
        valid = left_type != TYPE_UNKNOWN && left_type != TYPE_VOID && // Исключает неизвестный тип и отсутствие значения.
                right_type != TYPE_UNKNOWN && right_type != TYPE_VOID; // Проверяет те же условия для второго аргумента.
    } else if (operator.type == TOK_EQUAL_EQUAL || operator.type == TOK_NOT_EQUAL) { // Обрабатывает равенство и неравенство.
        valid = (is_numeric_type(left_type) && is_numeric_type(right_type)) || // Разрешает сравнивать числа между собой.
                (left_type == TYPE_STRING && right_type == TYPE_STRING); // Разрешает сравнивать две строки.
    } else if (operator.type == TOK_GREATER || operator.type == TOK_GREATER_EQUAL || // Проверяет операторы сравнения порядка.
               operator.type == TOK_LESS || operator.type == TOK_LESS_EQUAL) { // Учитывает меньше и меньше-или-равно.
        valid = is_numeric_type(left_type) && is_numeric_type(right_type); // Требует числовую пару для сравнения.
    } // Завершает выбор правил типов оператора.
    if (!valid) { // Не создаёт бинарный узел для недопустимых типов.
        char message[160]; // Резервирует буфер для диагностического сообщения.
        snprintf(message, sizeof(message), "operator '%s' does not accept %s and %s", // Формирует объяснение ошибки типов.
                 operator.value, value_type_name(left_type), value_type_name(right_type)); // Указывает оператор и типы.
        parser_error(p, operator.line, message); // Выводит ошибку у места оператора.
        ast_free(left); // Освобождает левое поддерево при отклонении выражения.
        ast_free(right); // Освобождает правое поддерево при отклонении выражения.
        return NULL; // Передаёт вызывающему коду признак ошибки.
    } // Завершает обработку несовместимых типов.
    return ast_binary_create(operator.value, left, right); // Создаёт проверенный бинарный узел.
} // Завершает текущую конструкцию или блок

static ASTNode* parse_expression(Parser* p) { // Разбирает выражение целиком
    return parse_logical_or(p); // Начинает с самой низкоприоритетной операции.
} // Завершает разбор выражения

static ASTNode* parse_logical_or(Parser* p) { // Разбирает логическое ИЛИ с низшим приоритетом.
    ASTNode* left = parse_logical_and(p); // Сначала разбирает операцию более высокого приоритета.
    if (!left) return NULL; // Прерывает разбор при отсутствии левой части.
    while (check(p, TOK_OR)) { // Обрабатывает последовательность логических ИЛИ.
        ASTNode* node = parse_binary_right(p, left, parse_logical_and); // Собирает очередную операцию ИЛИ.
        if (!node) return NULL; // Прерывает разбор при ошибке правого операнда.
        left = node; // Продолжает слева направо.
    }
    return left; // Возвращает собранное логическое выражение.
} // Завершает разбор логического ИЛИ.

static ASTNode* parse_logical_and(Parser* p) { // Разбирает логическое И.
    ASTNode* left = parse_comparison(p); // Сравнения имеют более высокий приоритет.
    if (!left) return NULL; // Прерывает разбор при отсутствии левой части.
    while (check(p, TOK_AND)) { // Обрабатывает последовательность логических И.
        ASTNode* node = parse_binary_right(p, left, parse_comparison); // Собирает очередную операцию И.
        if (!node) return NULL; // Прерывает разбор при ошибке правого операнда.
        left = node; // Продолжает слева направо.
    }
    return left; // Возвращает собранное логическое выражение.
} // Завершает разбор логического И.

static ASTNode* parse_comparison(Parser* p) { // Разбирает операторы сравнения.
    ASTNode* left = parse_term(p); // Сначала разбирает арифметическое выражение.
    if (!left) return NULL; // Прерывает разбор при отсутствии левой части.
    while (check(p, TOK_EQUAL_EQUAL) || check(p, TOK_NOT_EQUAL) ||
           check(p, TOK_GREATER) || check(p, TOK_GREATER_EQUAL) ||
           check(p, TOK_LESS) || check(p, TOK_LESS_EQUAL)) { // Обрабатывает все формы сравнения.
        ASTNode* node = parse_binary_right(p, left, parse_term); // Собирает сравнение.
        if (!node) return NULL; // Прерывает разбор при ошибке правого операнда.
        left = node; // Продолжает слева направо.
    }
    return left; // Возвращает выражение со сравнениями.
} // Завершает разбор сравнений.

static ASTNode* parse_term(Parser* p) { // Разбирает сложение и вычитание
    ASTNode* left = parse_factor(p); // Разбирает первый множитель
    if (!left) return NULL; // Прерывает разбор при ошибке

    while (check(p, TOK_PLUS) || check(p, TOK_MINUS)) { // Обрабатывает цепочку сложения
        ASTNode* node = parse_binary_right(p, left, parse_factor); // Собирает очередное слагаемое
        if (!node) return NULL; // Прерывает разбор при сбое узла
        left = node; // Обновляет накопленное выражение
    } // Завершает текущую конструкцию или блок
    return left; // Возвращает разобранную сумму
} // Завершает разбор слагаемых

static ASTNode* parse_factor(Parser* p) { // Разбирает умножение и деление
    ASTNode* left = parse_primary(p); // Разбирает первый атомарный элемент.
    if (!left) return NULL; // Прерывает разбор при ошибке

    while (check(p, TOK_STAR) || check(p, TOK_SLASH)) { // Обрабатывает цепочку умножения
        ASTNode* node = parse_binary_right(p, left, parse_primary); // Собирает очередный множитель
        if (!node) return NULL; // Прерывает разбор при сбое узла
        left = node; // Обновляет накопленное произведение
    } // Завершает текущую конструкцию или блок
    return left; // Возвращает разобранное произведение
} // Завершает разбор множителей

static ASTNode* parse_function_call(Parser* p, Token name) { // Разбирает вызов и проверяет его по предварительно собранной сигнатуре.
    if (strcmp(name.value, "main") == 0) { // Запрещает повторный вызов точки входа как обычной функции.
        parser_error(p, name.line, "'main' cannot be called as a function"); // Объясняет ограничение языка.
        return NULL; // Не создаёт вызов main.
    } // Завершает проверку имени точки входа.
    ParserFunction* function = find_function(p, name.value); // Ищет сигнатуру по имени вызова.
    if (!function) { // Отклоняет функции, не объявленные в этом файле.
        char message[128]; // Резервирует буфер диагностики.
        snprintf(message, sizeof(message), "call to undeclared function '%s'", name.value); // Добавляет неизвестное имя.
        parser_error(p, name.line, message); // Сообщает ошибку у вызова.
        return NULL; // Не создаёт узел необъявленной функции.
    } // Завершает проверку наличия функции.

    ASTNode** arguments = NULL; // Массив выражений будет расти по мере чтения аргументов.
    int argument_count = 0; // Изначально список аргументов пуст.
    int argument_capacity = 0; // Изначально память под аргументы не выделена.
    if (!check(p, TOK_RPAREN)) { // Пропускает цикл разбора для вызова без аргументов.
        for (;;) { // Разбирает аргументы слева направо.
            ASTNode* argument = parse_expression(p); // Считывает очередное выражение аргумента.
            if (!argument) { // Обрабатывает ошибку в выражении аргумента.
                for (int i = 0; i < argument_count; i++) ast_free(arguments[i]); // Освобождает уже собранные выражения.
                free(arguments); // Освобождает контейнер аргументов.
                return NULL; // Передаёт вызывающему коду ошибку разбора.
            } // Завершает обработку ошибочного аргумента.
            if (argument_count == argument_capacity) { // Проверяет, хватает ли места для очередного узла.
                argument_capacity = argument_capacity ? argument_capacity * 2 : 4; // Удваивает массив или выделяет первую ёмкость.
                arguments = xrealloc(arguments, // Сохраняет указатели на уже разобранные аргументы.
                                     sizeof(ASTNode*) * (size_t)argument_capacity); // Выделяет место для новых аргументов.
            } // Завершает расширение массива.
            arguments[argument_count++] = argument; // Добавляет выражение в сохранённом порядке.
            if (!match(p, TOK_COMMA)) break; // Завершает список, если после аргумента нет запятой.
        } // Завершает цикл чтения аргументов.
    } // Завершает обработку необязательного списка аргументов.
    if (!expect(p, TOK_RPAREN, NULL)) { // Требует закрывающую скобку вызова.
        for (int i = 0; i < argument_count; i++) ast_free(arguments[i]); // Освобождает выражения незавершённого вызова.
        free(arguments); // Освобождает массив выражений.
        return NULL; // Передаёт ошибку синтаксиса.
    } // Завершает проверку скобки вызова.

    if (argument_count != function->parameter_count) { // Сверяет число аргументов с объявленной сигнатурой.
        char message[160]; // Резервирует буфер диагностического сообщения.
        snprintf(message, sizeof(message), "function '%s' expects %d argument(s), got %d", // Формирует текст о несовпадении числа.
                 name.value, function->parameter_count, argument_count); // Указывает ожидание и фактическое количество.
        parser_error(p, name.line, message); // Сообщает об ошибке у имени функции.
        for (int i = 0; i < argument_count; i++) ast_free(arguments[i]); // Освобождает узлы отклонённого вызова.
        free(arguments); // Освобождает массив аргументов.
        return NULL; // Не допускает появления вызова с неверной арностью.
    } // Завершает проверку количества аргументов.

    ValueType* parameter_types = NULL; // Подготавливает типы для конверсии аргументов в codegen.
    if (argument_count > 0) { // Выделяет массив только при наличии параметров.
        parameter_types = xmalloc(sizeof(ValueType) * (size_t)argument_count); // Резервирует тип для каждого аргумента.
        memcpy(parameter_types, function->parameter_types, // Копирует ожидаемые типы из сигнатуры.
               sizeof(ValueType) * (size_t)argument_count); // Ограничивает копию фактическим размером списка.
    } // Завершает копирование типов параметров.
    for (int i = 0; i < argument_count; i++) { // Проверяет соответствие каждого аргумента параметру.
        ValueType actual = expression_type(p, arguments[i]); // Получает тип текущего выражения.
        if (!can_initialize(parameter_types[i], actual)) { // Отклоняет несовместимые типы до генерации байткода.
            char message[160]; // Резервирует буфер типовой диагностики.
            snprintf(message, sizeof(message), // Начинает формирование сообщения о несовпадении типов.
                     "argument %d of '%s' expects %s, got %s", // Описывает ожидаемый и фактический тип.
                     i + 1, name.value, value_type_name(parameter_types[i]), // Указывает номер аргумента и ожидаемый тип.
                     value_type_name(actual)); // Добавляет фактический тип выражения.
            parser_error(p, name.line, message); // Выводит ошибку в месте вызова.
            for (int j = 0; j < argument_count; j++) ast_free(arguments[j]); // Освобождает все узлы аргументов.
            free(arguments); // Освобождает массив аргументов.
            free(parameter_types); // Освобождает скопированные типы параметров.
            return NULL; // Прерывает разбор некорректного вызова.
        } // Завершает обработку типового несоответствия.
    } // Завершает проверку всей пары списков.
    return ast_call_create(name.value, arguments, parameter_types, // Создаёт AST-узел, передавая ему владение массивами.
                           argument_count, function->return_type); // Сохраняет количество аргументов и тип результата.
} // Завершает разбор вызова функции.

// === ОБНОВЛЕНО: Добавлена обработка строк ===
static ASTNode* parse_primary(Parser* p) { // Разбирает атомарное выражение
    if (check(p, TOK_NOT) || check(p, TOK_MINUS)) { // Унарные операторы связываются сильнее бинарных.
        Token op = advance(p); // Сохраняет операцию для текущего операнда.
        if (op.type == TOK_MINUS) op.type = TOK_UMINUS; // Отличает унарный минус от вычитания.
        ASTNode* operand = parse_primary(p); // Разрешает цепочки вроде !-value.
        if (!operand) return NULL; // Прерывает разбор при ошибке операнда.

        const char* operator_name = op.type == TOK_UMINUS ? "u-" : "!"; // Выбирает имя для AST.
        if (op.type == TOK_UMINUS && !is_numeric_type(expression_type(p, operand))) { // Унарный минус применим только к числам.
            parser_error(p, op.line, "unary '-' requires a numeric operand"); // Объясняет ошибку типов.
            ast_free(operand); // Освобождает отвергнутый операнд.
            return NULL; // Не допускает генерацию некорректного байткода.
        }
        return ast_unary_create(operator_name, operand); // Создаёт унарный AST-узел.
    }

    if (match(p, TOK_NUMBER)) { // Распознаёт числовой литерал
        Token number = previous(p); // Сохраняет разобранный токен числа
        if (strchr(number.value, '.') != NULL) { // Определяет вещественный литерал
            char* end = NULL; // Готовит проверку конца преобразования
            errno = 0; // Сбрасывает состояние ошибки преобразования
            double value = strtod(number.value, &end); // Преобразует текст в вещественное число
            if (errno == ERANGE || !end || *end != '\0' || !isfinite(value)) { // Проверяет допустимость вещественного числа
                parser_error(p, number.line, "floating-point literal is out of range"); // Сообщает о выходе за границы
                return NULL; // Прерывает разбор
            } // Завершает разбор атомарного выражения
            return ast_double_create(value); // Создаёт узел вещественного числа
        } // Завершает текущую конструкцию или блок
        char* end = NULL; // Готовит проверку целочисленного преобразования
        errno = 0; // Сбрасывает состояние ошибки преобразования
        long long value = strtoll(number.value, &end, 10); // Преобразует целое из текста
        if (errno == ERANGE || !end || *end != '\0') { // Проверяет диапазон целого литерала
            parser_error(p, number.line, "integer literal is out of range"); // Сообщает о выходе за границы
            return NULL; // Прерывает разбор
        } // Завершает текущую конструкцию или блок
        if (value < INT_MIN || value > INT_MAX) { // Проверяет требуемый размер целого
            return ast_long_create((int64_t)value); // Создаёт узел широкого целого
        } // Завершает текущую конструкцию или блок
        return ast_number_create((int)value); // Создаёт узел обычного целого
    } // Завершает текущую конструкцию или блок

    if (match(p, TOK_TRUE)) return ast_bool_create(1); // Распознаёт значение «истина»
    if (match(p, TOK_FALSE)) return ast_bool_create(0); // Распознаёт значение «ложь»

    if (match(p, TOK_CHAR_LITERAL)) { // Распознаёт символьный литерал
        Token character = previous(p); // Сохраняет десятичный ASCII-код токена
        char* end = NULL; // Подготавливает проверку полного преобразования кода
        long value = strtol(character.value, &end, 10); // Преобразует текст токена в ASCII-код
        if (!end || *end != '\0' || value < 0 || value > 0x7f) { // Проверяет допустимость ASCII-кода
            parser_error(p, character.line, "invalid ASCII character literal"); // Сообщает о неверном символьном литерале
            return NULL; // Прерывает разбор литерала
        } // Завершает проверку ASCII-кода
        return ast_char_create((unsigned char)value); // Создаёт узел символьного литерала
    } // Завершает обработку символьного литерала

    // Обработка строки "Hello"
    if (match(p, TOK_STRING)) { // Распознаёт строковый литерал
        return ast_string_create(previous(p).value); // Создаёт узел строки
    } // Завершает текущую конструкцию или блок

    if (match(p, TOK_IDENT)) { // Распознаёт имя переменной
        Token name = previous(p); // Сохраняет имя и строку ссылки.
        if (match(p, TOK_LPAREN)) return parse_function_call(p, name); // Разбирает вызов только после открывающей скобки.
        ParserSymbol* symbol = find_symbol(p, name.value); // Ищет переменную в текущей и внешних областях.
        if (!symbol) { // Отклоняет использование до объявления.
            char message[128]; // Резервирует текст диагностики.
            snprintf(message, sizeof(message), "use of undeclared variable '%s'", name.value); // Указывает неизвестное имя.
            parser_error(p, name.line, message); // Сообщает об ошибке пользователю.
            return NULL; // Не создаёт ссылку на неизвестную переменную.
        }
        if (!symbol->initialized) { // Запрещает чтение до завершения инициализатора.
            char message[128]; // Резервирует текст диагностики.
            snprintf(message, sizeof(message), "variable '%s' used before initialization", name.value); // Указывает неинициализированное имя.
            parser_error(p, name.line, message); // Сообщает об ошибке пользователю.
            return NULL; // Не создаёт ссылку на неинициализированное значение.
        }
        return ast_var_create(symbol->storage_name); // Создаёт ссылку с уникальным runtime-именем.
    } // Завершает текущую конструкцию или блок

    if (match(p, TOK_LPAREN)) { // Распознаёт открывающую скобку
        ASTNode* expr = parse_expression(p); // Разбирает выражение внутри скобок
        if (!expr) return NULL; // Прерывает разбор при ошибке выражения
        if (!expect(p, TOK_RPAREN, NULL)) { // Требует закрывающую скобку
            ast_free(expr); // Освобождает частично собранное выражение
            return NULL; // Передаёт признак ошибки
        } // Завершает текущую конструкцию или блок
        return expr; // Возвращает выражение в скобках
    } // Завершает текущую конструкцию или блок

    char message[128]; // Резервирует текст ошибки выражения
    snprintf(message, sizeof(message), "expected expression but found %s", // Формирует сообщение об ошибке
             token_type_name(peek(p).type)); // Подставляет тип найденного токена
    parser_error(p, peek(p).line, message); // Сообщает об ошибке на её строке
    return NULL; // Прерывает разбор выражения
} // Завершает текущую конструкцию или блок

static BlockNode* parse_block(Parser* p) { // Разбирает блок операторов
    if (!expect(p, TOK_LBRACE, NULL)) return NULL; // Требует открывающую фигурную скобку
    begin_scope(p); // Объявления этого блока не должны утекать наружу.
    BlockNode* block = ast_block_create(); // Создаёт узел блока

    while (!check(p, TOK_RBRACE) && !check(p, TOK_END)) { // Разбирает до конца блока
        ASTNode* statement = parse_statement(p); // Разбирает очередной оператор
        if (!statement) { // Проверяет сбой оператора
            ast_free((ASTNode*)block); // Освобождает частично собранный блок
            end_scope(p); // Удаляет объявления незавершённого блока.
            return NULL; // Передаёт признак ошибки
        } // Завершает текущую конструкцию или блок
        ast_block_add(block, statement); // Добавляет оператор в блок
    } // Завершает текущую конструкцию или блок

    if (!expect(p, TOK_RBRACE, NULL)) { // Требует закрывающую скобку блока
        ast_free((ASTNode*)block); // Освобождает блок при синтаксической ошибке
        end_scope(p); // Удаляет объявления незавершённого блока.
        return NULL; // Передаёт признак ошибки
    } // Завершает текущую конструкцию или блок
    end_scope(p); // Скрывает локальные символы после закрывающей скобки.
    return block; // Возвращает разобранный блок
} // Завершает разбор блока операторов

static ASTNode* parse_if_statement(Parser* p) { // Разбирает условный оператор
    if (!expect(p, TOK_LPAREN, NULL)) return NULL; // Требует открывающую скобку условия
    ASTNode* condition = parse_expression(p); // Разбирает условие
    if (!condition) return NULL; // Прерывает разбор при ошибке условия
    ValueType condition_type = expression_type(p, condition); // Получает тип условия до создания узла if.
    if (condition_type == TYPE_VOID || condition_type == TYPE_UNKNOWN) { // Отклоняет отсутствие значения или неизвестный тип.
        parser_error(p, peek(p).line, "if condition must produce a value"); // Объясняет, почему условие недопустимо.
        ast_free(condition); // Освобождает отвергнутое выражение условия.
        return NULL; // Не создаёт некорректный условный узел.
    } // Завершает проверку типа условия.
    if (!expect(p, TOK_RPAREN, NULL)) { // Требует закрывающую скобку условия
        ast_free(condition); // Освобождает условие при ошибке
        return NULL; // Передаёт признак ошибки
    } // Завершает текущую конструкцию или блок

    BlockNode* then_branch = parse_block(p); // Разбирает ветку при истинном условии
    if (!then_branch) { // Проверяет сбой основной ветки
        ast_free(condition); // Освобождает условие
        return NULL; // Передаёт признак ошибки
    } // Завершает текущую конструкцию или блок

    ASTNode* else_branch = NULL; // Инициализирует отсутствующую ветку else
    if (match(p, TOK_ELSE)) { // Проверяет наличие ветки else
        if (match(p, TOK_IF)) { // Распознаёт цепочку else-if
            else_branch = parse_if_statement(p); // Рекурсивно разбирает вложенное условие
        } else { // Завершает проверку вложенного условия и начинает ветку else
            else_branch = (ASTNode*)parse_block(p); // Разбирает обычный блок else
        } // Завершает текущую конструкцию или блок
        if (!else_branch) { // Проверяет сбой ветки else
            ast_free(condition); // Освобождает условие
            ast_free((ASTNode*)then_branch); // Освобождает основную ветку
            return NULL; // Передаёт признак ошибки
        } // Завершает текущую конструкцию или блок
    } // Завершает текущую конструкцию или блок
    return ast_if_create(condition, (ASTNode*)then_branch, else_branch); // Создаёт узел условного оператора
} // Завершает разбор условного оператора

static ASTNode* parse_while_statement(Parser* p) { // Разбирает цикл с предусловием
    if (!expect(p, TOK_LPAREN, NULL)) return NULL; // Требует открывающую скобку условия
    ASTNode* condition = parse_expression(p); // Разбирает условие тем же способом, что и if
    if (!condition) return NULL; // Прерывает разбор при ошибке условия
    ValueType condition_type = expression_type(p, condition); // Получает тип повторно вычисляемого условия цикла.
    if (condition_type == TYPE_VOID || condition_type == TYPE_UNKNOWN) { // Запрещает циклу условие без значения.
        parser_error(p, peek(p).line, "while condition must produce a value"); // Выводит причину отказа.
        ast_free(condition); // Освобождает выражение, не вошедшее в AST.
        return NULL; // Останавливает разбор цикла.
    } // Завершает проверку условия while.
    if (!expect(p, TOK_RPAREN, NULL)) { // Требует закрывающую скобку условия
        ast_free(condition); // Освобождает условие при ошибке
        return NULL; // Передаёт признак ошибки
    } // Завершает проверку закрывающей скобки

    p->loop_depth++; // Разрешает break и continue внутри тела, включая вложенные блоки
    BlockNode* body = parse_block(p); // Требует блочное тело цикла
    p->loop_depth--; // Восстанавливает контекст независимо от успеха разбора тела
    if (!body) { // Проверяет сбой тела
        ast_free(condition); // Освобождает уже разобранное условие
        return NULL; // Передаёт признак ошибки
    } // Завершает обработку ошибки тела
    return ast_while_create(condition, (ASTNode*)body); // Создаёт узел цикла с условием и телом
} // Завершает разбор цикла while

// === ОБНОВЛЕНО: print теперь требует скобки () ===
static ASTNode* parse_statement(Parser* p) { // Разбирает один оператор
    if (match(p, TOK_IF)) return parse_if_statement(p); // Перенаправляет разбор условия
    if (match(p, TOK_WHILE)) return parse_while_statement(p); // Перенаправляет разбор цикла

    if (match(p, TOK_BREAK)) { // Распознаёт выход из цикла
        if (p->loop_depth == 0) { // Запрещает break вне тела цикла
            parser_error(p, previous(p).line, "'break' is only valid inside a loop"); // Сообщает о неверном контексте
            return NULL; // Прерывает разбор оператора
        } // Завершает проверку контекста
        if (!expect(p, TOK_SEMICOLON, NULL)) return NULL; // Требует точку с запятой
        return ast_break_create(); // Создаёт узел выхода из цикла
    } // Завершает обработку break

    if (match(p, TOK_CONTINUE)) { // Распознаёт переход к следующей итерации
        if (p->loop_depth == 0) { // Запрещает continue вне тела цикла
            parser_error(p, previous(p).line, "'continue' is only valid inside a loop"); // Сообщает о неверном контексте
            return NULL; // Прерывает разбор оператора
        } // Завершает проверку контекста
        if (!expect(p, TOK_SEMICOLON, NULL)) return NULL; // Требует точку с запятой
        return ast_continue_create(); // Создаёт узел продолжения цикла
    } // Завершает обработку continue

    if (match(p, TOK_RETURN)) { // Распознаёт оператор возврата
        Token keyword = previous(p); // Сохраняет строку для диагностики.
        if (p->current_return_type == TYPE_VOID) { // Обрабатывает void-функцию, у которой нет возвращаемого значения.
            if (!expect(p, TOK_SEMICOLON, NULL)) return NULL; // Требует форму return; без выражения.
            return ast_return_create(NULL, TYPE_VOID); // Создаёт узел возврата без значения.
        } // Завершает обработку пустого возврата.
        ASTNode* value = parse_expression(p); // Разбирает вычисляемое возвращаемое выражение.
        if (!value) return NULL; // Прерывает разбор при ошибке выражения.
        if (!expect(p, TOK_SEMICOLON, NULL)) { // Требует точку с запятой.
            ast_free(value); // Освобождает выражение при синтаксической ошибке.
            return NULL; // Передаёт признак ошибки.
        }
        ValueType value_type = expression_type(p, value); // Определяет статический тип возвращаемого выражения.
        int compatible = strcmp(p->current_function_name, "main") == 0 // Отдельно проверяет код завершения точки входа.
            ? is_numeric_type(value_type) // Разрешает main возвращать только число.
            : can_initialize(p->current_return_type, value_type); // Для остальных функций применяет правила преобразования.
        if (!compatible) { // Не допускает return несовместимого типа.
            char message[160]; // Резервирует буфер для понятной диагностики.
            if (strcmp(p->current_function_name, "main") == 0) { // Выбирает специальное сообщение для main.
                snprintf(message, sizeof(message), "main return expression must be numeric"); // Указывает требование к коду выхода.
            } else { // Формирует типовую ошибку для обычной функции.
                snprintf(message, sizeof(message), "function '%s' returns %s but expression has type %s", // Описывает ожидаемый и фактический тип.
                         p->current_function_name, value_type_name(p->current_return_type), // Добавляет функцию и тип результата.
                         value_type_name(value_type)); // Добавляет тип выражения.
            } // Завершает построение диагностического сообщения.
            parser_error(p, keyword.line, message); // Сообщает ошибку на строке оператора return.
            ast_free(value); // Освобождает выражение, которое не попадёт в AST.
            return NULL; // Не допускает генерацию некорректного байткода.
        }
        return ast_return_create(value, p->current_return_type); // Создаёт узел с вычисляемым выражением возврата.
    } // Завершает текущую конструкцию или блок

    if (match(p, TOK_LET)) return parse_variable_declaration(p, TYPE_UNKNOWN); // Выводит тип по инициализатору.

    if (match(p, TOK_INT)) return parse_variable_declaration(p, TYPE_INT); // Проверяет объявление типа int.

    if (match(p, TOK_SHORT)) return parse_variable_declaration(p, TYPE_SHORT); // Проверяет объявление типа short.

    if (match(p, TOK_FLOAT)) return parse_variable_declaration(p, TYPE_FLOAT); // Проверяет объявление типа float.

    if (match(p, TOK_LONG)) return parse_variable_declaration(p, TYPE_LONG); // Проверяет объявление типа long.

    if (match(p, TOK_BOOL)) return parse_variable_declaration(p, TYPE_BOOL); // Проверяет объявление типа bool.

    if (match(p, TOK_DOUBLE)) return parse_variable_declaration(p, TYPE_DOUBLE); // Проверяет объявление типа double.

    if (match(p, TOK_STRING_TYPE)) return parse_variable_declaration(p, TYPE_STRING); // Проверяет объявление типа string.

    if (match(p, TOK_CHAR_TYPE)) return parse_variable_declaration(p, TYPE_CHAR); // Проверяет объявление типа char.

    if (check(p, TOK_PRINT) || check(p, TOK_PRINTLN)) { // Распознаёт оператор вывода
        int newline = match(p, TOK_PRINTLN); // Определяет режим с переводом строки
        if (!newline) match(p, TOK_PRINT); // Потребляет обычный оператор print
        // Если после print идет число/строка/переменная, 
        // мы можем сделать необязательные скобки (как в Python).
        // Но ты просил print("Hello"); — значит, ждем скобку.
        if (!expect(p, TOK_LPAREN, NULL)) return NULL; // Требует открывающую скобку вывода
        
        ASTNode* value = parse_expression(p); // Разбирает выводимое выражение
        if (!value) return NULL; // Прерывает разбор при ошибке выражения
        
        if (!expect(p, TOK_RPAREN, NULL)) { // Требует закрывающую скобку вывода
            ast_free(value); // Освобождает выводимое выражение
            return NULL; // Передаёт признак ошибки
        } // Завершает текущую конструкцию или блок
        if (!expect(p, TOK_SEMICOLON, NULL)) { // Требует точку с запятой
            ast_free(value); // Освобождает выводимое выражение
            return NULL; // Передаёт признак ошибки
        } // Завершает текущую конструкцию или блок
        ValueType print_type = expression_type(p, value); // Получает тип выражения, переданного в print.
        if (print_type == TYPE_VOID || print_type == TYPE_UNKNOWN) { // Требует реально вычисляемое значение для вывода.
            parser_error(p, previous(p).line, "print argument must produce a value"); // Объясняет недопустимый аргумент.
            ast_free(value); // Освобождает неподходящее выражение.
            return NULL; // Не создаёт оператор вывода без значения.
        } // Завершает проверку аргумента печати.
        return newline ? ast_println_create(value) : ast_print_create(value); // Создаёт узел нужного вывода
    } // Завершает текущую конструкцию или блок

    if (check(p, TOK_IDENT) && p->pos + 1 < p->count && // Проверяет имя перед присваиванием
        is_assignment_operator(p->toks[p->pos + 1].type)) { // Проверяет допустимый оператор присваивания
        Token name = advance(p); // Запоминает имя переменной
        Token op = advance(p); // Запоминает оператор присваивания
        ParserSymbol* symbol = find_symbol(p, name.value); // Проверяет объявление до операции присваивания.
        if (!symbol) { // Отклоняет запись в неизвестную переменную.
            char message[128]; // Резервирует текст диагностики.
            snprintf(message, sizeof(message), "assignment to undeclared variable '%s'", name.value); // Указывает неизвестное имя.
            parser_error(p, name.line, message); // Сообщает об ошибке пользователю.
            return NULL; // Не создаёт присваивание без объявления.
        }
        if (op.type != TOK_ASSIGN && !symbol->initialized) { // Составное присваивание сначала читает прежнее значение.
            char message[128]; // Резервирует текст диагностики.
            snprintf(message, sizeof(message), "variable '%s' used before initialization", name.value); // Указывает неинициализированное имя.
            parser_error(p, name.line, message); // Сообщает об ошибке пользователю.
            return NULL; // Не допускает чтение неинициализированного значения.
        }

        ASTNode* value = parse_expression(p); // Разбирает правую часть присваивания
        if (!value) return NULL; // Прерывает разбор при ошибке выражения
        if (!expect(p, TOK_SEMICOLON, NULL)) { // Требует точку с запятой
            ast_free(value); // Освобождает правую часть
            return NULL; // Передаёт признак ошибки
        } // Завершает текущую конструкцию или блок
        ValueType value_type = expression_type(p, value); // Определяет тип правой части до генерации присваивания.
        ValueType assigned_type = symbol->type; // Берёт тип уже объявленной целевой переменной.
        if (op.type == TOK_ASSIGN) { // Проверяет обычное присваивание отдельно от арифметики.
            if (!can_initialize(assigned_type, value_type)) { // Требует допустимого преобразования в тип переменной.
                char message[160]; // Резервирует диагностический буфер.
                snprintf(message, sizeof(message), "cannot assign %s to %s variable '%s'", // Формирует сообщение о несовместимости.
                         value_type_name(value_type), value_type_name(assigned_type), name.value); // Указывает оба типа и имя.
                parser_error(p, name.line, message); // Сообщает ошибку у имени переменной.
                ast_free(value); // Освобождает отклонённую правую часть.
                return NULL; // Не создаёт неверный узел присваивания.
            } // Завершает проверку обычного присваивания.
        } else if (!is_numeric_type(assigned_type) || !is_numeric_type(value_type) || // Составные присваивания работают только с числами.
                   !can_initialize(assigned_type, // Проверяет, можно ли сохранить результат обратно в исходную переменную.
                       promote_numeric_types(assigned_type, value_type))) { // Учитывает тип результата арифметической операции.
            parser_error(p, name.line, "compound assignment requires numeric values"); // Объясняет недопустимый тип составной операции.
            ast_free(value); // Освобождает отвергнутое выражение.
            return NULL; // Прерывает разбор составного присваивания.
        } // Завершает проверку совместимости присваивания.

        if (op.type != TOK_ASSIGN) { // Преобразует составное присваивание
            const char* binary_op = // Начинает выбор бинарного оператора
                op.type == TOK_PLUS_ASSIGN ? "+" : // Выбирает сложение
                op.type == TOK_MINUS_ASSIGN ? "-" : // Выбирает вычитание
                op.type == TOK_STAR_ASSIGN ? "*" : "/"; // Выбирает умножение или деление
            value = ast_binary_create(binary_op, ast_var_create(symbol->storage_name), value); // Формирует выражение старого значения
        } // Завершает текущую конструкцию или блок
        symbol->initialized = 1; // Присваивание делает переменную инициализированной.
        return ast_assign_create(symbol->storage_name, symbol->type, value); // Создаёт узел присваивания по VM-имени.
    } // Завершает текущую конструкцию или блок

    ASTNode* expr = parse_expression(p); // Разбирает выражение-оператор
    if (!expr) return NULL; // Прерывает разбор при ошибке выражения
    if (!expect(p, TOK_SEMICOLON, NULL)) { // Требует точку с запятой
        ast_free(expr); // Освобождает выражение
        return NULL; // Передаёт признак ошибки
    } // Завершает текущую конструкцию или блок
    return ast_expr_stmt_create(expr); // Помечает самостоятельное выражение для очистки результата генератором
} // Завершает текущую конструкцию или блок

static int statement_always_returns(const ASTNode* node) { // Проверяет, может ли оператор завершиться без значения.
    if (!node) return 0; // Считает отсутствующий узел не возвращающим значение.
    if (node->type == NODE_RETURN) return 1; // Явный return всегда завершает текущий путь.
    if (node->type == NODE_BLOCK) { // Анализирует последовательность операторов в блоке.
        const BlockNode* block = (const BlockNode*)node; // Получает список операторов блока.
        for (int i = 0; i < block->count; i++) { // Проверяет операторы по порядку.
            if (statement_always_returns(block->statements[i])) return 1; // Возврат в последовательности делает последующий путь недостижимым.
        } // Завершает проверку операторов блока.
    } // Завершает анализ блока.
    if (node->type == NODE_IF) { // Для условия проверяет обе возможные ветки.
        const IfNode* branch = (const IfNode*)node; // Получает части условного узла.
        return branch->else_branch && // Требует наличие альтернативной ветки.
               statement_always_returns(branch->then_branch) && // Проверяет возврат в истинной ветке.
               statement_always_returns(branch->else_branch); // Проверяет возврат и в ветке else.
    } // Завершает анализ условного оператора.
    return 0; // Консервативно считает остальные конструкции потенциально завершающимися без return.
} // Завершает анализ обязательности возврата.

static void clear_function_symbols(Parser* p) { // Удаляет локальные символы после разбора функции.
    while (p->symbol_count > 0) { // Освобождает все переменные текущего тела и параметров.
        p->symbol_count--; // Выбирает последний зарегистрированный символ.
        free(p->symbols[p->symbol_count].name); // Освобождает исходное имя локальной переменной.
        free(p->symbols[p->symbol_count].storage_name); // Освобождает её внутреннее имя для VM.
    } // Завершает очистку списка символов.
    p->scope_depth = 0; // Возвращает парсер к корневой области следующей функции.
} // Завершает очистку локальных символов.

static void free_parameters(ASTNode** parameters, int count) { // Освобождает незавершённый список AST-параметров.
    for (int i = 0; i < count; i++) ast_free(parameters[i]); // Освобождает каждый созданный узел параметра.
    free(parameters); // Освобождает массив указателей.
} // Завершает освобождение параметров.

static ASTNode* parse_function_definition(Parser* p) { // Разбирает сигнатуру и тело одного определения функции.
    ValueType return_type = token_value_type(advance(p).type, 1); // Получает тип результата из первого токена.
    Token name; // Сохраняет лексему имени для диагностики и AST.
    if (!expect(p, TOK_IDENT, &name) || !expect(p, TOK_LPAREN, NULL)) return NULL; // Требует имя и открывающую скобку.

    ASTNode** parameters = NULL; // Готовит динамический массив узлов параметров.
    int parameter_count = 0; // Начинает с пустой сигнатуры.
    int parameter_capacity = 0; // Отмечает отсутствие выделенной ёмкости.
    if (match(p, TOK_VOID)) { // Принимает void как альтернативную запись пустого списка.
        if (!check(p, TOK_RPAREN)) { // Проверяет, что после void не указаны параметры.
            parser_error_expected(p, TOK_RPAREN); // Сообщает о неверном пустом списке.
            return NULL; // Прерывает разбор заголовка.
        } // Завершает проверку списка void-параметров.
    } else if (!check(p, TOK_RPAREN)) { // Разбирает параметры, если скобки не пусты.
        for (;;) { // Читает параметры до отсутствия запятой.
            ValueType type = token_value_type(peek(p).type, 0); // Считывает тип параметра и запрещает void.
            if (type == TYPE_UNKNOWN) { // Проверяет наличие корректного типа перед именем.
                parser_error(p, peek(p).line, "expected parameter type"); // Указывает, что ожидается тип.
                free_parameters(parameters, parameter_count); // Освобождает уже собранные параметры.
                return NULL; // Останавливает разбор ошибочной сигнатуры.
            } // Завершает проверку типа параметра.
            advance(p); // Потребляет токен типа.
            Token parameter_name; // Сохраняет имя текущего параметра.
            if (!expect(p, TOK_IDENT, &parameter_name)) { // Требует идентификатор после типа.
                free_parameters(parameters, parameter_count); // Очищает предыдущие узлы при ошибке.
                return NULL; // Прерывает разбор параметров.
            } // Завершает проверку имени параметра.
            if (parameter_count == parameter_capacity) { // Расширяет массив, если достигнута ёмкость.
                parameter_capacity = parameter_capacity ? parameter_capacity * 2 : 4; // Удваивает массив или задаёт начальный размер.
                parameters = xrealloc(parameters, // Сохраняет ранее созданные узлы при росте.
                                      sizeof(ASTNode*) * (size_t)parameter_capacity); // Выделяет слот для нового параметра.
            } // Завершает расширение массива параметров.
            parameters[parameter_count++] = // Добавляет параметр в сигнатуру функции.
                ast_param_create(parameter_name.value, type); // Создаёт AST-узел с именем и типом.
            if (!match(p, TOK_COMMA)) break; // Завершает список, если следующей запятой нет.
        } // Завершает чтение всех параметров.
    } // Завершает разбор параметров или пустого списка.
    if (!expect(p, TOK_RPAREN, NULL)) { // Требует закрывающую скобку заголовка.
        free_parameters(parameters, parameter_count); // Освобождает сигнатуру при синтаксической ошибке.
        return NULL; // Прерывает разбор определения.
    } // Завершает проверку скобки.

    ValueType* parameter_types = NULL; // Подготавливает типизированный массив для таблицы функций.
    if (parameter_count > 0) { // Не выделяет память для пустого списка параметров.
        parameter_types = xmalloc(sizeof(ValueType) * (size_t)parameter_count); // Выделяет слот на каждый тип.
        for (int i = 0; i < parameter_count; i++) // Копирует типы из AST-параметров.
            parameter_types[i] = ((ParamNode*)parameters[i])->type; // Сохраняет тип текущего параметра.
    } // Завершает сбор типов параметров.
    ParserFunction* signature = find_function(p, name.value); // Находит предварительно собранную сигнатуру.
    if (!signature) { // Регистрирует функцию, если предварительный проход не распознал заголовок.
        signature = register_function(p, name.value, return_type, // Создаёт таблицу для найденного определения.
                                      parameter_types, parameter_count); // Передаёт возвращаемый и параметрические типы.
    } // Завершает получение записи сигнатуры.
    free(parameter_types); // Освобождает временный массив после копирования в таблицу.

    if (signature->defined) { // Запрещает повторное определение уже разобранной функции.
        char message[128]; // Резервирует текст диагностики.
        snprintf(message, sizeof(message), "function '%s' is defined more than once", // Формирует сообщение о дубликате.
                 name.value); // Указывает имя повторённой функции.
        parser_error(p, name.line, message); // Сообщает об ошибке у определения.
        free_parameters(parameters, parameter_count); // Освобождает параметры дублирующей функции.
        return NULL; // Не добавляет повторный узел в AST.
    } // Завершает проверку повторного определения.
    if (signature->return_type != return_type || // Сравнивает тип результата с предварительной сигнатурой.
        signature->parameter_count != parameter_count) { // Сравнивает количество параметров.
        parser_error(p, name.line, "function definition does not match its signature"); // Объясняет несоответствие объявления.
        free_parameters(parameters, parameter_count); // Освобождает параметры несовпадающего тела.
        return NULL; // Не принимает определение с другой сигнатурой.
    } // Завершает проверку результата и количества параметров.
    for (int i = 0; i < parameter_count; i++) { // Сопоставляет тип каждого параметра.
        if (((ParamNode*)parameters[i])->type != signature->parameter_types[i]) { // Ищет расхождение в типе.
            parser_error(p, name.line, "function definition does not match its signature"); // Сообщает о неверной сигнатуре.
            free_parameters(parameters, parameter_count); // Освобождает все параметры при ошибке.
            return NULL; // Прерывает разбор несовместимого определения.
        } // Завершает проверку типа параметра.
    } // Завершает сравнение параметров с сигнатурой.
    if (strcmp(name.value, "main") == 0 && // Отдельно проверяет требования к точке входа.
        (return_type != TYPE_INT || parameter_count != 0)) { // Требует именно int main() без параметров.
        parser_error(p, name.line, "main must have signature 'int main()'"); // Объясняет неверную сигнатуру.
        free_parameters(parameters, parameter_count); // Освобождает параметры ошибочного main.
        return NULL; // Не принимает неправильную точку входа.
    } // Завершает проверку сигнатуры main.

    signature->defined = 1; // Помечает функцию как имеющую тело.
    p->current_return_type = return_type; // Задаёт ожидаемый тип для return внутри тела.
    p->current_function_name = name.value; // Сохраняет имя для сообщений об ошибках.
    p->loop_depth = 0; // Начинает тело функции вне циклов.
    for (int i = 0; i < parameter_count; i++) { // Вносит параметры в таблицу локальных переменных.
        ParamNode* parameter = (ParamNode*)parameters[i]; // Получает AST-поля параметра.
        Token parameter_name = {TOK_IDENT, parameter->name, name.line}; // Создаёт лексему для общей регистрации символа.
        int symbol = begin_variable_declaration(p, parameter_name, parameter->type); // Добавляет параметр в область функции.
        if (symbol < 0) { // Обрабатывает дублирование имён параметров.
            clear_function_symbols(p); // Удаляет уже зарегистрированные локальные записи.
            free_parameters(parameters, parameter_count); // Освобождает AST-сигнатуру.
            return NULL; // Прерывает разбор тела.
        } // Завершает проверку регистрации параметра.
        p->symbols[symbol].initialized = 1; // Параметр получает аргумент при вызове и доступен сразу.
    } // Завершает регистрацию параметров.

    if (!expect(p, TOK_LBRACE, NULL)) { // Требует тело функции в виде блока.
        clear_function_symbols(p); // Удаляет параметры при ошибке заголовка.
        free_parameters(parameters, parameter_count); // Освобождает AST-параметры.
        return NULL; // Прерывает разбор определения.
    } // Завершает проверку открывающей скобки тела.
    BlockNode* body = ast_block_create(); // Создаёт корневой блок тела функции.
    while (!check(p, TOK_RBRACE) && !check(p, TOK_END)) { // Читает операторы до конца тела или файла.
        ASTNode* statement = parse_statement(p); // Разбирает очередной оператор функции.
        if (!statement) { // Обрабатывает синтаксическую или семантическую ошибку.
            ast_free((ASTNode*)body); // Освобождает уже построенную часть тела.
            clear_function_symbols(p); // Удаляет временные записи локальных переменных.
            free_parameters(parameters, parameter_count); // Освобождает сигнатуру функции.
            return NULL; // Возвращает признак ошибки парсинга.
        } // Завершает обработку неверного оператора.
        ast_block_add(body, statement); // Передаёт блоку владение разобранным оператором.
    } // Завершает разбор последовательности тела.
    if (!expect(p, TOK_RBRACE, NULL)) { // Требует закрывающую скобку функции.
        ast_free((ASTNode*)body); // Освобождает неполный блок.
        clear_function_symbols(p); // Удаляет локальные записи после ошибки.
        free_parameters(parameters, parameter_count); // Освобождает узлы параметров.
        return NULL; // Прерывает разбор функции.
    } // Завершает проверку закрывающей скобки.

    if (return_type != TYPE_VOID && strcmp(name.value, "main") != 0 && // Невозвращающие void-функции обязаны вернуть значение.
        !statement_always_returns((ASTNode*)body)) { // Проверяет все пути через тело функции.
        char message[160]; // Резервирует буфер для диагностического сообщения.
        snprintf(message, sizeof(message), // Начинает формирование ошибки отсутствующего возврата.
                 "function '%s' may finish without returning a value", name.value); // Указывает имя функции без гарантированного return.
        parser_error(p, name.line, message); // Выводит ошибку у объявления функции.
        ast_free((ASTNode*)body); // Освобождает тело, которое не будет скомпилировано.
        clear_function_symbols(p); // Удаляет символы тела и параметры.
        free_parameters(parameters, parameter_count); // Освобождает список параметров.
        return NULL; // Не допускает генерации функции с неопределённым результатом.
    } // Завершает проверку обязательного возврата.

    ASTNode* function = ast_function_create(name.value, return_type, // Собирает готовое определение функции в AST.
                                            parameters, parameter_count, // Передаёт владение списком параметров.
                                            (ASTNode*)body); // Передаёт владение телом.
    clear_function_symbols(p); // Очищает таблицу локальных имён перед разбором следующей функции.
    return function; // Возвращает узел определения программе.
} // Завершает разбор определения функции.

BlockNode* parser_parse(Parser* p) { // Разбирает всю допустимую программу
    collect_function_signatures(p); // Делает сигнатуры доступными при разборе всех тел.
    BlockNode* block = ast_block_create(); // Создаёт корневой блок AST
    while (!check(p, TOK_END)) { // Разбирает объявления функций до конца файла.
        if (token_value_type(peek(p).type, 1) == TYPE_UNKNOWN) { // Проверяет, что следующий верхнеуровневый элемент — функция.
            parser_error(p, peek(p).line, "expected a function definition"); // Сообщает о недопустимом выражении вне функции.
            ast_free((ASTNode*)block); // Освобождает уже собранные определения.
            return NULL; // Прерывает разбор программы.
        } // Завершает проверку верхнеуровневого токена.
        ASTNode* function = parse_function_definition(p); // Разбирает следующее определение функции.
        if (!function) { // Проверяет результат разбора тела.
            ast_free((ASTNode*)block); // Освобождает ранее собранные AST-узлы.
            return NULL; // Передаёт ошибку вызывающему коду.
        } // Завершает обработку ошибки функции.
        ast_block_add(block, function); // Добавляет определение в корневой список AST.
    } // Завершает цикл чтения функций.
    if (!expect(p, TOK_END, NULL)) { // Требует маркер конца после всех определений.
        ast_free((ASTNode*)block); // Освобождает программу при лишних/ошибочных токенах.
        return NULL; // Прерывает разбор.
    } // Завершает проверку конца файла.
    ParserFunction* main_function = find_function(p, "main"); // Ищет обязательную точку входа после разбора.
    if (!main_function || !main_function->defined) { // Требует определённую точку входа, найденную в этом файле.
        parser_error(p, peek(p).line, "program must define 'int main()'"); // Объясняет отсутствие обязательного main.
        ast_free((ASTNode*)block); // Освобождает AST программы без точки входа.
        return NULL; // Не разрешает перейти к генерации байткода.
    } // Завершает проверку точки входа.
    return block; // Возвращает корневое дерево программы
} // Завершает текущую конструкцию или блок