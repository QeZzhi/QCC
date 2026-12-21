/*
 * Copyright (c) 2026 Emir (QeZzhi) - Qez Project
 * File: ast.h
 * Created: 2026-12-10 11:50
 */

// ============================================================
// ast.h — Заголовочный файл для AST (абстрактного синтаксического дерева).
// Здесь описаны типы узлов, их структуры и функции для работы с ними.
// ============================================================
//
// ast.h — Header file for the AST (Abstract Syntax Tree).
// Here are described node types, their structures, and functions to work with them.
// ============================================================

#ifndef AST_H // Защита от повторного включения | Include guard
#define AST_H // Определяем макрос-страж | Define guard macro

#include <stdint.h> // Определяет int64_t для значений типа long.

// ------------------------------------------------------------
// NodeType — перечисление всех возможных типов узлов AST
// ------------------------------------------------------------
typedef enum { // Тип узла AST | AST node type
    NODE_NUMBER,    // Числовой литерал (например, 42) | Number literal
    NODE_FLOAT,     // Литерал с плавающей точкой | Floating-point literal
    NODE_LONG,      // 64-битный целочисленный литерал | 64-bit integer literal
    NODE_BOOL,      // Логический литерал | Boolean literal
    NODE_DOUBLE,    // Литерал double | Double literal
    NODE_RETURN,    // Возврат из функции | Return from a function
    NODE_STRING,    // Строковый литерал (например, "Hello") | String literal
    NODE_CHAR, // ASCII-символ в одинарных кавычках.
    NODE_VAR,       // Ссылка на переменную (например, x) | Variable reference
    NODE_BINARY_OP, // Бинарная операция (например, a + b) | Binary operation
    NODE_UNARY_OP,  // Унарная операция (например, !x или -x)
    NODE_CALL,      // Вызов функции.
    NODE_ASSIGN,    // Присваивание (например, x = 5) | Assignment
    NODE_LET,       // Объявление переменной (например, let x = 5) | Let declaration
    NODE_PARAM,     // Параметр определения функции.
    NODE_FUNC_DECL, // Определение функции.
    NODE_PRINT,     // Оператор вывода (например, print(5)) | Print statement
    NODE_BLOCK,     // Блок операторов (фигурные скобки { ... }) | Block of statements
    NODE_IF,       // Условная инструкция if с необязательной веткой else.
    NODE_WHILE,    // Цикл с проверкой условия перед каждой итерацией.
    NODE_BREAK,    // Немедленный выход из текущего цикла.
    NODE_CONTINUE, // Переход к проверке условия текущего цикла.
    NODE_EXPR_STMT // Выражение, используемое как самостоятельный оператор.
} NodeType; // Типы узлов, различаемые при обходе AST.

typedef enum { // Тип значения, который хранится в объявлении переменной.
    TYPE_UNKNOWN, // Тип не задан явно, например для let.
    TYPE_INT, // Целое число стандартного размера.
    TYPE_STRING, // Строковое значение.
    TYPE_CHAR, // Один ASCII-символ.
    TYPE_SHORT, // Короткое целое число.
    TYPE_FLOAT, // Число с плавающей точкой одинарной точности.
    TYPE_LONG, // 64-битное целое число.
    TYPE_BOOL, // Логическое значение.
    TYPE_DOUBLE, // Число с плавающей точкой двойной точности.
    TYPE_VOID // Функция без возвращаемого значения.
} ValueType; // Типы значений, поддерживаемые AST.

// ------------------------------------------------------------
// ASTNode — базовый узел AST (содержит только тип)
// Все остальные узлы наследуют его, добавляя свои поля.
// ------------------------------------------------------------
typedef struct ASTNode { // Базовый узел AST | Base AST node
    NodeType type;       // Тег типа узла | Node type tag
} ASTNode; // Общая часть всех узлов, по которой определяется их конкретный тип.

// ------------------------------------------------------------
// NumberNode — узел числового литерала
// ------------------------------------------------------------
typedef struct { // Узел-число | Number node
    ASTNode base; // Базовый узел (должен быть первым) | Base node (must be first)
    int value;    // Значение числа | Numeric value
} NumberNode;

typedef struct { // Данные числового литерала float.
    ASTNode base; // Позволяет использовать FloatNode как общий ASTNode.
    float value; // Значение литерала одинарной точности.
} FloatNode; // Полный узел литерала float.

typedef struct { // Данные числового литерала double.
    ASTNode base; // Позволяет использовать DoubleNode как общий ASTNode.
    double value; // Значение литерала двойной точности.
} DoubleNode; // Полный узел литерала double.

typedef struct { // Данные 64-битного целочисленного литерала.
    ASTNode base; // Позволяет использовать LongNode как общий ASTNode.
    int64_t value; // Значение в диапазоне 64-битного знакового целого.
} LongNode; // Полный узел литерала long.

typedef struct { // Данные логического литерала.
    ASTNode base; // Позволяет использовать BoolNode как общий ASTNode.
    int value; // Нормализованное значение: 0 для false, 1 для true.
} BoolNode; // Полный узел литерала bool.

typedef struct { // Данные оператора return с выражением и типом результата.
    ASTNode base; // Позволяет использовать ReturnNode как общий ASTNode.
    ASTNode* value; // Выражение, вычисляемое перед завершением функции.
    ValueType return_type; // Нужен codegen для проверки и преобразования результата.
} ReturnNode; // Полный узел оператора return.

// ------------------------------------------------------------
// StringNode — узел строкового литерала
// ------------------------------------------------------------
typedef struct { // Узел-строка | String node
    ASTNode base; // Базовый узел | Base node
    char* value;  // Указатель на текст строки | String pointer
} StringNode; // Полный узел строкового литерала.

typedef struct { // Данные символьного литерала ASCII.
    ASTNode base; // Позволяет использовать CharNode как общий ASTNode.
    unsigned char value; // Код ASCII-символа.
} CharNode; // Полный узел символьного литерала.

// ------------------------------------------------------------
// VarNode — узел ссылки на переменную
// ------------------------------------------------------------
typedef struct { // Узел-переменная | Variable node
    ASTNode base; // Базовый узел | Base node
    char* name;   // Имя переменной | Variable name
} VarNode; // Полный узел ссылки на переменную.

typedef struct { // Узел параметра функции.
    ASTNode base; // Позволяет передавать параметр через общий тип ASTNode.
    char* name; // Хранит имя, связываемое с аргументом при входе в функцию.
    ValueType type; // Задаёт статический тип параметра для проверки вызовов.
} ParamNode; // Представляет один параметр в сигнатуре функции.

typedef struct { // Узел вызова функции.
    ASTNode base; // Позволяет обрабатывать вызов как обычное выражение AST.
    char* name; // Указывает функцию, адрес которой найдёт codegen.
    ASTNode** arguments; // Хранит выражения аргументов в исходном порядке.
    ValueType* parameter_types; // Нужен codegen для преобразования аргументов к типам параметров.
    int argument_count; // Определяет число выражений и передаваемых аргументов.
    ValueType return_type; // Позволяет проверять использование результата вызова.
} CallNode; // Представляет вызов функции и его типизированные аргументы.

typedef struct { // Узел определения функции.
    ASTNode base; // Позволяет хранить определение в общем списке операторов AST.
    char* name; // Используется для разрешения вызовов по имени.
    ValueType return_type; // Определяет тип, который должен возвращать каждый return.
    ASTNode** parameters; // Хранит узлы параметров в порядке объявления.
    int parameter_count; // Задаёт число параметров, ожидаемых при вызове.
    ASTNode* body; // Содержит блок операторов функции.
} FunctionNode; // Представляет полное определение функции.

// ------------------------------------------------------------
// BinaryOpNode — узел бинарной операции (+, -, *, /)
// ------------------------------------------------------------
typedef struct { // Узел бинарной операции | Binary operation node
    ASTNode base;   // Базовый узел | Base node
    char* op;       // Оператор (например, "+") | Operator (e.g. "+")
    ASTNode* left;  // Левый операнд | Left operand
    ASTNode* right; // Правый операнд | Right operand
} BinaryOpNode; // Полный узел бинарного выражения.

typedef struct { // Узел унарной операции.
    ASTNode base; // Позволяет использовать UnaryOpNode как общий ASTNode.
    char* op; // Оператор "!" или "u-".
    ASTNode* operand; // Выражение, к которому применяется оператор.
} UnaryOpNode; // Полный узел унарного выражения.

// ------------------------------------------------------------
// AssignNode — узел присваивания (x = ...)
// ------------------------------------------------------------
typedef struct { // Узел присваивания | Assignment node
    ASTNode base;    // Базовый узел | Base node
    char* name;      // Имя переменной | Variable name
    ValueType type;  // Тип целевой переменной для проверки преобразования.
    ASTNode* value;  // Присваиваемое значение | Assigned value
} AssignNode; // Полный узел присваивания.

// ------------------------------------------------------------
// LetNode — узел объявления переменной (let x = ...)
// ------------------------------------------------------------
typedef struct { // Узел let-объявления | Let node
    ASTNode base;    // Базовый узел | Base node
    char* name;      // Имя переменной | Variable name
    ValueType type;  // Тип переменной | Variable type
    ASTNode* value;  // Инициализирующее значение | Initial value
} LetNode; // Полный узел объявления переменной.

// ------------------------------------------------------------
// PrintNode — узел вывода (print ...)
// ------------------------------------------------------------
typedef struct { // Узел вывода | Print node
    ASTNode base;    // Базовый узел | Base node
    ASTNode* value;  // Выводимое выражение | Expression to print
    int newline;     // Добавлять перенос после вывода | Append a newline after output
} PrintNode; // Полный узел инструкции вывода.

typedef struct { // Данные условной инструкции if/else.
    ASTNode base; // Позволяет использовать IfNode как общий ASTNode.
    ASTNode* condition; // Выражение, которое определяет выбранную ветку.
    ASTNode* then_branch; // Блок, исполняемый при истинном условии.
    ASTNode* else_branch; // Блок else или вложенный if; NULL означает отсутствие else.
} IfNode; // Полный узел условия.

typedef struct { // Данные цикла while.
    ASTNode base; // Позволяет использовать WhileNode как общий ASTNode.
    ASTNode* condition; // Выражение, проверяемое перед каждой итерацией.
    ASTNode* body; // Блок, выполняемый пока условие истинно.
} WhileNode; // Полный узел цикла.

typedef struct { // Данные самостоятельного выражения-оператора.
    ASTNode base; // Позволяет использовать ExprStmtNode как общий ASTNode.
    ASTNode* expression; // Выражение, результат которого нужно удалить со стека.
} ExprStmtNode; // Полный узел expression statement.

// ------------------------------------------------------------
// BlockNode — узел блока (несколько операторов подряд)
// ------------------------------------------------------------
typedef struct { // Узел блока | Block node
    ASTNode base;          // Базовый узел | Base node
    ASTNode** statements;  // Массив указателей на операторы | Array of statement pointers
    int count;             // Текущее число операторов | Current statement count
    int capacity;          // Выделенная ёмкость массива | Allocated array capacity
} BlockNode; // Полный узел блока операторов.

// ------------------------------------------------------------
// Функции для работы с AST (прототипы)
// ------------------------------------------------------------
ASTNode* ast_number_create(int value); // Создаёт узел целочисленного литерала.
ASTNode* ast_float_create(float value); // Создаёт узел литерала float.
ASTNode* ast_double_create(double value); // Создаёт узел литерала double.
ASTNode* ast_long_create(int64_t value); // Создаёт узел 64-битного целочисленного литерала.
ASTNode* ast_bool_create(int value); // Создаёт узел логического литерала.
ASTNode* ast_return_create(ASTNode* value, ValueType return_type); // Создаёт узел возврата с выражением и типом функции.
ASTNode* ast_string_create(const char* value); // Создаёт узел строкового литерала.
ASTNode* ast_char_create(unsigned char value); // Создаёт узел ASCII-символа.
ASTNode* ast_var_create(const char* name); // Создаёт ссылку на переменную с копией её имени.
ASTNode* ast_param_create(const char* name, ValueType type); // Создаёт параметр функции.
ASTNode* ast_call_create(const char* name, ASTNode** arguments, ValueType* parameter_types, // Создаёт вызов с копией имени и владением аргументами.
                         int argument_count, ValueType return_type); // Создаёт типизированный вызов.
ASTNode* ast_function_create(const char* name, ValueType return_type, ASTNode** parameters, // Создаёт определение с параметрами и телом.
                             int parameter_count, ASTNode* body); // Создаёт определение функции.
ASTNode* ast_binary_create(const char* op, ASTNode* left, ASTNode* right); // Создаёт узел операции с левым и правым операндами.
ASTNode* ast_unary_create(const char* op, ASTNode* operand); // Создаёт узел унарной операции.
ASTNode* ast_assign_create(const char* name, ValueType type, ASTNode* value); // Создаёт узел типизированного присваивания.
ASTNode* ast_let_create(const char* name, ValueType type, ASTNode* value); // Создаёт узел объявления с типом и инициализатором.
ASTNode* ast_print_create(ASTNode* value); // Создаёт узел print без переноса строки.
ASTNode* ast_println_create(ASTNode* value); // Создаёт узел println с переносом строки.
ASTNode* ast_if_create(ASTNode* condition, ASTNode* then_branch, ASTNode* else_branch); // Создаёт узел условия с двумя ветками.
ASTNode* ast_while_create(ASTNode* condition, ASTNode* body); // Создаёт узел цикла while.
ASTNode* ast_break_create(void); // Создаёт узел выхода из цикла.
ASTNode* ast_continue_create(void); // Создаёт узел перехода к следующей итерации.
ASTNode* ast_expr_stmt_create(ASTNode* expression); // Создаёт узел самостоятельного выражения-оператора.
BlockNode* ast_block_create(void); // Создаёт пустой блок операторов.
void ast_block_add(BlockNode* block, ASTNode* stmt); // Добавляет оператор в блок, передавая ему владение узлом.

// Освободить узел и всё поддерево. Для NULL безопасен.
// Frees node and subtree. NULL-safe.
void ast_free(ASTNode* node); // Рекурсивно освобождает узел, дочерние узлы и принадлежащие AST строки.

#endif // Конец include guard | End of include guard