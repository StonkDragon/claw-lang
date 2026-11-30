#ifndef CLAW_TYPE_H
#define CLAW_TYPE_H

#include <stdint.h>
#include <stdbool.h>

#include "claw-common.h"

extern const char* value_type_to_string[];

enum ValueType {
    TYPE_unknown = -1,
    TYPE_nil = 0,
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
    TYPE_id,
    TYPE_dict
};

typedef struct Value Value;
typedef struct KVPair KVPair;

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
typedef u64 id;
typedef struct {
    size_t count;
    size_t capacity;
    struct KVPair* items;
} dict;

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
        dict dictValue;
        id idValue;
    } data;
};

struct KVPair {
    Value key;          // the key of the key-value pair
    Value value;        // the value associated with the key
};

bool is_integer(enum ValueType type);
bool is_float(enum ValueType type);
bool is_numeric(enum ValueType type);
bool is_signed_integer(enum ValueType type);
bool is_unsigned_integer(enum ValueType type);
bool is_pointer(enum ValueType type);
bool is_dict(enum ValueType type);
bool is_id(enum ValueType type);
bool is_nil(enum ValueType type);

#if __has_attribute(noreturn)
__attribute__((noreturn))
#endif
void runtime_error(const char* message, ...);

bool types_compatible(enum ValueType expected, enum ValueType actual);

bool convert_to_bool(Value value);
i8 convert_to_i8(Value value);
u8 convert_to_u8(Value value);
i16 convert_to_i16(Value value);
u16 convert_to_u16(Value value);
i32 convert_to_i32(Value value);
u32 convert_to_u32(Value value);
i64 convert_to_i64(Value value);
u64 convert_to_u64(Value value);
f32 convert_to_f32(Value value);
f64 convert_to_f64(Value value);

Value convert_to(Value from, enum ValueType toType);

enum ValueType smallest_common_type(enum ValueType type1, enum ValueType type2);

Value math_add(Value a, Value b);
Value math_sub(Value a, Value b);
Value math_mul(Value a, Value b);
Value math_div(Value a, Value b);
Value math_mod(Value a, Value b);
Value math_neg(Value a);
Value math_abs(Value a);
Value math_land(Value a, Value b);
Value math_lor(Value a, Value b);
Value math_lnot(Value a);
Value logic_eq(Value a, Value b);
Value logic_ne(Value a, Value b);
Value logic_lt(Value a, Value b);
Value logic_le(Value a, Value b);
Value logic_gt(Value a, Value b);
Value logic_ge(Value a, Value b);
Value logic_not(Value a);

Value dict_get(Value dictValue, Value key);
void dict_set(Value* dictValue, Value key, Value value);

#endif
