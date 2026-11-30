#ifndef CLAW_EMIT_H
#define CLAW_EMIT_H

#include <stdio.h>

#include "claw-common.h"
#include "claw-parse.h"
#include "claw-type.h"

typedef struct Emitter Emitter;
typedef struct Scope Scope;
typedef struct Binding Binding;
typedef struct Type Type;

struct Scope {
    Scope* parent;
    struct {
        size_t count;
        size_t capacity;
        Binding* items;
    } bindings;
};

enum TypeType {
    T_unknown = TYPE_unknown,
    T_nil = TYPE_nil,
    T_i8 = TYPE_i8,
    T_i16 = TYPE_i16,
    T_i32 = TYPE_i32,
    T_i64 = TYPE_i64,
    T_u8 = TYPE_u8,
    T_u16 = TYPE_u16,
    T_u32 = TYPE_u32,
    T_u64 = TYPE_u64,
    T_f32 = TYPE_f32,
    T_f64 = TYPE_f64,
    T_ptr = TYPE_ptr,
    T_id = TYPE_id,
    T_dict = TYPE_dict,
    T_function,
    T_c_varargs
};

struct Type {
    enum TypeType type;
    size_t size;
    Type* returnType; // For function types
    size_t paramCount; // For function types
    Binding* params; // For function types
};

Type* parse_type(Emitter* emitter, NodeList nodes, size_t* outNumOfNodesToSkip);

struct Binding {
    char* name;
    Type* type;
};

struct Emitter {
    FILE* output;
    size_t indentLevel;
    NodeList nodes;
    Scope* currentScope;
    struct {
        size_t count;
        size_t capacity;
        char** items;
    } libraryPaths;
};

Emitter create_emitter(NodeList nodes, FILE* output);

void emit(Emitter* emitter);

Type* emit_node(Emitter* emitter, Node node);
Type* emit_symbol(Emitter* emitter, const char* symbol, Node* node);
Type* emit_expression(Emitter* emitter, NodeList expression);

#endif
