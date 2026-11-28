#ifndef CLAW_TYPE_H
#define CLAW_TYPE_H

#include <stdint.h>
#include <stdbool.h>

typedef struct Value Value;

void free_value(Value* value);

enum ValueType {
    TYPE_undefined = 0,
    TYPE_i8,
    TYPE_i16,
    TYPE_i32,
    TYPE_i64,
    TYPE_u8,
    TYPE_u16,
    TYPE_u32,
    TYPE_u64,
    TYPE_f32,
    TYPE_f64,
    TYPE_ptr,
    TYPE_list,
    TYPE_invokable,
    TYPE_string,
    TYPE_id,
    TYPE_c_varargs,
    TYPE_nil
};

typedef struct Node Node;
typedef struct State State;
typedef struct FunctionData FunctionData;

typedef Value *(*InvokableFunction)(State *state, Node *args,
                                    FunctionData *funcData, void *arg);

typedef int8_t i8;
typedef int16_t i16;
typedef int32_t i32;
typedef int64_t i64;
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef float f32;
typedef double f64;
typedef void *ptr;
typedef char *string;
typedef struct {
    size_t count;
    size_t capacity;
    Value** items;
}* list;
typedef char* id;
typedef struct {
    InvokableFunction func;
    FunctionData *funcData;
    void *extraArgument;
}* invokable;

struct Value {
  enum ValueType type;
  union {
    i8 i8Value;
    i16 i16Value;
    i32 i32Value;
    i64 i64Value;
    u8 u8Value;
    u16 u16Value;
    u32 u32Value;
    u64 u64Value;
    f32 f32Value;
    f64 f64Value;
    ptr ptrValue;
    list listValue;
    string stringValue;
    id idValue;
    invokable invokableValue;
  } data;
};

#define create(type) Value *create_##type##_value(type value)

create(i8);
create(i16);
create(i32);
create(i64);
create(u8);
create(u16);
create(u32);
create(u64);
create(f32);
create(f64);
create(ptr);
create(string);
create(id);
create(list);
create(invokable);

#undef create

bool is_integer(enum ValueType type);
bool is_float(enum ValueType type);
bool is_numeric(enum ValueType type);
bool is_signed_integer(enum ValueType type);
bool is_unsigned_integer(enum ValueType type);
bool is_pointer(enum ValueType type);
bool is_string(enum ValueType type);
bool is_list(enum ValueType type);
bool is_invokable(enum ValueType type);
bool is_id(enum ValueType type);
bool is_nil(enum ValueType type);

bool types_compatible(enum ValueType expected, enum ValueType actual);

bool convert_to_bool(Value* value);
i8 convert_to_i8(Value* value);
u8 convert_to_u8(Value* value);
i16 convert_to_i16(Value* value);
u16 convert_to_u16(Value* value);
i32 convert_to_i32(Value* value);
u32 convert_to_u32(Value* value);
i64 convert_to_i64(Value* value);
u64 convert_to_u64(Value* value);
f32 convert_to_f32(Value* value);
f64 convert_to_f64(Value* value);

Value* convert_to(Value* from, enum ValueType toType);

int get_operation(const char* op);
Value* evaluate_operation(int operator, State* state, Node* lhs, Node* rhs);

#endif
