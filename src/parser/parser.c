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
    return p; // Возвращает созданный парсер
} // Завершает создание экземпляра парсера

void parser_destroy(Parser* p) { // Освобождает состояние парсера и его таблицу символов
    for (int i = 0; i < p->symbol_count; i++) { // Освобождает имена оставшихся символов
        free(p->symbols[i].name); // Освобождает исходное имя переменной
        free(p->symbols[i].storage_name); // Освобождает имя переменной в байткоде
    }
    free(p->symbols); // Освобождает массив символов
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
    }
    return "unknown";
} // Завершает получение имени типа.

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
    char* op = advance(p).value; // Получает текст бинарного оператора
    ASTNode* right = operand(p); // Разбирает правый операнд
    if (!right) { // Проверяет сбой правого операнда
        ast_free(left); // Освобождает уже собранную левую часть
        return NULL; // Передаёт признак ошибки
    } // Завершает разбор бинарной операции
    return ast_binary_create(op, left, right); // Создаёт узел бинарной операции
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
        int sign = match(p, TOK_MINUS) ? -1 : 1; // Учитывает необязательный знак кода
        Token number; // Резервирует числовой токен
        if (!expect(p, TOK_NUMBER, &number)) return NULL; // Требует числовой литерал

        char* end = NULL; // Готовит проверку конца преобразования
        errno = 0; // Сбрасывает состояние ошибки преобразования
        long value = strtol(number.value, &end, 10); // Преобразует код возврата
        if (errno == ERANGE || !end || *end != '\0' || // Проверяет полный разбор кода
            (sign > 0 && value > INT_MAX) || // Проверяет положительную границу
            (sign < 0 && value > (long)INT_MAX + 1)) { // Проверяет отрицательную границу
            parser_error(p, number.line, "main return code must be a 32-bit integer literal"); // Сообщает о недопустимом коде
            return NULL; // Прерывает разбор
        } // Завершает текущую конструкцию или блок
        if (!expect(p, TOK_SEMICOLON, NULL)) return NULL; // Требует точку с запятой
        return ast_return_create((int)(sign * value)); // Создаёт узел возврата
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

        if (op.type != TOK_ASSIGN) { // Преобразует составное присваивание
            const char* binary_op = // Начинает выбор бинарного оператора
                op.type == TOK_PLUS_ASSIGN ? "+" : // Выбирает сложение
                op.type == TOK_MINUS_ASSIGN ? "-" : // Выбирает вычитание
                op.type == TOK_STAR_ASSIGN ? "*" : "/"; // Выбирает умножение или деление
            value = ast_binary_create(binary_op, ast_var_create(symbol->storage_name), value); // Формирует выражение старого значения
        } // Завершает текущую конструкцию или блок
        symbol->initialized = 1; // Присваивание делает переменную инициализированной.
        return ast_assign_create(symbol->storage_name, value); // Создаёт узел присваивания по VM-имени.
    } // Завершает текущую конструкцию или блок

    ASTNode* expr = parse_expression(p); // Разбирает выражение-оператор
    if (!expr) return NULL; // Прерывает разбор при ошибке выражения
    if (!expect(p, TOK_SEMICOLON, NULL)) { // Требует точку с запятой
        ast_free(expr); // Освобождает выражение
        return NULL; // Передаёт признак ошибки
    } // Завершает текущую конструкцию или блок
    return ast_expr_stmt_create(expr); // Помечает самостоятельное выражение для очистки результата генератором
} // Завершает текущую конструкцию или блок

BlockNode* parser_parse(Parser* p) { // Разбирает всю допустимую программу
    BlockNode* block = ast_block_create(); // Создаёт корневой блок AST

    if (!expect(p, TOK_INT, NULL)) { // Требует тип возвращаемого значения
        ast_free((ASTNode*)block); // Освобождает пустой корневой блок
        return NULL; // Передаёт признак ошибки
    } // Завершает текущую конструкцию или блок

    Token function_name; // Резервирует имя функции
    if (!expect(p, TOK_IDENT, &function_name)) { // Требует имя функции
        ast_free((ASTNode*)block); // Освобождает корневой блок
        return NULL; // Передаёт признак ошибки
    } // Завершает текущую конструкцию или блок
    if (strcmp(function_name.value, "main") != 0) { // Разрешает только точку входа main
        parser_error(p, function_name.line, "only the main function is supported"); // Сообщает о неподдерживаемой функции
        ast_free((ASTNode*)block); // Освобождает корневой блок
        return NULL; // Передаёт признак ошибки
    } // Завершает текущую конструкцию или блок

    if (!expect(p, TOK_LPAREN, NULL)) { // Требует открывающую скобку параметров
        ast_free((ASTNode*)block); // Освобождает корневой блок
        return NULL; // Передаёт признак ошибки
    } // Завершает текущую конструкцию или блок
    if (match(p, TOK_VOID) && !check(p, TOK_RPAREN)) { // Проверяет пустой список после void
        parser_error_expected(p, TOK_RPAREN); // Сообщает о лишних параметрах
        ast_free((ASTNode*)block); // Освобождает корневой блок
        return NULL; // Передаёт признак ошибки
    } // Завершает текущую конструкцию или блок
    if (!expect(p, TOK_RPAREN, NULL) || !expect(p, TOK_LBRACE, NULL)) { // Проверяет скобки и начало тела
        ast_free((ASTNode*)block); // Освобождает корневой блок при ошибке
        return NULL; // Передаёт признак ошибки
    } // Завершает текущую конструкцию или блок

    while (!check(p, TOK_RBRACE) && !check(p, TOK_END)) { // Разбирает тело до конца
        ASTNode* stmt = parse_statement(p); // Разбирает очередной оператор
        if (!stmt) { // Проверяет сбой оператора
            ast_free((ASTNode*)block); // Освобождает частично собранный блок
            return NULL; // Передаёт признак ошибки
        } // Завершает текущую конструкцию или блок
        ast_block_add(block, stmt); // Добавляет оператор в корневой блок
    } // Завершает текущую конструкцию или блок

    if (!expect(p, TOK_RBRACE, NULL) || !expect(p, TOK_END, NULL)) { // Проверяет закрытие и конец потока
        ast_free((ASTNode*)block); // Освобождает блок при ошибке конца
        return NULL; // Передаёт признак ошибки
    } // Завершает текущую конструкцию или блок

    return block; // Возвращает корневое дерево программы
} // Завершает текущую конструкцию или блок