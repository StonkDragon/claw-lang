#ifndef CLAW_H
#define CLAW_H

#include <assert.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct Value Value;
typedef struct Node Node;
typedef struct State State;

struct FunctionData {
    Node* args;
    Node* body;
};

typedef Value* (*InvokableFunction)(State* state, Node* args, struct FunctionData* funcData, void* arg);

enum ValueType { INTEGER, STRING, FLOAT, ID, INVOKABLE, LIST };

enum NodeType {
    NODE_INTEGER,
    NODE_STRING,
    NODE_FLOAT,
    NODE_ID,
    NODE_SYMBOL,
    NODE_EXPRESSION,
    NODE_VALUE
};

struct Value {
    enum ValueType type;
    union {
        int64_t intValue;
        char* strValue;
        double floatValue;
        char* idValue;
        struct {
            InvokableFunction func;
            struct FunctionData* funcData;
            void* extraArgument;
        } invokableValue;
        struct {
            Value** items;
            size_t count;
            size_t capacity;
        } listValue;
    } data;
};

struct Node {
    enum NodeType type;
    union {
        int64_t intValue;             // For NodeType NODE_INTEGER
        char* strValue;               // For NodeType NODE_STRING
        double floatValue;            // For NodeType NODE_FLOAT
        char* symbolValue;            // For NodeType NODE_SYMBOL
        struct Node* expressionValue; // For NodeType NODE_EXPRESSION
        char* idValue;                // For NodeType NODE_ID
        Value* valueValue;            // For NodeType NODE_VALUE
    } value;
    struct Node* next;
};

struct ValueAndId {
    char* name;
    Value* value;
};

typedef struct {
    size_t count;
    size_t capacity;
    struct ValueAndId* items;
} Values;

typedef struct {
    size_t count;
    size_t capacity;
    size_t* items;
} Scope;

typedef struct {
    size_t count;
    size_t capacity;
    char** items;
} StringList;

struct State {
    Values values;
    Scope scopes;
    FILE* output;
    StringList libraryPaths;
};

#ifndef da_append
#define da_append(data, item)                                                  \
    do {                                                                       \
        if ((data)->count >= (data)->capacity) {                               \
            (data)->capacity = (data)->capacity ? (data)->capacity * 2 : 4;        \
            (data)->items =                                                        \
                realloc((data)->items, (data)->capacity * sizeof(*(data)->items)); \
            assert((data)->items != NULL);                                         \
        }                                                                      \
        (data)->items[(data)->count++] = (item);                               \
    } while (0)
#endif

Value* get_value(State* state, const char* name);
uint64_t get_integer_value(State* state, const char* name);
uint64_t get_integer_value_or(State* state, const char* name, uint64_t defaultValue);
double get_float_value(State* state, const char* name);
double get_float_value_or(State* state, const char* name, double defaultValue);
const char* get_string_value(State* state, const char* name);
const char* get_string_value_or(State* state, const char* name, const char* defaultValue);
void set_value(State* state, const char* name, Value* value);
void set_integer_value(State* state, const char* name, int64_t value);
void set_float_value(State* state, const char* name, double value);
void set_string_value(State* state, const char* name, const char* value);
void enter_scope(State* state);
void exit_scope(State* state);

Value* create_invokable_value(InvokableFunction func, struct FunctionData* funcData, void* extraArgument);
Node* create_integer_node(uint64_t value);
Value* create_integer_value(uint64_t value);
Node* create_string_node(const char* value);
Value* create_string_value(const char* value);
Node* create_float_node(double value);
Value* create_float_value(double value);
Node* create_id_node(const char* value);
Value* create_id_value(const char* value);
Node* create_symbol_node(const char* value);
void free_node(Node* node);
Value* evaluate_node(State* state, Node* node, struct FunctionData* funcData, void* extraArgument);
Value* evaluate_integer(State* state, Node* *node);
Value* evaluate_string(State* state, Node* *node);
Value* evaluate_float(State* state, Node* *node);
Value* evaluate_id(State* state, Node* *node);
Value* evaluate_symbol(State* state, Node* *node);
Value* evaluate_expression(State* state, Node* *node);

State* create_state();
void free_state(State* state);
void print_node(Node* node, FILE* output);
void print_to(Value* value, FILE* output);

#endif
