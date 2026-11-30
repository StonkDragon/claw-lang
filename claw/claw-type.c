#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>

#include "claw-type.h"

const char* value_type_to_string[] = {
    [TYPE_nil] = "nil",
    [TYPE_i8] = "i8",
    [TYPE_i16] = "i16",
    [TYPE_i32] = "i32",
    [TYPE_i64] = "i64",
    [TYPE_u8] = "u8",
    [TYPE_u16] = "u16",
    [TYPE_u32] = "u32",
    [TYPE_u64] = "u64",
    [TYPE_f32] = "f32",
    [TYPE_f64] = "f64",
    [TYPE_ptr] = "ptr",
    [TYPE_id] = "id",
    [TYPE_dict] = "dict"
};

bool is_integer(enum ValueType type) {
    return is_signed_integer(type) || is_unsigned_integer(type);
}

bool is_float(enum ValueType type) {
    return type == TYPE_f32 || type == TYPE_f64;
}

bool is_numeric(enum ValueType type) {
    return is_integer(type) || is_float(type);
}

bool is_signed_integer(enum ValueType type) {
    return type == TYPE_i8 || type == TYPE_i16 || type == TYPE_i32 || type == TYPE_i64;
}

bool is_unsigned_integer(enum ValueType type) {
    return type == TYPE_u8 || type == TYPE_u16 || type == TYPE_u32 || type == TYPE_u64;
}

bool is_pointer(enum ValueType type) {
    return type == TYPE_ptr;
}

bool is_dict(enum ValueType type) {
    return type == TYPE_dict;
}

bool is_id(enum ValueType type) {
    return type == TYPE_id;
}

bool is_nil(enum ValueType type) {
    return type == TYPE_nil;
}

bool types_compatible(enum ValueType expected, enum ValueType actual) {
    if (expected == TYPE_nil) {
        return true; // TYPE_nil means any type is acceptable
    }
    
    // printf("Checking type compatibility: expected %s (%d), actual %s (%d)\n", value_type_to_string[expected], expected, value_type_to_string[actual], actual);

    bool valid = 
        expected == actual ||
        (is_signed_integer(expected) && is_signed_integer(actual)) || // Allow implicit conversion between signed integers
        (is_unsigned_integer(expected) && is_unsigned_integer(actual)) || // Allow implicit conversion between unsigned integers
        (is_float(expected) && is_float(actual)) || // Allow implicit conversion between floats
        (is_integer(expected) && is_float(actual)); // Allow implicit conversion from integer to float

    // printf("Type compatibility result: %s\n", valid ? "true" : "false");

    return valid;
}

#if __has_attribute(noreturn)
__attribute__((noreturn))
#endif
void runtime_error(const char* message, ...) {
    va_list args;
    va_start(args, message);
    fprintf(stderr, "Runtime error: ");
    vfprintf(stderr, message, args);
    fprintf(stderr, "\n");
    va_end(args);
    exit(EXIT_FAILURE);
}

#define make_value(_type, _value) ((Value){.type = _type, .data = {.i64Value = _value}})

bool convert_to_bool(Value value) {
    switch (value.type) {
        case TYPE_i8: return value.data.i8Value != 0;
        case TYPE_i16: return value.data.i16Value != 0;
        case TYPE_i32: return value.data.i32Value != 0;
        case TYPE_i64: return value.data.i64Value != 0;
        case TYPE_u8: return value.data.u8Value != 0;
        case TYPE_u16: return value.data.u16Value != 0;
        case TYPE_u32: return value.data.u32Value != 0;
        case TYPE_u64: return value.data.u64Value != 0;
        case TYPE_f32: return value.data.f32Value != 0.0f;
        case TYPE_f64: return value.data.f64Value != 0.0;
        case TYPE_ptr: return value.data.ptrValue != NULL;
        case TYPE_id: return value.data.idValue != 0;
        case TYPE_dict: return value.data.dictValue.count > 0;
        case TYPE_nil: return false;
        default: runtime_error("Cannot convert value of type %s to bool", value_type_to_string[value.type]);
    }
}

#define num_convert(target_type) \
    target_type convert_to_##target_type(Value value) { \
        switch (value.type) { \
            case TYPE_i8: return (target_type)value.data.i8Value; \
            case TYPE_i16: return (target_type)value.data.i16Value; \
            case TYPE_i32: return (target_type)value.data.i32Value; \
            case TYPE_i64: return (target_type)value.data.i64Value; \
            case TYPE_u8: return (target_type)value.data.u8Value; \
            case TYPE_u16: return (target_type)value.data.u16Value; \
            case TYPE_u32: return (target_type)value.data.u32Value; \
            case TYPE_u64: return (target_type)value.data.u64Value; \
            case TYPE_f32: return (target_type)value.data.f32Value; \
            case TYPE_f64: return (target_type)value.data.f64Value; \
            default: runtime_error("Cannot convert value of type %s to " #target_type, value_type_to_string[value.type]); \
        } \
    }

num_convert(i8)
num_convert(i16)
num_convert(i32)
num_convert(i64)
num_convert(u8)
num_convert(u16)
num_convert(u32)
num_convert(u64)
num_convert(f32)
num_convert(f64)
    
Value convert_to(Value from, enum ValueType toType) {
    Value result = {0};
    result.type = toType;

    switch (toType) {
        case TYPE_i8:  result.data.i8Value  = convert_to_i8(from);  break;
        case TYPE_i16: result.data.i16Value = convert_to_i16(from); break;
        case TYPE_i32: result.data.i32Value = convert_to_i32(from); break;
        case TYPE_i64: result.data.i64Value = convert_to_i64(from); break;
        case TYPE_u8:  result.data.u8Value  = convert_to_u8(from);  break;
        case TYPE_u16: result.data.u16Value = convert_to_u16(from); break;
        case TYPE_u32: result.data.u32Value = convert_to_u32(from); break;
        case TYPE_u64: result.data.u64Value = convert_to_u64(from); break;
        case TYPE_f32: result.data.f32Value = convert_to_f32(from); break;
        case TYPE_f64: result.data.f64Value = convert_to_f64(from); break;
        default: runtime_error("Cannot convert value of type %s to %s", value_type_to_string[from.type], value_type_to_string[toType]);
    }
    return result;
}

enum ValueType smallest_common_type(enum ValueType type1, enum ValueType type2) {
    if (is_float(type1) || is_float(type2)) {
        if (type1 == TYPE_f64 || type2 == TYPE_f64) {
            return TYPE_f64;
        } else {
            return TYPE_f32;
        }
    } else if (is_integer(type1) && is_float(type2)) {
        return type2; // Promote integer to float
    } else if (is_float(type1) && is_integer(type2)) {
        return type1; // Promote integer to float
    } else if (is_integer(type1) && is_integer(type2)) {
        // Promote to the larger integer type
        if (is_signed_integer(type1) && is_signed_integer(type2)) {
            if (type1 == TYPE_i64 || type2 == TYPE_i64) {
                return TYPE_i64;
            } else if (type1 == TYPE_i32 || type2 == TYPE_i32) {
                return TYPE_i32;
            } else if (type1 == TYPE_i16 || type2 == TYPE_i16) {
                return TYPE_i16;
            } else {
                return TYPE_i8;
            }
        } else if (is_unsigned_integer(type1) && is_unsigned_integer(type2)) {
            if (type1 == TYPE_u64 || type2 == TYPE_u64) {
                return TYPE_u64;
            } else if (type1 == TYPE_u32 || type2 == TYPE_u32) {
                return TYPE_u32;
            } else if (type1 == TYPE_u16 || type2 == TYPE_u16) {
                return TYPE_u16;
            } else {
                return TYPE_u8;
            }
        } else {
            // One is signed and the other is unsigned, promote to the larger type
            if (type1 == TYPE_i64 || type2 == TYPE_i64 || type1 == TYPE_u64 || type2 == TYPE_u64) {
                return TYPE_i64; // Promote to signed 64-bit
            } else if (type1 == TYPE_i32 || type2 == TYPE_i32 || type1 == TYPE_u32 || type2 == TYPE_u32) {
                return TYPE_i32; // Promote to signed 32-bit
            } else if (type1 == TYPE_i16 || type2 == TYPE_i16 || type1 == TYPE_u16 || type2 == TYPE_u16) {
                return TYPE_i16; // Promote to signed 16-bit
            } else {
                return TYPE_i8; // Promote to signed 8-bit
            }
        }
    }
    runtime_error("Cannot determine smallest common type for %s and %s", value_type_to_string[type1], value_type_to_string[type2]);
}

Value math_add(Value a, Value b) {
    if (!is_numeric(a.type) || !is_numeric(b.type) || !is_pointer(a.type) || !is_pointer(b.type)) {
        runtime_error("Cannot add non-numeric types: %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }

    enum ValueType commonType = smallest_common_type(a.type, b.type);
    Value result = {0};
    result.type = commonType;

    switch (commonType) {
        case TYPE_i8:  result.data.i8Value  = convert_to_i8(a)  + convert_to_i8(b);  break;
        case TYPE_i16: result.data.i16Value = convert_to_i16(a) + convert_to_i16(b); break;
        case TYPE_i32: result.data.i32Value = convert_to_i32(a) + convert_to_i32(b); break;
        case TYPE_i64: result.data.i64Value = convert_to_i64(a) + convert_to_i64(b); break;
        case TYPE_u8:  result.data.u8Value  = convert_to_u8(a)  + convert_to_u8(b);  break;
        case TYPE_u16: result.data.u16Value = convert_to_u16(a) + convert_to_u16(b); break;
        case TYPE_u32: result.data.u32Value = convert_to_u32(a) + convert_to_u32(b); break;
        case TYPE_u64: result.data.u64Value = convert_to_u64(a) + convert_to_u64(b); break;
        case TYPE_f32: result.data.f32Value = convert_to_f32(a) + convert_to_f32(b); break;
        case TYPE_f64: result.data.f64Value = convert_to_f64(a) + convert_to_f64(b); break;
        default: runtime_error("Cannot add values of type %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }

    return result;
}

Value math_sub(Value a, Value b) {
    if (!is_numeric(a.type) || !is_numeric(b.type) || !is_pointer(a.type) || !is_pointer(b.type)) {
        runtime_error("Cannot subtract non-numeric types: %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }

    enum ValueType commonType = smallest_common_type(a.type, b.type);
    Value result = {0};
    result.type = commonType;

    switch (commonType) {
        case TYPE_i8:  result.data.i8Value  = convert_to_i8(a)  - convert_to_i8(b);  break;
        case TYPE_i16: result.data.i16Value = convert_to_i16(a) - convert_to_i16(b); break;
        case TYPE_i32: result.data.i32Value = convert_to_i32(a) - convert_to_i32(b); break;
        case TYPE_i64: result.data.i64Value = convert_to_i64(a) - convert_to_i64(b); break;
        case TYPE_u8:  result.data.u8Value  = convert_to_u8(a)  - convert_to_u8(b);  break;
        case TYPE_u16: result.data.u16Value = convert_to_u16(a) - convert_to_u16(b); break;
        case TYPE_u32: result.data.u32Value = convert_to_u32(a) - convert_to_u32(b); break;
        case TYPE_u64: result.data.u64Value = convert_to_u64(a) - convert_to_u64(b); break;
        case TYPE_f32: result.data.f32Value = convert_to_f32(a) - convert_to_f32(b); break;
        case TYPE_f64: result.data.f64Value = convert_to_f64(a) - convert_to_f64(b); break;
        default: runtime_error("Cannot subtract values of type %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }

    return result;
}

Value math_mul(Value a, Value b) {
    if (!is_numeric(a.type) || !is_numeric(b.type)) {
        runtime_error("Cannot multiply non-numeric types: %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }

    enum ValueType commonType = smallest_common_type(a.type, b.type);
    Value result = {0};
    result.type = commonType;

    switch (commonType) {
        case TYPE_i8:  result.data.i8Value  = convert_to_i8(a)  * convert_to_i8(b);  break;
        case TYPE_i16: result.data.i16Value = convert_to_i16(a) * convert_to_i16(b); break;
        case TYPE_i32: result.data.i32Value = convert_to_i32(a) * convert_to_i32(b); break;
        case TYPE_i64: result.data.i64Value = convert_to_i64(a) * convert_to_i64(b); break;
        case TYPE_u8:  result.data.u8Value  = convert_to_u8(a)  * convert_to_u8(b);  break;
        case TYPE_u16: result.data.u16Value = convert_to_u16(a) * convert_to_u16(b); break;
        case TYPE_u32: result.data.u32Value = convert_to_u32(a) * convert_to_u32(b); break;
        case TYPE_u64: result.data.u64Value = convert_to_u64(a) * convert_to_u64(b); break;
        case TYPE_f32: result.data.f32Value = convert_to_f32(a) * convert_to_f32(b); break;
        case TYPE_f64: result.data.f64Value = convert_to_f64(a) * convert_to_f64(b); break;
        default: runtime_error("Cannot multiply values of type %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }

    return result;
}

Value math_div(Value a, Value b) {
    if (!is_numeric(a.type) || !is_numeric(b.type)) {
        runtime_error("Cannot divide non-numeric types: %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }

    enum ValueType commonType = smallest_common_type(a.type, b.type);
    Value result = {0};
    result.type = commonType;

    switch (commonType) {
        case TYPE_i8:  result.data.i8Value  = convert_to_i8(a)  / convert_to_i8(b);  break;
        case TYPE_i16: result.data.i16Value = convert_to_i16(a) / convert_to_i16(b); break;
        case TYPE_i32: result.data.i32Value = convert_to_i32(a) / convert_to_i32(b); break;
        case TYPE_i64: result.data.i64Value = convert_to_i64(a) / convert_to_i64(b); break;
        case TYPE_u8:  result.data.u8Value  = convert_to_u8(a)  / convert_to_u8(b);  break;
        case TYPE_u16: result.data.u16Value = convert_to_u16(a) / convert_to_u16(b); break;
        case TYPE_u32: result.data.u32Value = convert_to_u32(a) / convert_to_u32(b); break;
        case TYPE_u64: result.data.u64Value = convert_to_u64(a) / convert_to_u64(b); break;
        case TYPE_f32: result.data.f32Value = convert_to_f32(a) / convert_to_f32(b); break;
        case TYPE_f64: result.data.f64Value = convert_to_f64(a) / convert_to_f64(b); break;
        default: runtime_error("Cannot divide values of type %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }

    return result;
}

Value math_mod(Value a, Value b) {
    if (!is_integer(a.type) || !is_integer(b.type)) {
        runtime_error("Cannot perform modulus on non-integer types: %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }

    enum ValueType commonType = smallest_common_type(a.type, b.type);
    Value result = {0};
    result.type = commonType;

    switch (commonType) {
        case TYPE_i8:  result.data.i8Value  = convert_to_i8(a)  % convert_to_i8(b);  break;
        case TYPE_i16: result.data.i16Value = convert_to_i16(a) % convert_to_i16(b); break;
        case TYPE_i32: result.data.i32Value = convert_to_i32(a) % convert_to_i32(b); break;
        case TYPE_i64: result.data.i64Value = convert_to_i64(a) % convert_to_i64(b); break;
        case TYPE_u8:  result.data.u8Value  = convert_to_u8(a)  % convert_to_u8(b);  break;
        case TYPE_u16: result.data.u16Value = convert_to_u16(a) % convert_to_u16(b); break;
        case TYPE_u32: result.data.u32Value = convert_to_u32(a) % convert_to_u32(b); break;
        case TYPE_u64: result.data.u64Value = convert_to_u64(a) % convert_to_u64(b); break;
        case TYPE_f32: result.data.f32Value = fmodf(convert_to_f32(a), convert_to_f32(b)); break;
        case TYPE_f64: result.data.f64Value = fmod(convert_to_f64(a), convert_to_f64(b)); break;
        default: runtime_error("Cannot perform modulus on values of type %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }

    return result;
}

Value math_neg(Value a) {
    if (!is_numeric(a.type)) {
        runtime_error("Cannot negate non-numeric type: %s", value_type_to_string[a.type]);
    }

    Value result = {0};
    result.type = a.type;

    switch (a.type) {
        case TYPE_i8:  result.data.i8Value  = -convert_to_i8(a);  break;
        case TYPE_i16: result.data.i16Value = -convert_to_i16(a); break;
        case TYPE_i32: result.data.i32Value = -convert_to_i32(a); break;
        case TYPE_i64: result.data.i64Value = -convert_to_i64(a); break;
        case TYPE_u8:  result.data.u8Value  = (u8)(-convert_to_u8(a));  break;
        case TYPE_u16: result.data.u16Value = (u16)(-convert_to_u16(a)); break;
        case TYPE_u32: result.data.u32Value = (u32)(-convert_to_u32(a)); break;
        case TYPE_u64: result.data.u64Value = (u64)(-convert_to_u64(a)); break;
        case TYPE_f32: result.data.f32Value = -convert_to_f32(a); break;
        case TYPE_f64: result.data.f64Value = -convert_to_f64(a); break;
        default: runtime_error("Cannot negate value of type %s", value_type_to_string[a.type]);
    }

    return result;
}

Value math_abs(Value a) {
    if (!is_numeric(a.type)) {
        runtime_error("Cannot take absolute value of non-numeric type: %s", value_type_to_string[a.type]);
    }

    Value result = {0};
    result.type = a.type;

    switch (a.type) {
        case TYPE_i8:  result.data.i8Value  = abs(convert_to_i8(a));  break;
        case TYPE_i16: result.data.i16Value = abs(convert_to_i16(a)); break;
        case TYPE_i32: result.data.i32Value = abs(convert_to_i32(a)); break;
        case TYPE_i64: result.data.i64Value = llabs(convert_to_i64(a)); break;
        case TYPE_u8:  result.data.u8Value  = convert_to_u8(a);  break; // Unsigned types are already non-negative
        case TYPE_u16: result.data.u16Value = convert_to_u16(a); break;
        case TYPE_u32: result.data.u32Value = convert_to_u32(a); break;
        case TYPE_u64: result.data.u64Value = convert_to_u64(a); break;
        case TYPE_f32: result.data.f32Value = fabsf(convert_to_f32(a)); break;
        case TYPE_f64: result.data.f64Value = fabs(convert_to_f64(a)); break;
        default: runtime_error("Cannot take absolute value of value of type %s", value_type_to_string[a.type]);
    }

    return result;
}

Value math_land(Value a, Value b) {
    if (!is_integer(a.type) || !is_integer(b.type)) {
        runtime_error("Cannot perform bitwise AND on non-integer types: %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }

    enum ValueType commonType = smallest_common_type(a.type, b.type);
    Value result = {0};
    result.type = commonType;

    switch (commonType) {
        case TYPE_i8:  result.data.i8Value  = convert_to_i8(a)  & convert_to_i8(b);  break;
        case TYPE_i16: result.data.i16Value = convert_to_i16(a) & convert_to_i16(b); break;
        case TYPE_i32: result.data.i32Value = convert_to_i32(a) & convert_to_i32(b); break;
        case TYPE_i64: result.data.i64Value = convert_to_i64(a) & convert_to_i64(b); break;
        case TYPE_u8:  result.data.u8Value  = convert_to_u8(a)  & convert_to_u8(b);  break;
        case TYPE_u16: result.data.u16Value = convert_to_u16(a) & convert_to_u16(b); break;
        case TYPE_u32: result.data.u32Value = convert_to_u32(a) & convert_to_u32(b); break;
        case TYPE_u64: result.data.u64Value = convert_to_u64(a) & convert_to_u64(b); break;
        default: runtime_error("Cannot perform bitwise AND on values of type %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }
    return result;
}

Value math_lor(Value a, Value b) {
    if (!is_integer(a.type) || !is_integer(b.type)) {
        runtime_error("Cannot perform bitwise OR on non-integer types: %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }

    enum ValueType commonType = smallest_common_type(a.type, b.type);
    Value result = {0};
    result.type = commonType;

    switch (commonType) {
        case TYPE_i8:  result.data.i8Value  = convert_to_i8(a)  | convert_to_i8(b);  break;
        case TYPE_i16: result.data.i16Value = convert_to_i16(a) | convert_to_i16(b); break;
        case TYPE_i32: result.data.i32Value = convert_to_i32(a) | convert_to_i32(b); break;
        case TYPE_i64: result.data.i64Value = convert_to_i64(a) | convert_to_i64(b); break;
        case TYPE_u8:  result.data.u8Value  = convert_to_u8(a)  | convert_to_u8(b);  break;
        case TYPE_u16: result.data.u16Value = convert_to_u16(a) | convert_to_u16(b); break;
        case TYPE_u32: result.data.u32Value = convert_to_u32(a) | convert_to_u32(b); break;
        case TYPE_u64: result.data.u64Value = convert_to_u64(a) | convert_to_u64(b); break;
        default: runtime_error("Cannot perform bitwise OR on values of type %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }
    return result;
}

Value math_lxor(Value a, Value b) {
    if (!is_integer(a.type) || !is_integer(b.type)) {
        runtime_error("Cannot perform bitwise XOR on non-integer types: %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }

    enum ValueType commonType = smallest_common_type(a.type, b.type);
    Value result = {0};
    result.type = commonType;

    switch (commonType) {
        case TYPE_i8:  result.data.i8Value  = convert_to_i8(a)  ^ convert_to_i8(b);  break;
        case TYPE_i16: result.data.i16Value = convert_to_i16(a) ^ convert_to_i16(b); break;
        case TYPE_i32: result.data.i32Value = convert_to_i32(a) ^ convert_to_i32(b); break;
        case TYPE_i64: result.data.i64Value = convert_to_i64(a) ^ convert_to_i64(b); break;
        case TYPE_u8:  result.data.u8Value  = convert_to_u8(a)  ^ convert_to_u8(b);  break;
        case TYPE_u16: result.data.u16Value = convert_to_u16(a) ^ convert_to_u16(b); break;
        case TYPE_u32: result.data.u32Value = convert_to_u32(a) ^ convert_to_u32(b); break;
        case TYPE_u64: result.data.u64Value = convert_to_u64(a) ^ convert_to_u64(b); break;
        default: runtime_error("Cannot perform bitwise XOR on values of type %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }
    return result;
}

Value math_lnot(Value a) {
    if (!is_integer(a.type)) {
        runtime_error("Cannot perform bitwise NOT on non-integer type: %s", value_type_to_string[a.type]);
    }

    Value result = {0};
    result.type = a.type;

    switch (a.type) {
        case TYPE_i8:  result.data.i8Value  = ~convert_to_i8(a);  break;
        case TYPE_i16: result.data.i16Value = ~convert_to_i16(a); break;
        case TYPE_i32: result.data.i32Value = ~convert_to_i32(a); break;
        case TYPE_i64: result.data.i64Value = ~convert_to_i64(a); break;
        case TYPE_u8:  result.data.u8Value  = ~convert_to_u8(a);  break;
        case TYPE_u16: result.data.u16Value = ~convert_to_u16(a); break;
        case TYPE_u32: result.data.u32Value = ~convert_to_u32(a); break;
        case TYPE_u64: result.data.u64Value = ~convert_to_u64(a); break;
        default: runtime_error("Cannot perform bitwise NOT on value of type %s", value_type_to_string[a.type]);
    }
    return result;
}

Value dict_get(Value dictValue, Value key) {
    if (dictValue.type != TYPE_dict) {
        runtime_error("Cannot get key from non-dict type: %s", value_type_to_string[dictValue.type]);
    }

    for (size_t i = 0; i < dictValue.data.dictValue.count; i++) {
        if (logic_eq(dictValue.data.dictValue.items[i].key, key).data.i8Value) {
            return dictValue.data.dictValue.items[i].value;
        }
    }
    return make_value(TYPE_nil, 0); // Return nil if key not found
}

void dict_set(Value* dictValue, Value key, Value value) {
    if (dictValue == NULL) {
        runtime_error("Cannot set key in a NULL dict value");
    }
    if (dictValue->type != TYPE_dict) {
        runtime_error("Cannot set key in non-dict type: %s", value_type_to_string[dictValue->type]);
    }

    for (size_t i = 0; i < dictValue->data.dictValue.count; i++) {
        if (logic_eq(dictValue->data.dictValue.items[i].key, key).data.i8Value) {
            dictValue->data.dictValue.items[i].value = value;
        }
    }

    // If key not found, add a new key-value pair
    KVPair newPair = { .key = key, .value = value };
    da_append(&dictValue->data.dictValue, newPair);
}

Value logic_eq(Value a, Value b) {
    if (a.type != b.type) {
        return make_value(TYPE_i8, 0); // Different types are not equal
    }

    Value result = {0};
    result.type = TYPE_i8;

    switch (a.type) {
        case TYPE_i8:  result.data.i8Value = (convert_to_i8(a)  == convert_to_i8(b)); break;
        case TYPE_i16: result.data.i8Value = (convert_to_i16(a) == convert_to_i16(b)); break;
        case TYPE_i32: result.data.i8Value = (convert_to_i32(a) == convert_to_i32(b)); break;
        case TYPE_i64: result.data.i8Value = (convert_to_i64(a) == convert_to_i64(b)); break;
        case TYPE_u8:  result.data.i8Value = (convert_to_u8(a)  == convert_to_u8(b)); break;
        case TYPE_u16: result.data.i8Value = (convert_to_u16(a) == convert_to_u16(b)); break;
        case TYPE_u32: result.data.i8Value = (convert_to_u32(a) == convert_to_u32(b)); break;
        case TYPE_u64: result.data.i8Value = (convert_to_u64(a) == convert_to_u64(b)); break;
        case TYPE_f32: result.data.i8Value = (convert_to_f32(a) == convert_to_f32(b)); break;
        case TYPE_f64: result.data.i8Value = (convert_to_f64(a) == convert_to_f64(b)); break;
        case TYPE_ptr: result.data.i8Value = (a.data.ptrValue == b.data.ptrValue); break;
        case TYPE_id: result.data.i8Value = (a.data.idValue == b.data.idValue); break;
        case TYPE_dict: {
                bool equal = false;
                if (a.data.dictValue.count != b.data.dictValue.count) {
                    equal = false;
                } else {
                    for (size_t i = 0; i < a.data.dictValue.count; i++) {
                        Value keyA = a.data.dictValue.items[i].key;
                        Value valueA = a.data.dictValue.items[i].value;
                        Value valueB = dict_get(b, keyA);
                        if (!logic_eq(valueA, valueB).data.i8Value) {
                            equal = false;
                            break;
                        }
                    }
                }
                result.data.i8Value = equal;
                break;
            }
        case TYPE_nil: result.data.i8Value = 1; // Both are nil, considered equal
            break;
        default: runtime_error("Cannot compare values of type %s for equality", value_type_to_string[a.type]);
    }
    return result;
}

Value logic_ne(Value a, Value b) {
    Value eqResult = logic_eq(a, b);
    eqResult.data.i8Value = !eqResult.data.i8Value; // Negate the equality result
    return eqResult;
}

Value logic_lt(Value a, Value b) {
    if (!is_numeric(a.type) || !is_numeric(b.type)) {
        runtime_error("Cannot compare non-numeric types: %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }

    Value result = {0};
    result.type = TYPE_i8; // Result of comparison is a boolean (i8)

    enum ValueType commonType = smallest_common_type(a.type, b.type);
    switch (commonType) {
        case TYPE_i8:  result.data.i8Value = (convert_to_i8(a)  < convert_to_i8(b)); break;
        case TYPE_i16: result.data.i8Value = (convert_to_i16(a) < convert_to_i16(b)); break;
        case TYPE_i32: result.data.i8Value = (convert_to_i32(a) < convert_to_i32(b)); break;
        case TYPE_i64: result.data.i8Value = (convert_to_i64(a) < convert_to_i64(b)); break;
        case TYPE_u8:  result.data.i8Value = (convert_to_u8(a)  < convert_to_u8(b)); break;
        case TYPE_u16: result.data.i8Value = (convert_to_u16(a) < convert_to_u16(b)); break;
        case TYPE_u32: result.data.i8Value = (convert_to_u32(a) < convert_to_u32(b)); break;
        case TYPE_u64: result.data.i8Value = (convert_to_u64(a) < convert_to_u64(b)); break;
        case TYPE_f32: result.data.i8Value = (convert_to_f32(a) < convert_to_f32(b)); break;
        case TYPE_f64: result.data.i8Value = (convert_to_f64(a) < convert_to_f64(b)); break;
        default: runtime_error("Cannot compare values of type %s and %s for less-than", value_type_to_string[a.type], value_type_to_string[b.type]);
    }
    return result;
}

Value logic_gt(Value a, Value b) {
    if (!is_numeric(a.type) || !is_numeric(b.type)) {
        runtime_error("Cannot compare non-numeric types: %s and %s", value_type_to_string[a.type], value_type_to_string[b.type]);
    }

    Value result = {0};
    result.type = TYPE_i8; // Result of comparison is a boolean (i8)

    enum ValueType commonType = smallest_common_type(a.type, b.type);
    switch (commonType) {
        case TYPE_i8:  result.data.i8Value = (convert_to_i8(a)  > convert_to_i8(b)); break;
        case TYPE_i16: result.data.i8Value = (convert_to_i16(a) > convert_to_i16(b)); break;
        case TYPE_i32: result.data.i8Value = (convert_to_i32(a) > convert_to_i32(b)); break;
        case TYPE_i64: result.data.i8Value = (convert_to_i64(a) > convert_to_i64(b)); break;
        case TYPE_u8:  result.data.i8Value = (convert_to_u8(a)  > convert_to_u8(b)); break;
        case TYPE_u16: result.data.i8Value = (convert_to_u16(a) > convert_to_u16(b)); break;
        case TYPE_u32: result.data.i8Value = (convert_to_u32(a) > convert_to_u32(b)); break;
        case TYPE_u64: result.data.i8Value = (convert_to_u64(a) > convert_to_u64(b)); break;
        case TYPE_f32: result.data.i8Value = (convert_to_f32(a) > convert_to_f32(b)); break;
        case TYPE_f64: result.data.i8Value = (convert_to_f64(a) > convert_to_f64(b)); break;
        default: runtime_error("Cannot compare values of type %s and %s for greater-than", value_type_to_string[a.type], value_type_to_string[b.type]);
    }
    return result;
}

Value logic_le(Value a, Value b) {
    Value gtResult = logic_gt(a, b);
    gtResult.data.i8Value = !gtResult.data.i8Value; // Negate the greater-than result
    return gtResult;
}

Value logic_ge(Value a, Value b) {
    Value ltResult = logic_lt(a, b);
    ltResult.data.i8Value = !ltResult.data.i8Value; // Negate the less-than result
    return ltResult;
}

Value logic_not(Value a) {
    if (!is_integer(a.type)) {
        runtime_error("Cannot perform logical NOT on non-integer type: %s", value_type_to_string[a.type]);
    }
    return make_value(TYPE_i8, !a.data.i8Value); // Return the logical NOT of the integer value
}
