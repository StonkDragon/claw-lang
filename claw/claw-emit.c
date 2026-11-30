#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

#include "claw-emit.h"

#if __has_attribute(noreturn)
__attribute__((noreturn))
#endif
static inline void emitter_fail_with_message(Node* node, const char* format, ...) {
    va_list args;
    va_start(args, format);
    if (node == NULL) {
        fprintf(stderr, "Emitter error: ");
    } else {
        fprintf(stderr, "%s:%d:%d: ", node->location.fileName, node->location.line, node->location.column);
    }
    vfprintf(stderr, format, args);
    fprintf(stderr, "\n");
    va_end(args);
    exit(EXIT_FAILURE);
}

#define TYPE(_type) static Type type_##_type = { .type = T_##_type, .size = sizeof(_type) }

TYPE(i8);
TYPE(i16);
TYPE(i32);
TYPE(i64);
TYPE(u8);
TYPE(u16);
TYPE(u32);
TYPE(u64);
TYPE(f32);
TYPE(f64);
TYPE(ptr);
TYPE(id);
TYPE(dict);
static Type type_nil = { .type = T_nil, .size = 0 };
static Type type_c_varargs = { .type = T_c_varargs, .size = 0 };

Type* parse_primitive_type(Emitter* emitter, Node* node, const char* typeName) {
    if (strcmp(typeName, "i8") == 0) {
        return &type_i8;
    } else if (strcmp(typeName, "i16") == 0) {
        return &type_i16;
    } else if (strcmp(typeName, "i32") == 0) {
        return &type_i32;
    } else if (strcmp(typeName, "i64") == 0) {
        return &type_i64;
    } else if (strcmp(typeName, "u8") == 0) {
        return &type_u8;
    } else if (strcmp(typeName, "u16") == 0) {
        return &type_u16;
    } else if (strcmp(typeName, "u32") == 0) {
        return &type_u32;
    } else if (strcmp(typeName, "u64") == 0) {
        return &type_u64;
    } else if (strcmp(typeName, "f32") == 0) {
        return &type_f32;
    } else if (strcmp(typeName, "f64") == 0) {
        return &type_f64;
    } else if (strcmp(typeName, "ptr") == 0) {
        return &type_ptr;
    } else if (strcmp(typeName, "id") == 0) {
        return &type_id;
    } else if (strcmp(typeName, "dict") == 0) {
        return &type_dict;
    } else if (strcmp(typeName, "none") == 0) {
        return &type_nil; // Return the static nil type
    } else if (strcmp(typeName, "c-varargs") == 0) {
        return &type_c_varargs; // Return the static c_varargs type
    } else {
        emitter_fail_with_message(node, "Unknown type: %s", typeName);
    }
    return &type_nil;
}

void parse_function_args(Emitter* emitter, NodeList nodes, Binding** outParams, size_t* outParamCount) {
    if (nodes.count == 0) {
        return; // No parameters
    }
    if (nodes.count % 2 != 0) {
        emitter_fail_with_message(&nodes.items[0], "Function arguments must be in pairs of name and type");
    }
    if (outParams == NULL || outParamCount == NULL) {
        emitter_fail_with_message(&nodes.items[0], "Output parameters for function arguments cannot be NULL");
    }
    
    *outParams = NULL;
    *outParamCount = 0;

    *outParams = malloc(sizeof(Binding) * (nodes.count / 2));
    if (!*outParams) {
        emitter_fail_with_message(&nodes.items[0], "Memory allocation failed for function parameters");
    }

    for (size_t i = 0; i < nodes.count; i++) {
        Node nameNode = nodes.items[i];
        Node typeNode = nodes.items[i + 1];
        i++; // Skip the next node as it's the type

        if (nameNode.type != NODE_SYMBOL) {
            emitter_fail_with_message(&nameNode, "Function argument name must be a symbol");
        }

        Type* argType = parse_type(emitter, (NodeList){ .count = 1, .items = &typeNode }, NULL);
        Binding newBinding;
        newBinding.name = strdup(nameNode.value.symbolValue);
        newBinding.type = argType;

        (*outParams)[*outParamCount] = newBinding;
        (*outParamCount)++;
    }
}

Type* parse_function_type(Emitter* emitter, NodeList nodes, size_t* outNumOfNodesToSkip) {
    if (nodes.count == 0) {
        if (outNumOfNodesToSkip) {
            *outNumOfNodesToSkip = 0;
        }
        // no args and no return value, return a function type with no parameters and void return type
        Type* functionType = malloc(sizeof(Type));
        if (!functionType) {
            emitter_fail_with_message(NULL, "Memory allocation failed for function Type");
        }
        functionType->type = T_function;
        functionType->size = sizeof(void*); // Size of a function pointer
        functionType->returnType = &type_nil; // void return type
        functionType->paramCount = 0;
        functionType->params = NULL;
        return functionType;
    }
    Node firstNode = nodes.items[0];

    size_t numOfNodesToSkip = 0;

    Type* returnType = NULL;
    Binding* params = NULL;
    size_t paramCount = 0;
    if (firstNode.type == NODE_EXPRESSION) {
        numOfNodesToSkip++; // Skip the first node (the expression containing the parameters)
        parse_function_args(emitter, firstNode.value.expressionValue, &params, &paramCount);
        if (nodes.count > 1 && nodes.items[1].type == NODE_ID) {
            size_t tmpNumOfNodesToSkip = 0;
            returnType = parse_type(emitter, (NodeList){ .count = nodes.count - 1, .items = &nodes.items[1] }, &tmpNumOfNodesToSkip);
            numOfNodesToSkip += tmpNumOfNodesToSkip;
        } else {
            returnType = &type_nil; // Default to void if no return type is specified
        }
    } else if (firstNode.type == NODE_ID) {
        size_t tmpNumOfNodesToSkip = 0;
        returnType = parse_type(emitter, nodes, &tmpNumOfNodesToSkip);
        numOfNodesToSkip += tmpNumOfNodesToSkip;
    }

    Type* functionType = malloc(sizeof(Type));
    if (!functionType) {
        emitter_fail_with_message(&nodes.items[0], "Memory allocation failed for function Type");
    }
    functionType->type = T_function;
    functionType->size = sizeof(void*); // Size of a function pointer
    functionType->returnType = returnType;
    functionType->paramCount = paramCount;
    functionType->params = params;

    if (outNumOfNodesToSkip) {
        *outNumOfNodesToSkip = numOfNodesToSkip;
    }

    return functionType;
}

Type* parse_type(Emitter* emitter, NodeList nodes, size_t* outNumOfNodesToSkip) {
    if (nodes.count == 0) {
        emitter_fail_with_message(NULL, "Empty type expression");
    }

    Node firstNode = nodes.items[0];
    
    switch (firstNode.type) {
        case NODE_ID: {
            if (outNumOfNodesToSkip) {
                *outNumOfNodesToSkip = 1;
            }
            return parse_primitive_type(emitter, &firstNode, firstNode.value.idValue);
        }
        case NODE_EXPRESSION: return parse_function_type(emitter, nodes, outNumOfNodesToSkip);
        default: emitter_fail_with_message(&firstNode, "Invalid type expression: expected ID or expression, got node type %d", firstNode.type);
    }

    return parse_primitive_type(emitter, &firstNode, firstNode.value.symbolValue);
}

const char* to_c_type_string(Type* type) {
    switch (type->type) {
        case T_nil: return "void";
        case T_i8: return "int8_t";
        case T_i16: return "int16_t";
        case T_i32: return "int32_t";
        case T_i64: return "int64_t";
        case T_u8: return "uint8_t";
        case T_u16: return "uint16_t";
        case T_u32: return "uint32_t";
        case T_u64: return "uint64_t";
        case T_f32: return "float";
        case T_f64: return "double";
        case T_ptr: return "void*";
        case T_id: return "int64_t";
        case T_dict: return "Dict";
        case T_function: {
            struct {
                size_t count;
                size_t capacity;
                char* items;
            } typeString = {0};

            const char* returnTypeStr = to_c_type_string(type->returnType);
            size_t returnTypeLen = strlen(returnTypeStr);
            for (size_t i = 0; i < returnTypeLen; i++) {
                da_append(&typeString, returnTypeStr[i]);
            }
            da_append(&typeString, ' ');
            da_append(&typeString, '(');
            da_append(&typeString, '*');
            da_append(&typeString, ')');
            da_append(&typeString, '(');
            if (type->paramCount > 0) {
                for (size_t i = 0; i < type->paramCount; i++) {
                    const char* paramTypeStr = to_c_type_string(type->params[i].type);
                    size_t paramTypeLen = strlen(paramTypeStr);
                    for (size_t j = 0; j < paramTypeLen; j++) {
                        da_append(&typeString, paramTypeStr[j]);
                    }
                    if (i < type->paramCount - 1) {
                        da_append(&typeString, ',');
                        da_append(&typeString, ' ');
                    }
                }
            } else {
                da_append(&typeString, 'v');
                da_append(&typeString, 'o');
                da_append(&typeString, 'i');
                da_append(&typeString, 'd');
            }
            da_append(&typeString, ')');
            da_append(&typeString, '\0');
            return typeString.items;
        }
        case T_c_varargs: return "...";
        default: return "unknown_type";
    }
}

void emitter_create_scope(Emitter* emitter) {
    Scope* newScope = malloc(sizeof(Scope));
    if (!newScope) {
        emitter_fail_with_message(NULL, "Failed to create scope");
    }
    newScope->parent = emitter->currentScope;
    newScope->bindings.count = 0;
    newScope->bindings.capacity = 0;
    newScope->bindings.items = NULL;
    emitter->currentScope = newScope;
}

Emitter create_emitter(NodeList nodes, FILE* output) {
    Emitter emitter = {0};
    emitter.output = output;
    emitter.indentLevel = 0;
    emitter.nodes = nodes;
    emitter_create_scope(&emitter);

    return emitter;
}

void emitter_increase_indent(Emitter* emitter) {
    emitter->indentLevel++;
}

void emitter_decrease_indent(Emitter* emitter) {
    if (emitter->indentLevel > 0) {
        emitter->indentLevel--;
    } else {
        emitter_fail_with_message(NULL, "Indent level cannot be negative");
    }
}

void emitter_print_indent(Emitter* emitter) {
    for (size_t i = 0; i < emitter->indentLevel; i++) {
        fprintf(emitter->output, "    "); // 4 spaces per indent level
    }
}

void emitter_destroy_scope(Emitter* emitter) {
    if (emitter->currentScope) {
        Scope* oldScope = emitter->currentScope;
        emitter->currentScope = oldScope->parent;
        free(oldScope->bindings.items);
        free(oldScope);
    } else {
        emitter_fail_with_message(NULL, "No scope to destroy");
    }
}

Binding* emitter_get_binding_ptr(Emitter* emitter, const char* name) {
    Scope* scope = emitter->currentScope;
    while (scope) {
        for (size_t i = 0; i < scope->bindings.count; i++) {
            if (strcmp(scope->bindings.items[i].name, name) == 0) {
                return &scope->bindings.items[i];
            }
        }
        scope = scope->parent;
    }
    return NULL; // Return NULL if binding not found
}

Binding emitter_get_binding(Emitter* emitter, const char* name, Node* node) {
    Binding* bindingPtr = emitter_get_binding_ptr(emitter, name);
    if (bindingPtr) {
        return *bindingPtr;
    }
    emitter_fail_with_message(node, "Binding not found: %s", name);
}

void emitter_add_binding(Emitter* emitter, const char* name, Type* type) {
    if (!emitter->currentScope) {
        emitter_fail_with_message(NULL, "No current scope to add binding");
    }

    Scope* scope = emitter->currentScope;
    Binding newBinding;
    newBinding.name = strdup(name);
    newBinding.type = type;
    da_append(&scope->bindings, newBinding);
}

Type* emit_symbol(Emitter* emitter, const char* symbol, Node* node) {
    Binding binding = emitter_get_binding(emitter, symbol, node);
    fprintf(emitter->output, "(make_value(T_%s, get_binding(%lld, %s)))", value_type_to_string[binding.type->type], hash64(symbol), symbol);
    return binding.type;
}

Type* emit_call(Emitter* emitter, NodeList expression) {
    fprintf(emitter->output, "(cast(");
    Type* firstType = emit_node(emitter, expression.items[0]);
    if (firstType->type != T_function) {
        emitter_fail_with_message(&expression.items[0], "First node in expression must be a function, got type: %s", value_type_to_string[firstType->type]);
    }
    fprintf(emitter->output, ", %s)", to_c_type_string(firstType));

    for (size_t i = 1; i < expression.count; i++) {
        emit_node(emitter, expression.items[i]);
        if (i < expression.count - 1) {
            fprintf(emitter->output, " ");
        }
    }
    fprintf(emitter->output, ")");

    return firstType->returnType;
}

Type* emit_builtin_import(Emitter* emitter, NodeList expression) {
    if (expression.count != 2) {
        emitter_fail_with_message(&expression.items[0], "import expects exactly one argument");
    }
    Node argNode = expression.items[1];
    if (argNode.type != NODE_STRING) {
        emitter_fail_with_message(&argNode, "import argument must be a string");
    }
    
    static struct {
        size_t count;
        size_t capacity;
        char** items;
    } importedModules = {0}; // Keep track of imported modules to avoid re-importing

    char* modulePath = NULL;
    char* moduleName = argNode.value.strValue;
    for (size_t i = 0; i < emitter->libraryPaths.count; ++i) {
        const char *libPath = emitter->libraryPaths.items[i];
        size_t pathLength = strlen(libPath) + strlen(moduleName) + 7;
        char *tempPath = (char *)malloc(pathLength);
        snprintf(tempPath, pathLength, "%s/%s.claw", libPath, moduleName);

        FILE *file = fopen(tempPath, "r");
        if (file) {
            fclose(file);
            modulePath = tempPath;
            break;
        }
        free(tempPath);
    }

    if (!modulePath) {
        emitter_fail_with_message(&argNode, "Module not found: %s", moduleName);
    }

    for (size_t i = 0; i < importedModules.count; ++i) {
        if (strcmp(importedModules.items[i], moduleName) == 0) {
            return &type_nil; // Module already imported, return nil
        }
    }

    da_append(&importedModules, moduleName); // Mark the module as imported

    Tokenizer tokenizer = create_tokenizer(modulePath);
    TokenList tokens = tokenize(&tokenizer);
    Parser parser = create_parser(tokens);
    NodeList nodes = parse(&parser);
    Emitter moduleEmitter = create_emitter(nodes, emitter->output);
    moduleEmitter.libraryPaths = emitter->libraryPaths; // Inherit library paths
    moduleEmitter.currentScope = emitter->currentScope; // Inherit current scope
    moduleEmitter.indentLevel = emitter->indentLevel; // Inherit indent level
    emit(&moduleEmitter); // Evaluate the imported module

    free(modulePath); // Free the module path after evaluation
    return &type_nil;
}

Type* emit_function(Emitter* emitter, NodeList expression, const char* functionName, size_t* numOfNodesToSkip) {
    if (expression.count < 2) {
        emitter_fail_with_message(&expression.items[0], "%s expects at least a function name", functionName);
    }

    size_t nodesToSkip = 0; // Default to skipping the first two nodes (function name and args)

    Node nameNode = expression.items[1];

    Type* functionType = parse_function_type(emitter, (NodeList){ .count = expression.count - 2, .items = &expression.items[2] }, &nodesToSkip);
    nodesToSkip += 2; // Skip the defun symbol and the function name

    if (nameNode.type != NODE_ID) {
        emitter_fail_with_message(&nameNode, "Function name must be an ID");
    }

    emitter_add_binding(emitter, nameNode.value.idValue, functionType);

    fprintf(emitter->output, "%s %s(", to_c_type_string(functionType->returnType), nameNode.value.idValue);
    for (size_t i = 0; i < functionType->paramCount; i++) {
        fprintf(emitter->output, "%s %s", to_c_type_string(functionType->params[i].type), functionType->params[i].name);
        if (i < functionType->paramCount - 1) {
            fprintf(emitter->output, ", ");
        }
    }
    if (functionType->paramCount == 0) {
        fprintf(emitter->output, "void");
    }
    fprintf(emitter->output, ")");

    if (numOfNodesToSkip) {
        *numOfNodesToSkip = nodesToSkip;
    }

    return functionType;
}

Type* emit_builtin_defun_foreign(Emitter* emitter, NodeList expression) {
    Type* functionType = emit_function(emitter, expression, "defun-foreign", NULL);
    fprintf(emitter->output, ";\n"); // Add a semicolon after the function declaration

    return functionType;
}

Type* emit_builtin_defun(Emitter* emitter, NodeList expression) {
    size_t numOfNodesToSkip = 0;
    Type* functionType = emit_function(emitter, expression, "defun", &numOfNodesToSkip);
    fprintf(emitter->output, " {\n");
    emitter_increase_indent(emitter);
    emitter_create_scope(emitter);
    for (size_t i = 0; i < functionType->paramCount; i++) {
        emitter_add_binding(emitter, functionType->params[i].name, functionType->params[i].type);
    }

    fprintf(emitter->output, "    // Function body for %s\n", expression.items[1].value.idValue);
    printf("Emitting function body for %s with %zu parameters\n", expression.items[1].value.idValue, functionType->paramCount);
    printf("skipping %zu nodes for function body\n", numOfNodesToSkip);
    Type* lastType = NULL;
    for (size_t i = numOfNodesToSkip; i < expression.count; i++) {
        if (functionType->returnType->type != T_nil && i == expression.count - 1) {
            fprintf(emitter->output, "return ");
        }
        lastType = emit_node(emitter, expression.items[i]);
        fprintf(emitter->output, ";\n");
    }
    emitter_destroy_scope(emitter);
    emitter_decrease_indent(emitter);
    fprintf(emitter->output, "}\n");

    if (functionType->returnType->type != T_nil && lastType && lastType->type != functionType->returnType->type) {
        emitter_fail_with_message(&expression.items[expression.count - 1], "Return type mismatch: expected %s, got %s", to_c_type_string(functionType->returnType), to_c_type_string(lastType));
    }

    return functionType;
}

Type* emit_builtin_set(Emitter* emitter, NodeList expression) {
    if (expression.count != 3) {
        emitter_fail_with_message(&expression.items[0], "set expects exactly two arguments");
    }
    Node nameNode = expression.items[1];
    Node valueNode = expression.items[2];

    if (nameNode.type != NODE_ID) {
        emitter_fail_with_message(&nameNode, "First argument to set must be an ID");
    }
    
    Binding* binding = emitter_get_binding_ptr(emitter, nameNode.value.symbolValue);
    
    if (!binding) {
        fprintf(emitter->output, "DECLARE(");
        Type* type = emit_node(emitter, valueNode);
        fprintf(emitter->output, ", %s)", to_c_type_string(type));
        emitter_add_binding(emitter, nameNode.value.symbolValue, type);
        return type;
    } else {
        fprintf(emitter->output, "SET(%lld, %s, ", hash64(nameNode.value.symbolValue), nameNode.value.symbolValue);
        Type* type = emit_node(emitter, valueNode);
        fprintf(emitter->output, ")");

        if (binding->type->type != type->type) {
            emitter_fail_with_message(&valueNode, "Type mismatch in set: expected %s, got %s", to_c_type_string(binding->type), to_c_type_string(type));
        }

        return binding->type;
    }
}

struct {
    const char* builtinFunctionName;
    Type* (*emitFunction)(Emitter*, NodeList);
} builtinFunctions[] = {
    {"import", emit_builtin_import},
    {"defun-foreign", emit_builtin_defun_foreign},
    {"defun", emit_builtin_defun},
    {"set", emit_builtin_set},
    {NULL, NULL} // Sentinel value to mark the end of the array
};

Type* emit_builtin_function(Emitter* emitter, NodeList expression) {
    Node firstNode = expression.items[0];
    if (firstNode.type != NODE_SYMBOL) {
        emitter_fail_with_message(&firstNode, "First node in expression must be a symbol for built-in function");
    }

    const char* functionName = firstNode.value.symbolValue;

    for (size_t i = 0; builtinFunctions[i].builtinFunctionName != NULL; i++) {
        if (strcmp(builtinFunctions[i].builtinFunctionName, functionName) == 0) {
            return builtinFunctions[i].emitFunction(emitter, expression);
        }
    }
    emitter_fail_with_message(&firstNode, "Unknown built-in function: %s", functionName);
    return &type_nil;
}

bool is_builtin_function(const char* functionName) {
    for (size_t i = 0; builtinFunctions[i].builtinFunctionName != NULL; i++) {
        if (strcmp(builtinFunctions[i].builtinFunctionName, functionName) == 0) {
            return true;
        }
    }
    return false;
}

Type* emit_expression(Emitter* emitter, NodeList expression) {
    if (expression.count == 0) {
        fprintf(emitter->output, "(NULL)"); // Empty expression
        return T_nil;
    }

    Node firstNode = expression.items[0];
    if (firstNode.type == NODE_SYMBOL) {
        if (is_builtin_function(firstNode.value.symbolValue)) {
            return emit_builtin_function(emitter, expression);
        }
    }

    return emit_call(emitter, expression);
}

Type* emit_node(Emitter* emitter, Node node) {
    switch (node.type) {
        case NODE_INTEGER:
            fprintf(emitter->output, "(make_value(T_i64, %lld))", (long long)node.value.intValue);
            break;
        case NODE_FLOAT:
            fprintf(emitter->output, "(make_value(T_f64, %f))", node.value.floatValue);
            break;
        case NODE_STRING:
            fprintf(emitter->output, "(make_value(T_ptr, \"%s\"))", node.value.strValue);
            break;
        case NODE_ID:
            fprintf(emitter->output, "(make_value(T_id, %lld))", hash64(node.value.idValue));
            break;
        case NODE_SYMBOL:
            return emit_symbol(emitter, node.value.symbolValue, &node);
            break;
        case NODE_EXPRESSION:
            return emit_expression(emitter, node.value.expressionValue);
            break;
        default:
            emitter_fail_with_message(&node, "Unknown node type: %d", node.type);
    }
    return NULL;
}

void emit(Emitter* emitter) {
    for (size_t i = 0; i < emitter->nodes.count; i++) {
        for (size_t j = 0; j < emitter->indentLevel; j++) {
            fprintf(emitter->output, "    "); // 4 spaces per indent level
        }
        emit_node(emitter, emitter->nodes.items[i]);
        fprintf(emitter->output, "\n");
    }
}
