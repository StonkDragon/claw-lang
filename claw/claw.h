#ifndef CLAW_H
#define CLAW_H

#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>

#include "claw-type.h"

typedef enum {
    ErrorType_None,
    ErrorType_NoValueProvided,
    ErrorType_InsufficientArguments,
    ErrorType_InvalidArgument,
    ErrorType_TypeMismatch,
    ErrorType_MemoryAllocationFailed,
    ErrorType_ModuleNotFound,
    ErrorType_UnknownOperator,
    ErrorType_Unknown
} ErrorType;

#define error(type) _error(type, __FILE__, __LINE__)

#if __has_attribute(noreturn)
#define NORETURN __attribute__((noreturn))
#else
#define NORETURN
#endif

NORETURN
static inline void _error(ErrorType type, const char* file, int line) {
    switch (type) {
        case ErrorType_None:

            break;
        case ErrorType_NoValueProvided:
            fprintf(stderr, "%s:%d: Error: No value provided for the variable.\n", file, line);
            break;
        case ErrorType_InsufficientArguments:
            fprintf(stderr, "%s:%d: Error: Insufficient arguments.\n", file, line);
            break;
        case ErrorType_InvalidArgument:
            fprintf(stderr, "%s:%d: Error: Invalid argument.\n", file, line);
            break;
        case ErrorType_TypeMismatch:
            fprintf(stderr, "%s:%d: Error: Type mismatch.\n", file, line);
            break;
        case ErrorType_MemoryAllocationFailed:
            fprintf(stderr, "%s:%d: Error: Memory allocation failed.\n", file, line);
            break;
        case ErrorType_ModuleNotFound:
            fprintf(stderr, "%s:%d: Error: Module not found.\n", file, line);
            break;
        case ErrorType_UnknownOperator:
            fprintf(stderr, "%s:%d: Error: Operator not found.\n", file, line);
            break;
        default:
            fprintf(stderr, "%s:%d: Error: Unknown error.\n", file, line);
    }
    
    exit(EXIT_FAILURE);
}

extern const char *value_type_to_string[];

enum NodeType {
  NODE_INTEGER,
  NODE_STRING,
  NODE_FLOAT,
  NODE_ID,
  NODE_SYMBOL,
  NODE_EXPRESSION,
  NODE_VALUE
};

struct Node {
  enum NodeType type;
  union {
    int64_t intValue;             // For NodeType NODE_INTEGER
    char *strValue;               // For NodeType NODE_STRING
    double floatValue;            // For NodeType NODE_FLOAT
    char *symbolValue;            // For NodeType NODE_SYMBOL
    struct Node *expressionValue; // For NodeType NODE_EXPRESSION
    char *idValue;                // For NodeType NODE_ID
    Value *valueValue;            // For NodeType NODE_VALUE
  } value;
  struct Node *next;
};

struct ValueAndId {
  char *name;
  Value *value;
};

typedef struct {
  size_t count;
  size_t capacity;
  struct ValueAndId *items;
} Values;

struct Argument {
  char *name;
  enum ValueType type;
};

struct Arguments {
  size_t count;
  size_t capacity;
  struct Argument *items;
};

struct FunctionData {
  struct Arguments args;
  Node *body;
};

typedef struct {
  size_t count;
  size_t capacity;
  size_t *items;
} Scope;

typedef struct {
  size_t count;
  size_t capacity;
  char **items;
} StringList;

struct State {
  Values values;
  Scope scopes;
  FILE *output;
  StringList libraryPaths;
};

#ifndef da_append
#define da_append(data, item)                                                  \
  do {                                                                         \
    if ((data)->count >= (data)->capacity) {                                   \
      (data)->capacity = (data)->capacity ? (data)->capacity * 2 : 4;          \
      (data)->items =                                                          \
          realloc((data)->items, (data)->capacity * sizeof(*(data)->items));   \
      assert((data)->items != NULL);                                           \
    }                                                                          \
    (data)->items[(data)->count++] = (item);                                   \
  } while (0)
#endif

Value *get_value(State *state, const char *name);
void set_value_for_args(State* state, const char* name, Value* value);
void set_value(State *state, const char *name, Value *value);

#define values(type) type get_##type##_value(State *state, const char *name); \
type get_##type##_value_or(State *state, const char *name, type defaultValue); \
void set_##type##_value(State *state, const char *name, type value)

values(i8);
values(i16);
values(i32);
values(i64);
values(u8);
values(u16);
values(u32);
values(u64);
values(f32);
values(f64);
values(ptr);
values(id);
values(string);
values(list);
values(invokable);

#undef values

void enter_scope(State *state);
void exit_scope(State *state);

invokable create_invokable(InvokableFunction func, struct FunctionData *funcData, void *extraArgument);
list create_list();
Node *create_integer_node(uint64_t value);
Node *create_string_node(const char *value);
Node *create_float_node(double value);
Node *create_id_node(const char *value);
Node *create_symbol_node(const char *value);
void free_node(Node *node);
Value *evaluate_node(State *state, Node *node, struct FunctionData *funcData,
                     void *extraArgument);
Value *evaluate_integer(State *state, Node **node);
Value *evaluate_string(State *state, Node **node);
Value *evaluate_float(State *state, Node **node);
Value *evaluate_id(State *state, Node **node);
Value *evaluate_symbol(State *state, Node **node);
Value *evaluate_expression(State *state, Node **node);

State *create_state();
void free_state(State *state);
void print_node(Node *node, FILE *output);
void print_to(Value *value, FILE *output);

#endif
