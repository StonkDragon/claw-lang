#include <math.h>
#include <string.h>
#include <stdlib.h>

#include "claw.h"
#include "claw-type.h"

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

bool is_string(enum ValueType type) {
    return type == TYPE_string;
}

bool is_list(enum ValueType type) {
    return type == TYPE_list;
}

bool is_invokable(enum ValueType type) {
    return type == TYPE_invokable;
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
        (is_pointer(expected) && is_string(actual)) || // Allow implicit conversion from string to pointer
        (is_signed_integer(expected) && is_signed_integer(actual)) || // Allow implicit conversion between signed integers
        (is_unsigned_integer(expected) && is_unsigned_integer(actual)) || // Allow implicit conversion between unsigned integers
        (is_float(expected) && is_float(actual)) || // Allow implicit conversion between floats
        (is_integer(expected) && is_float(actual)); // Allow implicit conversion from integer to float

    // printf("Type compatibility result: %s\n", valid ? "true" : "false");

    return valid;
}

bool convert_to_bool(Value* value) {
    if (value == NULL) {
        return false;
    }
    switch (value->type) {
        case TYPE_i8: return value->data.i8Value != 0;
        case TYPE_i16: return value->data.i16Value != 0;
        case TYPE_i32: return value->data.i32Value != 0;
        case TYPE_i64: return value->data.i64Value != 0;
        case TYPE_u8: return value->data.u8Value != 0;
        case TYPE_u16: return value->data.u16Value != 0;
        case TYPE_u32: return value->data.u32Value != 0;
        case TYPE_u64: return value->data.u64Value != 0;
        case TYPE_f32: return value->data.f32Value != 0.0f;
        case TYPE_f64: return value->data.f64Value != 0.0;
        case TYPE_ptr: return value->data.ptrValue != NULL;
        case TYPE_list: return value->data.listValue != NULL && value->data.listValue->count > 0;
        case TYPE_invokable: return true; // Invokable values are considered true
        case TYPE_id: return value->data.idValue != NULL && value->data.idValue[0] != '\0';
        default:
            fprintf(stderr, "Error: Cannot convert %s to         case\n", value_type_to_string[value->type]);
            error(ErrorType_TypeMismatch);
            return false; // This line will never be reached due to error handling
    }
}

i8 convert_to_i8(Value* value) {
    switch (value->type) {
        case TYPE_i8: return value->data.i8Value;
        case TYPE_i16: return (i8)value->data.i16Value;
        case TYPE_i32: return (i8)value->data.i32Value;
        case TYPE_i64: return (i8)value->data.i64Value;
        case TYPE_u8: return (i8)value->data.u8Value;
        case TYPE_u16: return (i8)value->data.u16Value;
        case TYPE_u32: return (i8)value->data.u32Value;
        case TYPE_u64: return (i8)value->data.u64Value;
        case TYPE_f32: return (i8)value->data.f32Value;
        case TYPE_f64: return (i8)value->data.f64Value;
        default:
            fprintf(stderr, "Error: Cannot convert %s to i8\n", value_type_to_string[value->type]);
            error(ErrorType_TypeMismatch);
            return 0; // This line will never be reached due to error handling
    }
}

u8 convert_to_u8(Value* value) {
    switch (value->type) {
        case TYPE_i8: return (u8)value->data.i8Value;
        case TYPE_i16: return (u8)value->data.i16Value;
        case TYPE_i32: return (u8)value->data.i32Value;
        case TYPE_i64: return (u8)value->data.i64Value;
        case TYPE_u8: return value->data.u8Value;
        case TYPE_u16: return (u8)value->data.u16Value;
        case TYPE_u32: return (u8)value->data.u32Value;
        case TYPE_u64: return (u8)value->data.u64Value;
        case TYPE_f32: return (u8)value->data.f32Value;
        case TYPE_f64: return (u8)value->data.f64Value;
        default:
            fprintf(stderr, "Error: Cannot convert %s to u8\n", value_type_to_string[value->type]);
            error(ErrorType_TypeMismatch);
            return 0; // This line will never be reached due to error handling
    }
}

i16 convert_to_i16(Value* value) {
    switch (value->type) {
        case TYPE_i8: return (i16)value->data.i8Value;
        case TYPE_i16: return value->data.i16Value;
        case TYPE_i32: return (i16)value->data.i32Value;
        case TYPE_i64: return (i16)value->data.i64Value;
        case TYPE_u8: return (i16)value->data.u8Value;
        case TYPE_u16: return (i16)value->data.u16Value;
        case TYPE_u32: return (i16)value->data.u32Value;
        case TYPE_u64: return (i16)value->data.u64Value;
        case TYPE_f32: return (i16)value->data.f32Value;
        case TYPE_f64: return (i16)value->data.f64Value;
        default:
            fprintf(stderr, "Error: Cannot convert %s to i16\n", value_type_to_string[value->type]);
            error(ErrorType_TypeMismatch);
            return 0; // This line will never be reached due to error handling
    }
}

u16 convert_to_u16(Value* value) {
    switch (value->type) {
        case TYPE_i8: return (u16)value->data.i8Value;
        case TYPE_i16: return (u16)value->data.i16Value;
        case TYPE_i32: return (u16)value->data.i32Value;
        case TYPE_i64: return (u16)value->data.i64Value;
        case TYPE_u8: return (u16)value->data.u8Value;
        case TYPE_u16: return value->data.u16Value;
        case TYPE_u32: return (u16)value->data.u32Value;
        case TYPE_u64: return (u16)value->data.u64Value;
        case TYPE_f32: return (u16)value->data.f32Value;
        case TYPE_f64: return (u16)value->data.f64Value;
        default:
            fprintf(stderr, "Error: Cannot convert %s to u16\n", value_type_to_string[value->type]);
            error(ErrorType_TypeMismatch);
            return 0; // This line will never be reached due to error handling
    }
}

i32 convert_to_i32(Value* value) {
    switch (value->type) {
        case TYPE_i8: return (i32)value->data.i8Value;
        case TYPE_i16: return (i32)value->data.i16Value;
        case TYPE_i32: return value->data.i32Value;
        case TYPE_i64: return (i32)value->data.i64Value;
        case TYPE_u8: return (i32)value->data.u8Value;
        case TYPE_u16: return (i32)value->data.u16Value;
        case TYPE_u32: return (i32)value->data.u32Value;
        case TYPE_u64: return (i32)value->data.u64Value;
        case TYPE_f32: return (i32)value->data.f32Value;
        case TYPE_f64: return (i32)value->data.f64Value;
        default:
            fprintf(stderr, "Error: Cannot convert %s to i32\n", value_type_to_string[value->type]);
            error(ErrorType_TypeMismatch);
            return 0; // This line will never be reached due to error handling
    }
}

u32 convert_to_u32(Value* value) {
    switch (value->type) {
        case TYPE_i8: return (u32)value->data.i8Value;
        case TYPE_i16: return (u32)value->data.i16Value;
        case TYPE_i32: return (u32)value->data.i32Value;
        case TYPE_i64: return (u32)value->data.i64Value;
        case TYPE_u8: return (u32)value->data.u8Value;
        case TYPE_u16: return (u32)value->data.u16Value;
        case TYPE_u32: return value->data.u32Value;
        case TYPE_u64: return (u32)value->data.u64Value;
        case TYPE_f32: return (u32)value->data.f32Value;
        case TYPE_f64: return (u32)value->data.f64Value;
        default:
            fprintf(stderr, "Error: Cannot convert %s to u32\n", value_type_to_string[value->type]);
            error(ErrorType_TypeMismatch);
            return 0; // This line will never be reached due to error handling
    }
}

i64 convert_to_i64(Value* value) {
    switch (value->type) {
        case TYPE_i8: return (i64)value->data.i8Value;
        case TYPE_i16: return (i64)value->data.i16Value;
        case TYPE_i32: return (i64)value->data.i32Value;
        case TYPE_i64: return value->data.i64Value;
        case TYPE_u8: return (i64)value->data.u8Value;
        case TYPE_u16: return (i64)value->data.u16Value;
        case TYPE_u32: return (i64)value->data.u32Value;
        case TYPE_u64: return (i64)value->data.u64Value;
        case TYPE_f32: return (i64)value->data.f32Value;
        case TYPE_f64: return (i64)value->data.f64Value;
        case TYPE_ptr: return (i64)(intptr_t)value->data.ptrValue; // Convert pointer to i64
        default:
            fprintf(stderr, "Error: Cannot convert %s to i64\n", value_type_to_string[value->type]);
            error(ErrorType_TypeMismatch);
            return 0; // This line will never be reached due to error handling
    }
}

u64 convert_to_u64(Value* value) {
    switch (value->type) {
        case TYPE_i8: return (u64)value->data.i8Value;
        case TYPE_i16: return (u64)value->data.i16Value;
        case TYPE_i32: return (u64)value->data.i32Value;
        case TYPE_i64: return (u64)value->data.i64Value;
        case TYPE_u8: return (u64)value->data.u8Value;
        case TYPE_u16: return (u64)value->data.u16Value;
        case TYPE_u32: return (u64)value->data.u32Value;
        case TYPE_u64: return value->data.u64Value;
        case TYPE_f32: return (u64)value->data.f32Value;
        case TYPE_f64: return (u64)value->data.f64Value;
        case TYPE_ptr: return (u64)(uintptr_t)value->data.ptrValue; // Convert pointer to u64
        default:
            fprintf(stderr, "Error: Cannot convert %s to u64\n", value_type_to_string[value->type]);
            error(ErrorType_TypeMismatch);
            return 0; // This line will never be reached due to error handling
    }
}

f32 convert_to_f32(Value* value) {
    switch (value->type) {
        case TYPE_i8: return (f32)value->data.i8Value;
        case TYPE_i16: return (f32)value->data.i16Value;
        case TYPE_i32: return (f32)value->data.i32Value;
        case TYPE_i64: return (f32)value->data.i64Value;
        case TYPE_u8: return (f32)value->data.u8Value;
        case TYPE_u16: return (f32)value->data.u16Value;
        case TYPE_u32: return (f32)value->data.u32Value;
        case TYPE_u64: return (f32)value->data.u64Value;
        case TYPE_f32: return value->data.f32Value;
        case TYPE_f64: return (f32)value->data.f64Value;
        default:
            fprintf(stderr, "Error: Cannot convert %s to f32\n", value_type_to_string[value->type]);
            error(ErrorType_TypeMismatch);
            return 0.0f; // This line will never be reached due to error handling
    }
}

f64 convert_to_f64(Value* value) {
    switch (value->type) {
        case TYPE_i8: return (f64)value->data.i8Value;
        case TYPE_i16: return (f64)value->data.i16Value;
        case TYPE_i32: return (f64)value->data.i32Value;
        case TYPE_i64: return (f64)value->data.i64Value;
        case TYPE_u8: return (f64)value->data.u8Value;
        case TYPE_u16: return (f64)value->data.u16Value;
        case TYPE_u32: return (f64)value->data.u32Value;
        case TYPE_u64: return (f64)value->data.u64Value;
        case TYPE_f32: return (f64)value->data.f32Value;
        case TYPE_f64: return value->data.f64Value;
        default:
            fprintf(stderr, "Error: Cannot convert %s to f64\n", value_type_to_string[value->type]);
            error(ErrorType_TypeMismatch);
            return 0.0; // This line will never be reached due to error handling
    }
}

Value* convert_to(Value* from, enum ValueType toType) {
    if (from == NULL) {
        error(ErrorType_InvalidArgument);
    }

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = toType;

    switch (toType) {
        case TYPE_i8:  result->data.i8Value  = convert_to_i8(from);  break;
        case TYPE_i16: result->data.i16Value = convert_to_i16(from); break;
        case TYPE_i32: result->data.i32Value = convert_to_i32(from); break;
        case TYPE_i64: result->data.i64Value = convert_to_i64(from); break;
        case TYPE_u8:  result->data.u8Value  = convert_to_u8(from);  break;
        case TYPE_u16: result->data.u16Value = convert_to_u16(from); break;
        case TYPE_u32: result->data.u32Value = convert_to_u32(from); break;
        case TYPE_u64: result->data.u64Value = convert_to_u64(from); break;
        case TYPE_f32: result->data.f32Value = convert_to_f32(from); break;
        case TYPE_f64: result->data.f64Value = convert_to_f64(from); break;
        default:
            free_value(result);
            error(ErrorType_TypeMismatch);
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
    assert(0 && "Unsupported type combination for smallest_common_type");
    return TYPE_i8; // Fallback
}

#define create(_type) Value *create_##_type##_value(_type value) { \
    Value *val = (Value *)malloc(sizeof(Value)); \
    val->type = TYPE_##_type; \
    val->data._type##Value = value; \
    return val; \
}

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

Value* math_add(Value* a, Value* b) {
    if (!is_numeric(a->type) || !is_numeric(b->type)) {
        fprintf(stderr, "Error: Cannot add non-numeric types: %s and %s\n", value_type_to_string[a->type], value_type_to_string[b->type]);
        error(ErrorType_TypeMismatch); // Ensure both values are numeric
    }

    enum ValueType commonType = smallest_common_type(a->type, b->type);
    Value* result = (Value*) malloc(sizeof(Value));
    result->type = commonType;

    switch (commonType) {
        case TYPE_i8:  result->data.i8Value  = convert_to_i8(a)  + convert_to_i8(b);  break;
        case TYPE_i16: result->data.i16Value = convert_to_i16(a) + convert_to_i16(b); break;
        case TYPE_i32: result->data.i32Value = convert_to_i32(a) + convert_to_i32(b); break;
        case TYPE_i64: result->data.i64Value = convert_to_i64(a) + convert_to_i64(b); break;
        case TYPE_u8:  result->data.u8Value  = convert_to_u8(a)  + convert_to_u8(b);  break;
        case TYPE_u16: result->data.u16Value = convert_to_u16(a) + convert_to_u16(b); break;
        case TYPE_u32: result->data.u32Value = convert_to_u32(a) + convert_to_u32(b); break;
        case TYPE_u64: result->data.u64Value = convert_to_u64(a) + convert_to_u64(b); break;
        case TYPE_f32: result->data.f32Value = convert_to_f32(a) + convert_to_f32(b); break;
        case TYPE_f64: result->data.f64Value = convert_to_f64(a) + convert_to_f64(b); break;
        default:
            free_value(result);
            error(ErrorType_TypeMismatch); // Unsupported type for addition
    }

    return result;
}

Value* math_sub(Value* a, Value* b) {
    if (!is_numeric(a->type) || !is_numeric(b->type)) {
        fprintf(stderr, "Error: Cannot subtract non-numeric types: %s and %s\n", value_type_to_string[a->type], value_type_to_string[b->type]);
        error(ErrorType_TypeMismatch); // Ensure both values are numeric
    }

    enum ValueType commonType = smallest_common_type(a->type, b->type);
    Value* result = (Value*) malloc(sizeof(Value));
    result->type = commonType;

    switch (commonType) {
        case TYPE_i8:  result->data.i8Value  = convert_to_i8(a)  - convert_to_i8(b);  break;
        case TYPE_i16: result->data.i16Value = convert_to_i16(a) - convert_to_i16(b); break;
        case TYPE_i32: result->data.i32Value = convert_to_i32(a) - convert_to_i32(b); break;
        case TYPE_i64: result->data.i64Value = convert_to_i64(a) - convert_to_i64(b); break;
        case TYPE_u8:  result->data.u8Value  = convert_to_u8(a)  - convert_to_u8(b);  break;
        case TYPE_u16: result->data.u16Value = convert_to_u16(a) - convert_to_u16(b); break;
        case TYPE_u32: result->data.u32Value = convert_to_u32(a) - convert_to_u32(b); break;
        case TYPE_u64: result->data.u64Value = convert_to_u64(a) - convert_to_u64(b); break;
        case TYPE_f32: result->data.f32Value = convert_to_f32(a) - convert_to_f32(b); break;
        case TYPE_f64: result->data.f64Value = convert_to_f64(a) - convert_to_f64(b); break;
        default:
            free_value(result);
            error(ErrorType_TypeMismatch); // Unsupported type for subtraction
    }

    return result;
}

Value* math_mul(Value* a, Value* b) {
    if (!is_numeric(a->type) || !is_numeric(b->type)) {
        fprintf(stderr, "Error: Cannot multiply non-numeric types: %s and %s\n", value_type_to_string[a->type], value_type_to_string[b->type]);
        error(ErrorType_TypeMismatch); // Ensure both values are numeric
    }

    enum ValueType commonType = smallest_common_type(a->type, b->type);
    Value* result = (Value*) malloc(sizeof(Value));
    result->type = commonType;

    switch (commonType) {
        case TYPE_i8:  result->data.i8Value  = convert_to_i8(a)  * convert_to_i8(b);  break;
        case TYPE_i16: result->data.i16Value = convert_to_i16(a) * convert_to_i16(b); break;
        case TYPE_i32: result->data.i32Value = convert_to_i32(a) * convert_to_i32(b); break;
        case TYPE_i64: result->data.i64Value = convert_to_i64(a) * convert_to_i64(b); break;
        case TYPE_u8:  result->data.u8Value  = convert_to_u8(a)  * convert_to_u8(b);  break;
        case TYPE_u16: result->data.u16Value = convert_to_u16(a) * convert_to_u16(b); break;
        case TYPE_u32: result->data.u32Value = convert_to_u32(a) * convert_to_u32(b); break;
        case TYPE_u64: result->data.u64Value = convert_to_u64(a) * convert_to_u64(b); break;
        case TYPE_f32: result->data.f32Value = convert_to_f32(a) * convert_to_f32(b); break;
        case TYPE_f64: result->data.f64Value = convert_to_f64(a) * convert_to_f64(b); break;
        default:
            free_value(result);
            error(ErrorType_TypeMismatch); // Unsupported type for multiplication
    }

    return result;
}

Value* math_div(Value* a, Value* b) {
    if (!is_numeric(a->type) || !is_numeric(b->type)) {
        fprintf(stderr, "Error: Cannot divide non-numeric types: %s and %s\n", value_type_to_string[a->type], value_type_to_string[b->type]);
        error(ErrorType_TypeMismatch); // Ensure both values are numeric
    }

    enum ValueType commonType = smallest_common_type(a->type, b->type);
    Value* result = (Value*) malloc(sizeof(Value));
    result->type = commonType;

    switch (commonType) {
        case TYPE_i8:  result->data.i8Value  = convert_to_i8(a)  / convert_to_i8(b);  break;
        case TYPE_i16: result->data.i16Value = convert_to_i16(a) / convert_to_i16(b); break;
        case TYPE_i32: result->data.i32Value = convert_to_i32(a) / convert_to_i32(b); break;
        case TYPE_i64: result->data.i64Value = convert_to_i64(a) / convert_to_i64(b); break;
        case TYPE_u8:  result->data.u8Value  = convert_to_u8(a)  / convert_to_u8(b);  break;
        case TYPE_u16: result->data.u16Value = convert_to_u16(a) / convert_to_u16(b); break;
        case TYPE_u32: result->data.u32Value = convert_to_u32(a) / convert_to_u32(b); break;
        case TYPE_u64: result->data.u64Value = convert_to_u64(a) / convert_to_u64(b); break;
        case TYPE_f32: result->data.f32Value = convert_to_f32(a) / convert_to_f32(b); break;
        case TYPE_f64: result->data.f64Value = convert_to_f64(a) / convert_to_f64(b); break;
        default:
            free_value(result);
            error(ErrorType_TypeMismatch); // Unsupported type for division
    }

    return result;
}

Value* math_mod(Value* a, Value* b) {
    if (!is_integer(a->type) || !is_integer(b->type)) {
        fprintf(stderr, "Error: Cannot perform modulus on non-integer types: %s and %s\n", value_type_to_string[a->type], value_type_to_string[b->type]);
        error(ErrorType_TypeMismatch); // Ensure both values are integers
    }

    enum ValueType commonType = smallest_common_type(a->type, b->type);
    Value* result = (Value*) malloc(sizeof(Value));
    result->type = commonType;

    switch (commonType) {
        case TYPE_i8:  result->data.i8Value  = convert_to_i8(a)  % convert_to_i8(b);  break;
        case TYPE_i16: result->data.i16Value = convert_to_i16(a) % convert_to_i16(b); break;
        case TYPE_i32: result->data.i32Value = convert_to_i32(a) % convert_to_i32(b); break;
        case TYPE_i64: result->data.i64Value = convert_to_i64(a) % convert_to_i64(b); break;
        case TYPE_u8:  result->data.u8Value  = convert_to_u8(a)  % convert_to_u8(b);  break;
        case TYPE_u16: result->data.u16Value = convert_to_u16(a) % convert_to_u16(b); break;
        case TYPE_u32: result->data.u32Value = convert_to_u32(a) % convert_to_u32(b); break;
        case TYPE_u64: result->data.u64Value = convert_to_u64(a) % convert_to_u64(b); break;
        case TYPE_f32: result->data.f32Value = fmodf(convert_to_f32(a), convert_to_f32(b)); break;
        case TYPE_f64: result->data.f64Value = fmod(convert_to_f64(a), convert_to_f64(b)); break;
        default:
            free_value(result);
            error(ErrorType_TypeMismatch); // Unsupported type for modulus
    }

    return result;
}

Value* math_neg(Value* a) {
    if (!is_numeric(a->type)) {
        error(ErrorType_TypeMismatch); // Ensure the value is numeric
    }

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = a->type;

    switch (a->type) {
        case TYPE_i8:  result->data.i8Value  = -convert_to_i8(a);  break;
        case TYPE_i16: result->data.i16Value = -convert_to_i16(a); break;
        case TYPE_i32: result->data.i32Value = -convert_to_i32(a); break;
        case TYPE_i64: result->data.i64Value = -convert_to_i64(a); break;
        case TYPE_u8:  result->data.u8Value  = (u8)(-convert_to_u8(a));  break;
        case TYPE_u16: result->data.u16Value = (u16)(-convert_to_u16(a)); break;
        case TYPE_u32: result->data.u32Value = (u32)(-convert_to_u32(a)); break;
        case TYPE_u64: result->data.u64Value = (u64)(-convert_to_u64(a)); break;
        case TYPE_f32: result->data.f32Value = -convert_to_f32(a); break;
        case TYPE_f64: result->data.f64Value = -convert_to_f64(a); break;
        default:
            free_value(result);
            error(ErrorType_TypeMismatch); // Unsupported type for negation
    }

    return result;
}

Value* math_abs(Value* a) {
    if (!is_numeric(a->type)) {
        error(ErrorType_TypeMismatch); // Ensure the value is numeric
    }

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = a->type;

    switch (a->type) {
        case TYPE_i8:  result->data.i8Value  = abs(convert_to_i8(a));  break;
        case TYPE_i16: result->data.i16Value = abs(convert_to_i16(a)); break;
        case TYPE_i32: result->data.i32Value = abs(convert_to_i32(a)); break;
        case TYPE_i64: result->data.i64Value = llabs(convert_to_i64(a)); break;
        case TYPE_u8:  result->data.u8Value  = convert_to_u8(a);  break; // Unsigned types are already non-negative
        case TYPE_u16: result->data.u16Value = convert_to_u16(a); break;
        case TYPE_u32: result->data.u32Value = convert_to_u32(a); break;
        case TYPE_u64: result->data.u64Value = convert_to_u64(a); break;
        case TYPE_f32: result->data.f32Value = fabsf(convert_to_f32(a)); break;
        case TYPE_f64: result->data.f64Value = fabs(convert_to_f64(a)); break;
        default:
            free_value(result);
            error(ErrorType_TypeMismatch); // Unsupported type for absolute value
    }

    return result;
}

Value* math_land(Value* a, Value* b) {
    if (!is_integer(a->type) || !is_integer(b->type)) {
        fprintf(stderr, "Error: Cannot perform bitwise AND on non-integer types: %s and %s\n", value_type_to_string[a->type], value_type_to_string[b->type]);
        error(ErrorType_TypeMismatch); // Ensure both values are integers
    }

    enum ValueType commonType = smallest_common_type(a->type, b->type);
    Value* result = (Value*) malloc(sizeof(Value));
    result->type = commonType;

    switch (commonType) {
        case TYPE_i8:  result->data.i8Value  = convert_to_i8(a)  & convert_to_i8(b);  break;
        case TYPE_i16: result->data.i16Value = convert_to_i16(a) & convert_to_i16(b); break;
        case TYPE_i32: result->data.i32Value = convert_to_i32(a) & convert_to_i32(b); break;
        case TYPE_i64: result->data.i64Value = convert_to_i64(a) & convert_to_i64(b); break;
        case TYPE_u8:  result->data.u8Value  = convert_to_u8(a)  & convert_to_u8(b);  break;
        case TYPE_u16: result->data.u16Value = convert_to_u16(a) & convert_to_u16(b); break;
        case TYPE_u32: result->data.u32Value = convert_to_u32(a) & convert_to_u32(b); break;
        case TYPE_u64: result->data.u64Value = convert_to_u64(a) & convert_to_u64(b); break;
        default:
            free_value(result);
            error(ErrorType_TypeMismatch); // Unsupported type for bitwise AND
    }
    return result;
}

Value* math_lor(Value* a, Value* b) {
    if (!is_integer(a->type) || !is_integer(b->type)) {
        fprintf(stderr, "Error: Cannot perform bitwise OR on non-integer types: %s and %s\n", value_type_to_string[a->type], value_type_to_string[b->type]);
        error(ErrorType_TypeMismatch); // Ensure both values are integers
    }

    enum ValueType commonType = smallest_common_type(a->type, b->type);
    Value* result = (Value*) malloc(sizeof(Value));
    result->type = commonType;

    switch (commonType) {
        case TYPE_i8:  result->data.i8Value  = convert_to_i8(a)  | convert_to_i8(b);  break;
        case TYPE_i16: result->data.i16Value = convert_to_i16(a) | convert_to_i16(b); break;
        case TYPE_i32: result->data.i32Value = convert_to_i32(a) | convert_to_i32(b); break;
        case TYPE_i64: result->data.i64Value = convert_to_i64(a) | convert_to_i64(b); break;
        case TYPE_u8:  result->data.u8Value  = convert_to_u8(a)  | convert_to_u8(b);  break;
        case TYPE_u16: result->data.u16Value = convert_to_u16(a) | convert_to_u16(b); break;
        case TYPE_u32: result->data.u32Value = convert_to_u32(a) | convert_to_u32(b); break;
        case TYPE_u64: result->data.u64Value = convert_to_u64(a) | convert_to_u64(b); break;
        default:
            free_value(result);
            error(ErrorType_TypeMismatch); // Unsupported type for bitwise OR
    }
    return result;
}

Value* math_lxor(Value* a, Value* b) {
    if (!is_integer(a->type) || !is_integer(b->type)) {
        fprintf(stderr, "Error: Cannot perform bitwise XOR on non-integer types: %s and %s\n", value_type_to_string[a->type], value_type_to_string[b->type]);
        error(ErrorType_TypeMismatch); // Ensure both values are integers
    }

    enum ValueType commonType = smallest_common_type(a->type, b->type);
    Value* result = (Value*) malloc(sizeof(Value));
    result->type = commonType;

    switch (commonType) {
        case TYPE_i8:  result->data.i8Value  = convert_to_i8(a)  ^ convert_to_i8(b);  break;
        case TYPE_i16: result->data.i16Value = convert_to_i16(a) ^ convert_to_i16(b); break;
        case TYPE_i32: result->data.i32Value = convert_to_i32(a) ^ convert_to_i32(b); break;
        case TYPE_i64: result->data.i64Value = convert_to_i64(a) ^ convert_to_i64(b); break;
        case TYPE_u8:  result->data.u8Value  = convert_to_u8(a)  ^ convert_to_u8(b);  break;
        case TYPE_u16: result->data.u16Value = convert_to_u16(a) ^ convert_to_u16(b); break;
        case TYPE_u32: result->data.u32Value = convert_to_u32(a) ^ convert_to_u32(b); break;
        case TYPE_u64: result->data.u64Value = convert_to_u64(a) ^ convert_to_u64(b); break;
        default:
            free_value(result);
            error(ErrorType_TypeMismatch); // Unsupported type for bitwise XOR
    }
    return result;
}

Value* math_lnot(Value* a) {
    if (!is_integer(a->type)) {
        fprintf(stderr, "Error: Cannot perform bitwise NOT on non-integer type: %s\n", value_type_to_string[a->type]);
        error(ErrorType_TypeMismatch); // Ensure the value is an integer
    }

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = a->type;

    switch (a->type) {
        case TYPE_i8:  result->data.i8Value  = ~convert_to_i8(a);  break;
        case TYPE_i16: result->data.i16Value = ~convert_to_i16(a); break;
        case TYPE_i32: result->data.i32Value = ~convert_to_i32(a); break;
        case TYPE_i64: result->data.i64Value = ~convert_to_i64(a); break;
        case TYPE_u8:  result->data.u8Value  = ~convert_to_u8(a);  break;
        case TYPE_u16: result->data.u16Value = ~convert_to_u16(a); break;
        case TYPE_u32: result->data.u32Value = ~convert_to_u32(a); break;
        case TYPE_u64: result->data.u64Value = ~convert_to_u64(a); break;
        default:
            free_value(result);
            error(ErrorType_TypeMismatch); // Unsupported type for bitwise NOT
    }
    return result;
}

Value* logic_eq(Value* a, Value* b) {
    if (a->type != b->type) {
        return create_i8_value(0); // Different types are not equal
    }

    switch (a->type) {
        case TYPE_i8:  return create_i8_value(convert_to_i8(a)  == convert_to_i8(b));
        case TYPE_i16: return create_i8_value(convert_to_i16(a) == convert_to_i16(b));
        case TYPE_i32: return create_i8_value(convert_to_i32(a) == convert_to_i32(b));
        case TYPE_i64: return create_i8_value(convert_to_i64(a) == convert_to_i64(b));
        case TYPE_u8:  return create_i8_value(convert_to_u8(a)  == convert_to_u8(b));
        case TYPE_u16: return create_i8_value(convert_to_u16(a) == convert_to_u16(b));
        case TYPE_u32: return create_i8_value(convert_to_u32(a) == convert_to_u32(b));
        case TYPE_u64: return create_i8_value(convert_to_u64(a) == convert_to_u64(b));
        case TYPE_f32: return create_i8_value(convert_to_f32(a) == convert_to_f32(b));
        case TYPE_f64: return create_i8_value(convert_to_f64(a) == convert_to_f64(b));
        case TYPE_ptr: return create_i8_value(a->data.ptrValue == b->data.ptrValue);
        case TYPE_invokable: return create_i8_value(a->data.invokableValue == b->data.invokableValue);
        case TYPE_list: return create_i8_value(a->data.listValue == b->data.listValue);
        case TYPE_id: return create_i8_value(strcmp(a->data.idValue, b->data.idValue) == 0);
        default:
            error(ErrorType_TypeMismatch); // Unsupported type for equality check
            return NULL; // This line will never be reached due to error handling
    }
}

Value* logic_ne(Value* a, Value* b) {
    Value* eqResult = logic_eq(a, b);
    Value* neResult = create_i8_value(!convert_to_i8(eqResult));
    return neResult;
}

Value* logic_lt(Value* a, Value* b) {
    if (!is_numeric(a->type) || !is_numeric(b->type)) {
        error(ErrorType_TypeMismatch); // Ensure both values are numeric
    }

    enum ValueType commonType = smallest_common_type(a->type, b->type);
    switch (commonType) {
        case TYPE_i8:  return create_i8_value(convert_to_i8(a)  < convert_to_i8(b));
        case TYPE_i16: return create_i8_value(convert_to_i16(a) < convert_to_i16(b));
        case TYPE_i32: return create_i8_value(convert_to_i32(a) < convert_to_i32(b));
        case TYPE_i64: return create_i8_value(convert_to_i64(a) < convert_to_i64(b));
        case TYPE_u8:  return create_i8_value(convert_to_u8(a)  < convert_to_u8(b));
        case TYPE_u16: return create_i8_value(convert_to_u16(a) < convert_to_u16(b));
        case TYPE_u32: return create_i8_value(convert_to_u32(a) < convert_to_u32(b));
        case TYPE_u64: return create_i8_value(convert_to_u64(a) < convert_to_u64(b));
        case TYPE_f32: return create_i8_value(convert_to_f32(a) < convert_to_f32(b));
        case TYPE_f64: return create_i8_value(convert_to_f64(a) < convert_to_f64(b));
        default:
            error(ErrorType_TypeMismatch); // Unsupported type for less-than comparison
            return NULL; // This line will never be reached due to error handling
    }
}

Value* logic_gt(Value* a, Value* b) {
    if (!is_numeric(a->type) || !is_numeric(b->type)) {
        error(ErrorType_TypeMismatch); // Ensure both values are numeric
    }

    enum ValueType commonType = smallest_common_type(a->type, b->type);
    switch (commonType) {
        case TYPE_i8:  return create_i8_value(convert_to_i8(a)  > convert_to_i8(b));
        case TYPE_i16: return create_i8_value(convert_to_i16(a) > convert_to_i16(b));
        case TYPE_i32: return create_i8_value(convert_to_i32(a) > convert_to_i32(b));
        case TYPE_i64: return create_i8_value(convert_to_i64(a) > convert_to_i64(b));
        case TYPE_u8:  return create_i8_value(convert_to_u8(a)  > convert_to_u8(b));
        case TYPE_u16: return create_i8_value(convert_to_u16(a) > convert_to_u16(b));
        case TYPE_u32: return create_i8_value(convert_to_u32(a) > convert_to_u32(b));
        case TYPE_u64: return create_i8_value(convert_to_u64(a) > convert_to_u64(b));
        case TYPE_f32: return create_i8_value(convert_to_f32(a) > convert_to_f32(b));
        case TYPE_f64: return create_i8_value(convert_to_f64(a) > convert_to_f64(b));
        default:
            error(ErrorType_TypeMismatch); // Unsupported type for greater-than comparison
            return NULL; // This line will never be reached due to error handling
    }
}

Value* logic_le(Value* a, Value* b) {
    Value* gtResult = logic_gt(a, b);
    Value* leResult = create_i8_value(!convert_to_i8(gtResult));
    return leResult;
}

Value* logic_ge(Value* a, Value* b) {
    Value* ltResult = logic_lt(a, b);
    Value* geResult = create_i8_value(!convert_to_i8(ltResult));
    return geResult;
}

Value* logic_and(State* state, Node* lhs, Node* rhs) {
    Value* a = evaluate_node(state, lhs, NULL, NULL);
    if (!is_integer(a->type)) {
        error(ErrorType_TypeMismatch); // Ensure the value is an integer (boolean)
    }
    if (convert_to_i8(a) == 0) {
        return a; // Short-circuit: if lhs is false, return false
    }
    Value* b = evaluate_node(state, rhs, NULL, NULL);
    if (!is_integer(b->type)) {
        error(ErrorType_TypeMismatch); // Ensure the value is an integer (boolean)
    }
    return b; // Return the result of rhs
}

Value* logic_or(State* state, Node* lhs, Node* rhs) {
    Value* a = evaluate_node(state, lhs, NULL, NULL);
    if (!is_integer(a->type)) {
        error(ErrorType_TypeMismatch); // Ensure the value is an integer (boolean)
    }
    if (convert_to_i8(a) != 0) {
        return a; // Short-circuit: if lhs is true, return true
    }
    Value* b = evaluate_node(state, rhs, NULL, NULL);
    if (!is_integer(b->type)) {
        error(ErrorType_TypeMismatch); // Ensure the value is an integer (boolean)
    }
    return b; // Return the result of rhs
}

Value* logic_not(Value* a) {
    if (!is_integer(a->type)) {
        error(ErrorType_TypeMismatch); // Ensure the value is an integer (boolean)
    }
    return create_i8_value(convert_to_i8(a) == 0);
}

static struct {
    const char* name;
    enum {
        OPERATE_ON_ONE_VALUE,
        OPERATE_ON_TWO_VALUES,
        OPERATE_ON_ONE_NODE,
        OPERATE_ON_TWO_NODES
    } operateOn;

    union {
        Value* (*oneValue)(Value*);
        Value* (*twoValues)(Value*, Value*);
        Value* (*oneNode)(State*, Node*);
        Value* (*twoNodes)(State*, Node*, Node*);
    } function;
} operators[] = {
    {"+", OPERATE_ON_TWO_VALUES, .function.twoValues = math_add},
    {"-", OPERATE_ON_TWO_VALUES, .function.twoValues = math_sub},
    {"*", OPERATE_ON_TWO_VALUES, .function.twoValues = math_mul},
    {"/", OPERATE_ON_TWO_VALUES, .function.twoValues = math_div},
    {"%", OPERATE_ON_TWO_VALUES, .function.twoValues = math_mod},
    {"neg", OPERATE_ON_ONE_VALUE, .function.oneValue = math_neg},
    {"abs", OPERATE_ON_ONE_VALUE, .function.oneValue = math_abs},

    {"&", OPERATE_ON_TWO_VALUES, .function.twoValues = math_land},
    {"|", OPERATE_ON_TWO_VALUES, .function.twoValues = math_lor},
    {"^", OPERATE_ON_TWO_VALUES, .function.twoValues = math_lxor},
    {"~", OPERATE_ON_ONE_VALUE, .function.oneValue = math_lnot},

    {"==", OPERATE_ON_TWO_VALUES, .function.twoValues = logic_eq},
    {"!=", OPERATE_ON_TWO_VALUES, .function.twoValues = logic_ne},
    {"<", OPERATE_ON_TWO_VALUES, .function.twoValues = logic_lt},
    {">", OPERATE_ON_TWO_VALUES, .function.twoValues = logic_gt},
    {"<=", OPERATE_ON_TWO_VALUES, .function.twoValues = logic_le},
    {">=", OPERATE_ON_TWO_VALUES, .function.twoValues = logic_ge},

    {"and", OPERATE_ON_TWO_NODES, .function.twoNodes = logic_and},
    {"or", OPERATE_ON_TWO_NODES, .function.twoNodes = logic_or},
    {"not", OPERATE_ON_ONE_VALUE, .function.oneValue = logic_not}
};

int get_operation(const char* operator) {
    for (size_t i = 0; i < sizeof(operators) / sizeof(operators[0]); ++i) {
        if (strcmp(operators[i].name, operator) == 0) {
            return i;
        }
    }
    return -1; // Operator not found
}

Value* evaluate_operation(int operator, State* state, Node* lhs, Node* rhs) {
    if (operator < 0 || operator >= (int)(sizeof(operators) / sizeof(operators[0]))) {
        error(ErrorType_UnknownOperator); // Invalid operator index
    }
    switch (operators[operator].operateOn) {
        case OPERATE_ON_ONE_VALUE: {
            Value* a = evaluate_node(state, lhs, NULL, NULL);
            Value* result = operators[operator].function.oneValue(a);
            return result;
        }
        case OPERATE_ON_TWO_VALUES: {
            Value* a = evaluate_node(state, lhs, NULL, NULL); 
            Value* b = evaluate_node(state, rhs, NULL, NULL);
            Value* result = operators[operator].function.twoValues(a, b);
            return result;
        }
        case OPERATE_ON_ONE_NODE:
            return operators[operator].function.oneNode(state, lhs);
        case OPERATE_ON_TWO_NODES:
            return operators[operator].function.twoNodes(state, lhs, rhs);
        default:
            assert(0 && "Unreachable");
    }
}
