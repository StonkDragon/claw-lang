#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stdint.h>
#include <assert.h>
#include <math.h>

#include <ffi.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include "claw.h"
#include "claw-tokenize.h"
#include "claw-type.h"

static const char* value_type_to_string[] = {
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
    [TYPE_list] = "list",
    [TYPE_string] = "string",
    [TYPE_id] = "id",
    [TYPE_invokable] = "invokable",
    [TYPE_nil] = "nil"
};

void enter_scope(State* state) {
    da_append(&state->scopes, state->values.count); // Add a new scope
}

void exit_scope(State* state) {
    if (state->scopes.count > 0) {
        size_t lastScopeIndex = state->scopes.items[state->scopes.count - 1];
        // Remove values added in the current scope
        state->values.count = lastScopeIndex;
    }
}

void free_value(Value* value) {
    if (value == NULL) return;

    switch (value->type) {
        case TYPE_string:
            if (value->data.stringValue != NULL) {
                free(value->data.stringValue);
                value->data.stringValue = NULL; // Avoid dangling pointer
            }
            break;
        case TYPE_list:
            if (value->data.listValue != NULL) {
                value->data.listValue->count = 0; // Reset count to avoid double free
                value->data.listValue->capacity = 0; // Reset count to avoid double free
                free(value->data.listValue->items);
                value->data.listValue->items = NULL; // Avoid dangling pointer
                free(value->data.listValue);
            }
            break;
        case TYPE_id:
            free(value->data.idValue);
            value->data.idValue = NULL; // Avoid dangling pointer
            break;
        case TYPE_invokable:
            // Free the invokable structure but not the function pointer
            if (value->data.invokableValue != NULL) {
                invokable inv = value->data.invokableValue;
                if (inv->extraArgument != NULL) {
                    free(inv->extraArgument); // Free the extra argument if allocated
                    inv->extraArgument = NULL; // Avoid dangling pointer
                }
                if (inv->funcData != NULL) {
                    // Free the function data structure
                    free(inv->funcData);
                    inv->funcData = NULL; // Avoid dangling pointer
                }
                free(inv);
                value->data.invokableValue = NULL; // Avoid dangling pointer
            }
            break;
        default:
            // For other types, no additional memory to free
            break;
    }
    free(value);
}

#pragma region Special Functions

static Value* defun(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    if (args == NULL) {
        error(ErrorType_InsufficientArguments);
    }

    Value* functionNameValue = evaluate_node(state, args, funcData, arg);
    if (functionNameValue == NULL || functionNameValue->type != TYPE_id) {
        error(ErrorType_InvalidArgument);
    }

    char* functionName = functionNameValue->data.idValue;
    Node* functionArgs = args->next;
    if (functionArgs == NULL || functionArgs->type != NODE_EXPRESSION) {
        error(ErrorType_InvalidArgument);
    }

    Node* functionBody = functionArgs->next;
    if (functionBody == NULL) {
        // function with no arguments
        functionBody = functionArgs; // The body is the next node after the arguments
        functionArgs = NULL; // No arguments
    }

    struct FunctionData *newFuncData = malloc(sizeof(struct FunctionData));
    newFuncData->args = functionArgs;
    newFuncData->body = (struct Node*) malloc(sizeof(struct Node));
    newFuncData->body->type = NODE_EXPRESSION;
    newFuncData->body->value.expressionValue = (struct Node*) malloc(sizeof(struct Node));
    newFuncData->body->value.expressionValue->type = NODE_SYMBOL;
    newFuncData->body->value.expressionValue->value.symbolValue = strdup("nil");
    newFuncData->body->value.expressionValue->next = functionBody; // Link the body to the new node

    // Create a new invokable value for the function
    Value* functionValue = create_invokable_value(create_invokable(evaluate_node, newFuncData, arg));

    exit_scope(state); // Exit the current scope to set the function in the outer scope
    set_value(state, functionName, functionValue); // Store the function in the state
    enter_scope(state); // Re-enter the scope after setting the function so we don't lose the current scope after 'defun' call

    return functionValue;
}

Value* make_list(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    struct {
        size_t count;
        size_t capacity;
        Value** items;
    } values = {0};
    while (args != NULL) {
        Value* val = evaluate_node(state, args, funcData, arg);
        da_append(&values, val);
        args = args->next;
    }
    Value* listValue = (Value*) malloc(sizeof(Value));
    listValue->type = TYPE_list;
    listValue->data.listValue = malloc(sizeof(*listValue->data.listValue));
    listValue->data.listValue->items = values.items;
    listValue->data.listValue->count = values.count;
    listValue->data.listValue->capacity = values.capacity;
    return listValue;
}

static Value* logic_if(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    if (args == NULL || args->next == NULL) {
        error(ErrorType_InsufficientArguments); // Need at least two arguments for if
    }

    Value* conditionVal = evaluate_node(state, args, funcData, arg);
    if (conditionVal == NULL || conditionVal->type != TYPE_i8) {
        error(ErrorType_InvalidArgument); // Invalid condition
    }

    Node* thenNode = args->next;
    Node* elseNode = thenNode->next;

    if (conditionVal->data.i8Value != 0) {
        return evaluate_node(state, thenNode, funcData, arg); // Evaluate the 'then' branch
    } else if (elseNode != NULL) {
        return evaluate_node(state, elseNode, funcData, arg); // Evaluate the 'else' branch
    }

    return NULL; // No 'else' branch and condition is false
}

static Value* logic_while(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    if (args == NULL || args->next == NULL) {
        error(ErrorType_InsufficientArguments); // Need at least two arguments for while
    }

    Node* conditionNode = args;
    Node* bodyNode = args->next;

    Value* lastResult = NULL;

    while (1) {
        Value* conditionVal = evaluate_node(state, conditionNode, funcData, arg);
        if (conditionVal == NULL || conditionVal->type != TYPE_i8) {
            error(ErrorType_InvalidArgument); // Invalid condition
        }

        if (conditionVal->data.i8Value == 0) {
            break; // Exit the loop if the condition is false
        }

        Node* bodyNodeCopy = bodyNode; // Create a copy of the body node to evaluate
        while (bodyNodeCopy != NULL) {
            lastResult = evaluate_node(state, bodyNodeCopy, funcData, arg); // Evaluate each node in the body
            bodyNodeCopy = bodyNodeCopy->next; // Move to the next node in the body
        }
    }

    return lastResult; // Return the result of the last evaluation of the body
}

static Value* logic_for(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    if (args == NULL || args->next == NULL || args->next->next == NULL || args->next->next->next == NULL || args->next->next->next->next == NULL) {
        error(ErrorType_InsufficientArguments); // Need at least four arguments for for
    }

    Node* variableNode = args;
    Node* initNode = args->next;
    Node* conditionNode = args->next->next;
    Node* incrementNode = args->next->next->next;
    Node* bodyNode = args->next->next->next->next;

    Value* variableVal = evaluate_node(state, variableNode, funcData, arg);
    if (variableVal == NULL || variableVal->type != TYPE_id) {
        error(ErrorType_InvalidArgument); // Invalid loop variable
    }

    Value* initVal = evaluate_node(state, initNode, funcData, arg);
    if (initVal == NULL) {
        error(ErrorType_InvalidArgument); // Invalid initialization value
    }

    enter_scope(state); // Enter a new scope for the loop variable
    set_value(state, variableVal->data.idValue, initVal); // Set the loop variable

    Value* lastResult = NULL;

    while (1) {
        Value* conditionVal = evaluate_node(state, conditionNode, funcData, arg);
        if (conditionVal == NULL || conditionVal->type != TYPE_i8) {
            exit_scope(state); // Exit the loop scope before returning
            error(ErrorType_InvalidArgument); // Invalid condition
        }

        if (conditionVal->data.i8Value == 0) {
            break; // Exit the loop if the condition is false
        }

        // Evaluate the body
        Node* bodyNodeCopy = bodyNode; // Create a copy of the body node to evaluate
        while (bodyNodeCopy != NULL) {
            lastResult = evaluate_node(state, bodyNodeCopy, funcData, arg); // Evaluate each node in the body
            bodyNodeCopy = bodyNodeCopy->next; // Move to the next node in the body
        }

        // Update the loop variable after incrementing
        Value* updatedVarVal = evaluate_node(state, incrementNode, funcData, arg);
        if (updatedVarVal == NULL) {
            exit_scope(state); // Exit the loop scope before returning
            error(ErrorType_InvalidArgument); // Invalid loop variable after increment
        }
        set_value(state, variableVal->data.idValue, updatedVarVal); // Update the loop variable
    }
    exit_scope(state); // Exit the loop scope
    return lastResult; // Return the result of the last evaluation of the body
}

static Value* lambda(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    if (args == NULL || args->next == NULL) {
        error(ErrorType_InsufficientArguments); // Need at least two arguments for lambda
    }

    Node* functionArgs = args;
    if (functionArgs == NULL || functionArgs->type != NODE_EXPRESSION) {
        error(ErrorType_InvalidArgument);
    }

    Node* functionBody = functionArgs->next;
    if (functionBody == NULL) {
        // function with no arguments
        functionBody = functionArgs; // The body is the next node after the arguments
        functionArgs = NULL; // No arguments
    }

    struct FunctionData *newFuncData = malloc(sizeof(struct FunctionData));
    newFuncData->args = functionArgs;
    newFuncData->body = functionBody;

    // Create a new invokable value for the function
    Value* functionValue = create_invokable_value(create_invokable(evaluate_node, newFuncData, NULL));

    return functionValue;
}

#pragma endregion

#define ensure_type(value, expectedType) _ensure_type(value, expectedType, __FILE__, __LINE__)
static Value* _ensure_type(Value* value, enum ValueType expectedType, const char* file, int line) {
    if (value == NULL) {
        fprintf(stderr, "%s:%d: Error: Value is NULL when expecting type %d\n", file, line, expectedType);
        error(ErrorType_InvalidArgument);
    }
    if (value->type != expectedType) {
        fprintf(stderr, "%s:%d: Error: Type mismatch. Expected type %d but got type %d\n", file, line, expectedType, value->type);
        error(ErrorType_TypeMismatch);
    }
    return value;
}

static Value* ensure_number(Value* value) {
    if (value == NULL) {
        error(ErrorType_InvalidArgument);
    }
    if (!is_numeric(value->type)) {
        error(ErrorType_TypeMismatch);
    }
    return value;
}

static Value* print_value(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* value = get_value(state, "value");
    if (value != NULL) {
        print_to(value, state->output);
        fprintf(state->output, "\n");
    }
    return value;
}

static Value* read_value(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* promptValue = ensure_type(get_value(state, "prompt"), TYPE_string);
    print_to(promptValue, stdout);
    printf(": ");
    fflush(stdout);

    struct {
        size_t count;
        size_t capacity;
        char* items;
    } inputBuffer = {0};

    int ch;
    while ((ch = getchar()) != EOF && ch != '\n') {
        da_append(&inputBuffer, (char)ch);
    }
    da_append(&inputBuffer, '\0');
    Value* value = create_string_value(inputBuffer.items);
    free(inputBuffer.items); // Free the temporary input buffer
    return value;
}

static Value* read_file_internal(const char* filename) {
    FILE* file = fopen(filename, "r");
    if (!file) {
        perror("Failed to open file");
        return NULL;
    }

    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    fseek(file, 0, SEEK_SET);

    char* buffer = (char*) malloc(length + 1);
    if (!buffer) {
        fclose(file);
        perror("Failed to allocate memory for file content");
        return NULL;
    }

    fread(buffer, 1, length, file);
    buffer[length] = '\0'; // Null-terminate the string

    fclose(file);

    Value* val = create_string_value(buffer);
    free(buffer); // Free the temporary buffer
    return val;
}

static Value* read_file(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* filenameValue = ensure_type(get_value(state, "filename"), TYPE_string);
    return read_file_internal(filenameValue->data.stringValue);
}

static Value* write_file(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* filenameValue = ensure_type(get_value(state, "filename"), TYPE_string);
    Value* contentValue = ensure_type(get_value(state, "content"), TYPE_string);

    FILE* file = fopen(filenameValue->data.stringValue, "w");
    if (!file) {
        perror("Failed to open file for writing");
        return NULL;
    }

    int ret = fprintf(file, "%s", contentValue->data.stringValue);
    fclose(file);
    return create_i32_value(ret); // Return the number of characters written
}

static Value* set_value_internal(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* nameValue = ensure_type(get_value(state, "name"), TYPE_id);
    Value* valueValue = get_value(state, "value");
    exit_scope(state); // Exit the current scope to set the value in the outer scope
    set_value(state, nameValue->data.idValue, valueValue);
    enter_scope(state); // Re-enter the scope after setting the value so we don't lose the current scope after 'set' call
    return valueValue;
}

static Value* get_value_internal(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* nameValue = ensure_type(get_value(state, "name"), TYPE_id);
    return get_value(state, nameValue->data.idValue);
}

static Value* eval(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* stringVal = ensure_type(get_value(state, "code"), TYPE_string);
    State* newState = create_state(); // Create a new state for evaluation
    newState->output = state->output; // Use the same output stream

    size_t start = state->scopes.count > 0 ? state->scopes.items[0] : 0;
    for (size_t i = start; i < state->values.count; ++i) {
        set_value(newState, state->values.items[i].name, state->values.items[i].value);
    }

    const char* input = stringVal->data.stringValue;
    Node* rootNode = tokenize(&input, input);
    
    Value* result = NULL;
    while (rootNode != NULL) {
        result = evaluate_node(newState, rootNode, funcData, arg);
        rootNode = rootNode->next; // Move to the next node
    }

    free_state(newState); // Free the temporary state
    return result; // Return the result of the evaluation
}

static Value* convert_to_string(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* val = get_value(state, "value");
    if (val == NULL) {
        error(ErrorType_NoValueProvided);
    }

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = TYPE_string;

    switch (val->type) {
        case TYPE_i8:
            result->data.stringValue = malloc(5);
            snprintf(result->data.stringValue, 5, "%d", val->data.i8Value);
            break;
        case TYPE_i16:
            result->data.stringValue = malloc(7);
            snprintf(result->data.stringValue, 7, "%d", val->data.i16Value);
            break;
        case TYPE_i32:
            result->data.stringValue = malloc(12);
            snprintf(result->data.stringValue, 12, "%d", val->data.i32Value);
            break;
        case TYPE_i64:
            result->data.stringValue = malloc(21);
            snprintf(result->data.stringValue, 21, "%ld", val->data.i64Value);
            break;
        case TYPE_u8:
            result->data.stringValue = malloc(4);
            snprintf(result->data.stringValue, 4, "%u", val->data.u8Value);
            break;
        case TYPE_u16:
            result->data.stringValue = malloc(6);
            snprintf(result->data.stringValue, 6, "%u", val->data.u16Value);
            break;
        case TYPE_u32:
            result->data.stringValue = malloc(12);
            snprintf(result->data.stringValue, 12, "%u", val->data.u32Value);
            break;
        case TYPE_u64:
            result->data.stringValue = malloc(21);
            snprintf(result->data.stringValue, 21, "%lu", val->data.u64Value);
            break;
        case TYPE_f32:
            result->data.stringValue = malloc(32);
            snprintf(result->data.stringValue, 32, "%f", val->data.f32Value);
            break;
        case TYPE_f64:
            result->data.stringValue = malloc(32);
            snprintf(result->data.stringValue, 32, "%f", val->data.f64Value);
            break;
        case TYPE_string:
            result->data.stringValue = strdup(val->data.stringValue);
            break;
        case TYPE_id:
            result->data.stringValue = strdup(val->data.idValue);
            break;
        case TYPE_ptr:
            result->data.stringValue = (string) val->data.ptrValue; // Assuming the pointer is a string
            break;
        case TYPE_list: {
            struct {
                size_t count;
                size_t capacity;
                char* items;
            } buffer = {0};
            da_append(&buffer, '(');
            for (size_t i = 0; i < val->data.listValue->count; ++i) {
                Value* item = val->data.listValue->items[i];
                char* localBuffer = NULL;
                size_t bufferSize = 0;
                FILE* tempStream = open_memstream(&localBuffer, &bufferSize);
                print_to(item, tempStream);
                fclose(tempStream);
                for (size_t j = 0; j < bufferSize; ++j) {
                    da_append(&buffer, localBuffer[j]);
                }
                if (i < val->data.listValue->count - 1) {
                    da_append(&buffer, ' ');
                }
                free(localBuffer);
            }
            da_append(&buffer, ')');
            result->data.stringValue = buffer.items;
            break;
        }
        default:
            free_value(result);
            fprintf(stderr, "Error: Cannot convert type %s to string\n", value_type_to_string[val->type]);
            error(ErrorType_TypeMismatch);
    }
    return result;
}

static Value* convert_to_id(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* val = get_value(state, "value");
    if (val == NULL) {
        error(ErrorType_NoValueProvided);
    }

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = TYPE_id;

    switch (val->type) {
        case TYPE_string:
            result->data.idValue = strdup(val->data.stringValue);
            break;
        case TYPE_id:
            result->data.idValue = strdup(val->data.idValue);
            break;
        default:
            free_value(result);
            error(ErrorType_TypeMismatch);
    }
    return result;
}

static Value* get_type_of(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* val = get_value(state, "value");
    if (val == NULL) {
        error(ErrorType_NoValueProvided);
    }

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = TYPE_id;

    switch (val->type) {
        case TYPE_i8:
            result->data.stringValue = strdup("i8");
            break;
        case TYPE_i16:
            result->data.stringValue = strdup("i16");
            break;
        case TYPE_i32:
            result->data.stringValue = strdup("i32");
            break;
        case TYPE_i64:
            result->data.stringValue = strdup("i64");
            break;
        case TYPE_u8:
            result->data.stringValue = strdup("u8");
            break;
        case TYPE_u16:
            result->data.stringValue = strdup("u16");
            break;
        case TYPE_u32:
            result->data.stringValue = strdup("u32");
            break;
        case TYPE_u64:
            result->data.stringValue = strdup("u64");
            break;
        case TYPE_f32:
            result->data.stringValue = strdup("f32");
            break;
        case TYPE_f64:
            result->data.stringValue = strdup("f64");
            break;
        case TYPE_ptr:
            result->data.stringValue = strdup("ptr");
            break;
        case TYPE_list:
            result->data.stringValue = strdup("list");
            break;
        case TYPE_string:
            result->data.stringValue = strdup("string");
            break;
        case TYPE_id:
            result->data.stringValue = strdup("id");
            break;
        case TYPE_invokable:
            result->data.stringValue = strdup("invokable");
            break;
        default:
            assert(0 && "Unknown type");
    }
    return result;
}

static Value* convert_to_ptr(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* val = get_value(state, "value");
    if (val == NULL) {
        error(ErrorType_NoValueProvided);
    }

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = TYPE_ptr;

    switch (val->type) {
        case TYPE_i8:
            result->data.ptrValue = (ptr)(intptr_t) val->data.i8Value;
            break;
        case TYPE_i16:
            result->data.ptrValue = (ptr)(intptr_t) val->data.i16Value;
            break;
        case TYPE_i32:
            result->data.ptrValue = (ptr)(intptr_t) val->data.i32Value;
            break;
        case TYPE_i64:
            result->data.ptrValue = (ptr)(intptr_t) val->data.i64Value;
            break;
        case TYPE_u8:
            result->data.ptrValue = (ptr)(uintptr_t) val->data.u8Value;
            break;
        case TYPE_u16:
            result->data.ptrValue = (ptr)(uintptr_t) val->data.u16Value;
            break;
        case TYPE_u32:
            result->data.ptrValue = (ptr)(uintptr_t) val->data.u32Value;
            break;
        case TYPE_u64:
            result->data.ptrValue = (ptr)(uintptr_t) val->data.u64Value;
            break;
        case TYPE_ptr:
            result->data.ptrValue = val->data.ptrValue;
            break;
        case TYPE_string:
            result->data.ptrValue = (ptr) val->data.stringValue;
            break;
        default:
            free_value(result);
            error(ErrorType_TypeMismatch);
    }
    return result;
}

static Value* exit_program(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* exitCodeValue = get_value(state, "exit_code");
    if (exitCodeValue == NULL) {
        error(ErrorType_NoValueProvided);
    }
    exit(convert_to_i32(exitCodeValue));
}

static Value* is_list_empty(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* listVal = ensure_type(get_value(state, "list"), TYPE_list);
    
    Value* result = (Value*) malloc(sizeof(Value));
    result->type = TYPE_i8; // Using i8 type to represent boolean (0 or 1)
    result->data.i8Value = (listVal->data.listValue == NULL || listVal->data.listValue->items == NULL || listVal->data.listValue->count == 0) ? 1 : 0; // Return 1 if the list is empty, otherwise return 0
    return result;
}

static Value* list_head(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* listVal = ensure_type(get_value(state, "list"), TYPE_list);
    if (listVal->data.listValue == NULL || listVal->data.listValue->items == NULL || listVal->data.listValue->count == 0) {
        error(ErrorType_InvalidArgument); // Cannot get head of an empty list
    }

    return listVal->data.listValue->items[0]; // Return the first item of the list
}

static Value* list_tail(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* listVal = ensure_type(get_value(state, "list"), TYPE_list);
    if (listVal->data.listValue == NULL || listVal->data.listValue->items == NULL || listVal->data.listValue->count == 0) {
        error(ErrorType_InvalidArgument); // Cannot get tail of an empty list
    }

    Value* tailList = (Value*) malloc(sizeof(Value));
    tailList->type = TYPE_list;
    tailList->data.listValue = create_list();
    tailList->data.listValue->count = listVal->data.listValue->count - 1;
    tailList->data.listValue->capacity = listVal->data.listValue->capacity - 1;
    tailList->data.listValue->items = (Value**) realloc(tailList->data.listValue->items, tailList->data.listValue->capacity * sizeof(Value*));
    
    for (size_t i = 1; i < listVal->data.listValue->count; ++i) {
        tailList->data.listValue->items[i - 1] = listVal->data.listValue->items[i]; // Copy items from index 1 to the end
    }

    return tailList; // Return the new list containing the tail
}

static Value* list_length(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* listVal = ensure_type(get_value(state, "list"), TYPE_list);

    if (listVal->data.listValue == NULL) {
        error(ErrorType_InvalidArgument); // Cannot get length of a NULL list
    }
    
    Value* result = (Value*) malloc(sizeof(Value));
    result->type = TYPE_i64; // Using i64 type to represent the length of the list
    result->data.i64Value = (i64) listVal->data.listValue->count; // Return the count of items in the list
    return result;
}

static Value* list_append(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* listVal = ensure_type(get_value(state, "list"), TYPE_list);
    Value* newItem = get_value(state, "item");

    if (listVal->data.listValue == NULL) {
        listVal->data.listValue = create_list(); // Create a new list if it doesn't exist
    }

    da_append(listVal->data.listValue, newItem); // Append the new item to the list
    return listVal; // Return the modified list
}

static Value* list_prepend(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* listVal = ensure_type(get_value(state, "list"), TYPE_list);
    Value* newItem = get_value(state, "item");

    if (listVal->data.listValue == NULL) {
        listVal->data.listValue = create_list(); // Create a new list if it doesn't exist
    }

    da_append(listVal->data.listValue, NULL); // Increase the size of the list by one
    // Shift existing items to the right to make space for the new item at the front
    memmove(&listVal->data.listValue->items[1], &listVal->data.listValue->items[0], (listVal->data.listValue->count - 1) * sizeof(Value*));
    listVal->data.listValue->items[0] = newItem; // Insert the new item at the front of the list

    return listVal; // Return the modified list
}

static Value* list_get(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* listVal = ensure_type(get_value(state, "list"), TYPE_list);
    Value* indexVal = ensure_number(get_value(state, "index"));

    u64 index = convert_to_u64(indexVal);

    if (index < 0 || index >= listVal->data.listValue->count) {
        error(ErrorType_InvalidArgument); // Index out of bounds
    }

    return listVal->data.listValue->items[index]; // Return the item at the specified index
}

static Value* list_set(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* listVal = ensure_type(get_value(state, "list"), TYPE_list);
    Value* indexVal = ensure_number(get_value(state, "index"));
    Value* newItem = get_value(state, "item");

    u64 index = convert_to_u64(indexVal);

    if (index < 0 || index >= listVal->data.listValue->count) {
        error(ErrorType_InvalidArgument); // Index out of bounds
    }

    listVal->data.listValue->items[index] = newItem; // Set the item at the specified index
    return listVal; // Return the modified list
}

static Value* is_list_function(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* val = get_value(state, "value");
    
    Value* result = (Value*) malloc(sizeof(Value));
    result->type = TYPE_i8; // Using INTEGER type to represent boolean (0 or 1)
    result->data.i8Value = (val != NULL && val->type == TYPE_list) ? 1 : 0; // Return 1 if the value is a list, otherwise return 0
    return result;
}

struct FunctionData* create_arguments(size_t num, ...) {
    Node* head = NULL;
    Node* current = NULL;

    va_list args;
    va_start(args, num);

    struct FunctionData* funcData = (struct FunctionData*) malloc(sizeof(struct FunctionData));
    if (!funcData) {
        va_end(args);
        return NULL; // Memory allocation failed
    }

    Node* exprNode = (Node*) malloc(sizeof(Node));
    if (!exprNode) {
        va_end(args);
        return NULL; // Memory allocation failed
    }
    funcData->args = exprNode;
    funcData->body = NULL; // Body does not need to be set here, as this function is only for creating argument lists

    exprNode->type = NODE_EXPRESSION;
    exprNode->next = NULL;

    for (size_t i = 0; i < num; ++i) {
        const char* name = va_arg(args, char*);
        Node* newNode = (Node*) malloc(sizeof(Node));
        newNode->type = NODE_SYMBOL;
        newNode->value.symbolValue = strdup(name);
        if (head == NULL) {
            head = newNode;
            exprNode->value.expressionValue = head;
        } else {
            current->next = newNode;
        }
        current = newNode;
    }
    exprNode->value.expressionValue = head;
    current->next = NULL;

    va_end(args);
    return funcData;
}

struct FunctionData* create_arguments_from_list(size_t count, Node** list) {
    struct FunctionData* funcData = (struct FunctionData*) malloc(sizeof(struct FunctionData));
    if (!funcData) {
        return NULL; // Memory allocation failed
    }

    Node* exprNode = (Node*) malloc(sizeof(Node));
    if (!exprNode) {
        free(funcData);
        return NULL; // Memory allocation failed
    }
    funcData->args = exprNode;
    funcData->body = NULL; // Body does not need to be set here, as this function is only for creating argument lists

    exprNode->type = NODE_EXPRESSION;
    exprNode->next = NULL;

    Node* current = NULL;
    for (size_t i = 0; i < count; ++i) {
        Node* newNode = (Node*) malloc(sizeof(Node));
        if (!newNode) {
            // Free previously allocated nodes and funcData
            Node* temp = exprNode->value.expressionValue;
            while (temp) {
                Node* toFree = temp;
                temp = temp->next;
                free_node(toFree);
            }
            free_node(exprNode);
            free(funcData);
            return NULL; // Memory allocation failed
        }
        newNode->type = NODE_SYMBOL;
        newNode->value.symbolValue = strdup(list[i]->value.symbolValue); // Copy the symbol name
        newNode->next = NULL;

        if (current == NULL) {
            exprNode->value.expressionValue = newNode;
        } else {
            current->next = newNode;
        }
        current = newNode;
    }

    return funcData;
}

static void* ffi_find_function(const char* name) {
    // returns a pointer to the function if found, otherwise NULL
#if defined(_WIN32) || defined(_WIN64)
    HMODULE handle = GetModuleHandle(NULL);
    if (!handle) {
        return NULL;
    }
    FARPROC funcPtr = GetProcAddress(handle, name);
    return (void*)funcPtr; // Return the function pointer
#else
    void* handle = dlopen(NULL, RTLD_LAZY);
    if (!handle) {
        return NULL;
    }
    void* funcPtr = dlsym(handle, name);
    if (!funcPtr) {
        dlclose(handle);
        return NULL;
    }
    return funcPtr; // Return the function pointer
#endif
}

void* load_library(const char* libName) {
#if defined(_WIN32) || defined(_WIN64)
    HMODULE libHandle = LoadLibraryA(libName);
    if (!libHandle) {
        error(ErrorType_InvalidArgument); // Failed to load library
    }
    return (void*)libHandle;
#else
    void* libHandle = dlopen(libName, RTLD_GLOBAL | RTLD_NOW);
    if (!libHandle) {
        error(ErrorType_InvalidArgument); // Failed to load library
    }
    return libHandle;
#endif
}

static Value* ffi_load_library(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* libNameValue = ensure_type(get_value(state, "library_name"), TYPE_string);
    const char* libName = libNameValue->data.stringValue;
    return create_ptr_value(load_library(libName)); // Return the library handle as an integer value
}

Value* ffi_convert_to_cstring(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* stringValue = ensure_type(get_value(state, "value"), TYPE_string);
    const char* cString = stringValue->data.stringValue;

    // Allocate memory for the C string and copy the contents
    char* cStringCopy = (char*) malloc(strlen(cString) + 1);
    if (cStringCopy == NULL) {
        error(ErrorType_MemoryAllocationFailed); // Handle memory allocation failure
    }
    strcpy(cStringCopy, cString);

    return create_ptr_value((void*)cStringCopy); // Return the pointer to the C string as an integer value
}

struct ffi_call_data {
    void* funcPtr;
    ffi_cif cif;
    ffi_type* returnType;
    ffi_type** argTypes;
    size_t argCount;
    const char* funcName; // Store the function name for debugging
};

#define assert_type(value, expectedType, ffidata, argIndex) _assert_type(value, expectedType, __FILE__, __LINE__, (ffidata)->funcName, argIndex)
void _assert_type(Value* value, ffi_type* expectedType, const char* file, int line, const char* funcName, int argIndex) {
    if (value == NULL) {
        printf("%s:%d: Value is NULL\n", file, line); // Debugging output
        error(ErrorType_InvalidArgument); // Value is NULL
    }

    if (value->type == TYPE_nil) {
        return; // Allow nil values to pass through without type checking
    }

    switch (expectedType->type) {
        case FFI_TYPE_UINT8:
        case FFI_TYPE_SINT8:
        case FFI_TYPE_UINT16:
        case FFI_TYPE_SINT16:
        case FFI_TYPE_UINT32:
        case FFI_TYPE_SINT32:
        case FFI_TYPE_UINT64:
        case FFI_TYPE_SINT64:
            if (!is_integer(value->type)) {
                printf("%s:%d: Type mismatch: expected integer, got %s\n", file, line, value_type_to_string[value->type]); // Debugging output
                error(ErrorType_TypeMismatch); // Expected an integer type
            }
            break;
        case FFI_TYPE_FLOAT:
        case FFI_TYPE_DOUBLE:
            if (!is_float(value->type)) {
                printf("%s:%d: Type mismatch: expected FLOAT, got %s\n", file, line, value_type_to_string[value->type]); // Debugging output
                error(ErrorType_TypeMismatch); // Expected a float type
            }
            break;
        case FFI_TYPE_POINTER:
            if (!is_pointer(value->type) && !is_string(value->type)) {
                printf("%s:%d: Type mismatch: expected INTEGER (pointer), got %s\n", file, line, value_type_to_string[value->type]); // Debugging output
                error(ErrorType_TypeMismatch); // Expected an integer type representing a pointer
            }
            break;
        case FFI_TYPE_VOID:
            // No value is expected for void return type, so no check is needed
            break;
        default:
            fprintf(stderr, "%s:%d: Unsupported ffi_type: %d\n", file, line, expectedType->type); // Debugging output
            error(ErrorType_InvalidArgument); // Unsupported ffi_type
    }
}

Value* ffi_call_function(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    struct ffi_call_data* callData = (struct ffi_call_data*) arg;
    void* funcPtr = callData->funcPtr;
    ffi_cif cif = callData->cif;
    ffi_type* returnType = callData->returnType;
    ffi_type** argTypes = callData->argTypes;
    size_t argCount = callData->argCount;
    
    void** argArray = NULL;
    if (argCount > 0) {
        argArray = (void**) malloc(sizeof(void*) * argCount);
        if (argArray == NULL) {
            error(ErrorType_MemoryAllocationFailed); // Handle memory allocation failure
        }
    }
    for (size_t i = 0; i < argCount; ++i) {
        Node* currentArgNode = args;
        if (currentArgNode == NULL) {
            free(argArray);
            error(ErrorType_InsufficientArguments); // Not enough arguments provided
        }
        Value* argValue = evaluate_node(state, currentArgNode, NULL, NULL); // Evaluate the argument node to get its value
        if (argValue == NULL) {
            free(argArray);
            fprintf(stderr, "Argument %zu evaluation returned NULL\n", i); // Debugging output
            error(ErrorType_InvalidArgument); // Argument evaluation failed
        }
        args = args->next; // Move to the next argument node

        assert_type(argValue, argTypes[i], callData, i); // Ensure the argument type matches the expected ffi_type
        if (argTypes[i] == &ffi_type_uint8) {
            uint8_t* argCopy = (uint8_t*) malloc(sizeof(uint8_t));
            *argCopy = convert_to_u8(argValue); // Convert to uint8_t
            argArray[i] = argCopy;
        } else if (argTypes[i] == &ffi_type_sint8) {
            int8_t* argCopy = (int8_t*) malloc(sizeof(int8_t));
            *argCopy = convert_to_i8(argValue); // Convert to int8_t
            argArray[i] = argCopy;
        } else if (argTypes[i] == &ffi_type_uint16) {
            uint16_t* argCopy = (uint16_t*) malloc(sizeof(uint16_t));
            *argCopy = convert_to_u16(argValue); // Convert to uint16_t
            argArray[i] = argCopy;
        } else if (argTypes[i] == &ffi_type_sint16) {
            int16_t* argCopy = (int16_t*) malloc(sizeof(int16_t));
            *argCopy = convert_to_i16(argValue); // Convert to int16_t
            argArray[i] = argCopy;
        } else if (argTypes[i] == &ffi_type_uint32) {
            uint32_t* argCopy = (uint32_t*) malloc(sizeof(uint32_t));
            *argCopy = convert_to_u32(argValue); // Convert to uint32_t
            argArray[i] = argCopy;
        } else if (argTypes[i] == &ffi_type_sint32) {
            int32_t* argCopy = (int32_t*) malloc(sizeof(int32_t));
            *argCopy = convert_to_i32(argValue); // Convert to int32_t
            argArray[i] = argCopy;
        } else if (argTypes[i] == &ffi_type_uint64) {
            uint64_t* argCopy = (uint64_t*) malloc(sizeof(uint64_t));
            *argCopy = convert_to_u64(argValue); // Convert to uint64_t
            argArray[i] = argCopy;
        } else if (argTypes[i] == &ffi_type_sint64) {
            int64_t* argCopy = (int64_t*) malloc(sizeof(int64_t));
            *argCopy = convert_to_i64(argValue); // Convert to int64_t
            argArray[i] = argCopy;
        } else if (argTypes[i] == &ffi_type_float) {
            float* argCopy = (float*) malloc(sizeof(float));
            *argCopy = convert_to_f32(argValue); // Convert to float
            argArray[i] = argCopy;
        } else if (argTypes[i] == &ffi_type_double) {
            double* argCopy = (double*) malloc(sizeof(double));
            *argCopy = convert_to_f64(argValue); // Convert to double
            argArray[i] = argCopy;
        } else if (argTypes[i] == &ffi_type_pointer) {
            void** argCopy = (void**) malloc(sizeof(void*));
            *argCopy = argValue->data.ptrValue; // Assuming the argument is a pointer
            argArray[i] = argCopy;
        } else {
            free(argArray);
            error(ErrorType_InvalidArgument); // Unsupported argument type
        }
    }

    void* returnValue = NULL;
    if (returnType != &ffi_type_void) {
        returnValue = malloc(returnType->size); // Allocate memory for the return value
    }

    ffi_call(&cif, funcPtr, returnValue, (void**) argArray); // Call the function with the prepared arguments

    Value* result = NULL;
    if (returnType == &ffi_type_void) {
        Value* nil();
        result = nil();
    } else if (returnType == &ffi_type_uint8) {
        result = create_u8_value(*(uint8_t*) returnValue);
    } else if (returnType == &ffi_type_sint8) {
        result = create_i8_value(*(int8_t*) returnValue);
    } else if (returnType == &ffi_type_uint16) {
        result = create_u16_value(*(uint16_t*) returnValue);
    } else if (returnType == &ffi_type_sint16) {
        result = create_i16_value(*(int16_t*) returnValue);
    } else if (returnType == &ffi_type_uint32) {
        result = create_u32_value(*(uint32_t*) returnValue);
    } else if (returnType == &ffi_type_sint32) {
        result = create_i32_value(*(int32_t*) returnValue);
    } else if (returnType == &ffi_type_uint64) {
        result = create_u64_value(*(uint64_t*) returnValue);
    } else if (returnType == &ffi_type_sint64) {
        result = create_i64_value(*(int64_t*) returnValue);
    } else if (returnType == &ffi_type_float) {
        result = create_f32_value(*(float*) returnValue);
    } else if (returnType == &ffi_type_double) {
        result = create_f64_value(*(double*) returnValue);
    } else if (returnType == &ffi_type_pointer) {
        result = create_ptr_value(*(void**) returnValue);
    } else {
        error(ErrorType_InvalidArgument); // Unsupported return type
    }

    return result; // Return the result of the function call
}

static ffi_type* get_ffi_type(const char* typeName) {
    if (typeName == NULL || strlen(typeName) == 0 || strcmp(typeName, "void") == 0) {
        return &ffi_type_void;
    } else if (strcmp(typeName, "u8") == 0) {
        return &ffi_type_uint8;
    } else if (strcmp(typeName, "i8") == 0) {
        return &ffi_type_sint8;
    } else if (strcmp(typeName, "u16") == 0) {
        return &ffi_type_uint16;
    } else if (strcmp(typeName, "i16") == 0) {
        return &ffi_type_sint16;
    } else if (strcmp(typeName, "u32") == 0) {
        return &ffi_type_uint32;
    } else if (strcmp(typeName, "i32") == 0) {
        return &ffi_type_sint32;
    } else if (strcmp(typeName, "u64") == 0) {
        return &ffi_type_uint64;
    } else if (strcmp(typeName, "i64") == 0) {
        return &ffi_type_sint64;
    } else if (strcmp(typeName, "f32") == 0) {
        return &ffi_type_float;
    } else if (strcmp(typeName, "f64") == 0) {
        return &ffi_type_double;
    } else if (strcmp(typeName, "ptr") == 0 || strcmp(typeName, "string") == 0) {
        return &ffi_type_pointer;
    } else {
        error(ErrorType_InvalidArgument); // Unsupported type name
        return NULL; // This line will never be reached due to error handling
    }
}

Value* ffi_bind_function(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Node* nameNode = args;

    Value* nameValue = ensure_type(evaluate_node(state, nameNode, NULL, NULL), TYPE_id);
    Value* argTypesValue = NULL;
    Value* returnTypeValue = NULL;

    if (nameNode->next == NULL) { // no arguments and no return type specified
        argTypesValue = create_list_value(create_list()); // Create an empty list for argument types
        returnTypeValue = create_id_value("void"); // Default to void if no return type is specified
    } else {
        Value* value = evaluate_node(state, nameNode->next, NULL, NULL);
        if (value->type == TYPE_list) { // argument types
            argTypesValue = value;
            if (nameNode->next->next != NULL) { // return type specified
                returnTypeValue = ensure_type(evaluate_node(state, nameNode->next->next, NULL, NULL), TYPE_id);
            } else {
                returnTypeValue = create_id_value("void"); // Default to void if no return type is specified
            }
        } else if (value->type == TYPE_id) { // no arguments, this is the return type
            returnTypeValue = value;
            argTypesValue = create_list_value(create_list()); // Create an empty list for argument types
        } else { // Invalid argument type
            error(ErrorType_InvalidArgument); // Invalid argument types
        }
    }

    // Find the function by name
    void* funcPtr = ffi_find_function(nameValue->data.idValue);

    // Prepare the call interface
    ffi_cif cif;
    size_t argCount = argTypesValue->data.listValue->count;
    ffi_type** argTypes = NULL;
    if (argCount > 0) {
        argTypes = (ffi_type**) malloc(sizeof(ffi_type*) * argCount);
        if (argTypes == NULL) {
            error(ErrorType_MemoryAllocationFailed); // Handle memory allocation failure
        }
    }
    size_t actualArgCount = 0; // Count of non-string argument types
    for (size_t i = 0; i < argCount; ++i) {
        Value* argTypeValue = argTypesValue->data.listValue->items[i];
        if (argTypeValue->type == TYPE_string) {
            continue; // Skip string types, as they are only used as comments or for documentation purposes in this context
        }
        if (argTypeValue->type != TYPE_id) {
            if (argTypes != NULL) {
                free(argTypes); // Free the allocated argument types array if it was allocated
            }
            error(ErrorType_InvalidArgument); // Argument type mismatch
        }
        argTypes[actualArgCount] = (ffi_type*) get_ffi_type(argTypeValue->data.idValue);
        actualArgCount++;
    }

    ffi_type* returnType = (ffi_type*) get_ffi_type(returnTypeValue->data.idValue);

    if (ffi_prep_cif(&cif, FFI_DEFAULT_ABI, actualArgCount, returnType, argTypes) != FFI_OK) {
        if (argTypes != NULL) {
            free(argTypes); // Free the allocated argument types array if it was allocated
        }
        error(ErrorType_InvalidArgument); // Failed to prepare the call interface
    }

    struct ffi_call_data* callData = (struct ffi_call_data*) malloc(sizeof(struct ffi_call_data));
    callData->funcPtr = funcPtr;
    callData->cif = cif;
    callData->returnType = returnType;
    callData->argTypes = argTypes;
    callData->argCount = actualArgCount;
    callData->funcName = strdup(nameValue->data.idValue); // Store the function name for debugging

    Value* invokableValue = create_invokable_value(create_invokable(ffi_call_function, NULL, callData)); // Create an invokable value that can be called with the prepared call data
    
    exit_scope(state); // Exit the current scope to avoid leaking variables
    set_value(state, nameValue->data.idValue, invokableValue); // Bind the invokable value to the function name in the current state
    enter_scope(state); // Re-enter the scope to continue execution

    return invokableValue; // Return the invokable value representing the bound function
}

static char* file_data(const char* filename) {
    FILE* file = fopen(filename, "rb");
    if (!file) {
        return NULL; // File not found or could not be opened
    }

    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    fseek(file, 0, SEEK_SET);

    char* buffer = (char*) malloc(length + 1);
    if (!buffer) {
        fclose(file);
        error(ErrorType_MemoryAllocationFailed); // Memory allocation failed
    }

    fread(buffer, 1, length, file);
    buffer[length] = '\0'; // Null-terminate the string
    fclose(file);

    return buffer; // Return the file data as a string
}

static Value* import_module(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* moduleNameValue = ensure_type(get_value(state, "module_name"), TYPE_string);
    const char* moduleName = moduleNameValue->data.stringValue;

    char* moduleData = NULL;
    for (size_t i = 0; i < state->libraryPaths.count; ++i) {
        const char* libPath = state->libraryPaths.items[i];
        size_t pathLength = strlen(libPath) + strlen(moduleName) + 7;
        char* tempPath = (char*) malloc(pathLength);
        snprintf(tempPath, pathLength, "%s/%s.claw", libPath, moduleName);
        
        char* data = file_data(tempPath);
        if (data) {
            moduleData = data; // Found the module data
            free(tempPath);
            break;
        }
        free(tempPath);
    }

    if (!moduleData) {
        error(ErrorType_ModuleNotFound); // Module not found in any library path
    }

    const char* input = moduleData;
    Node* rootNode = tokenize(&input, input);
    Value* result = NULL;
    while (rootNode != NULL) {
        result = evaluate_node(state, rootNode, funcData, arg);
        rootNode = rootNode->next; // Move to the next node
    }

    free(moduleData); // Free the module data after evaluation
    return result; // Return the result of the module evaluation
}

static char* format(char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    size_t size = vsnprintf(NULL, 0, fmt, args) + 1; // Get the size needed for the formatted string
    va_end(args);

    char* buffer = (char*) malloc(size);
    if (!buffer) {
        error(ErrorType_MemoryAllocationFailed); // Memory allocation failed
    }

    va_start(args, fmt);
    vsnprintf(buffer, size, fmt, args); // Format the string into the buffer
    va_end(args);

    return buffer; // Return the formatted string
}

Value* operator(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Node* lhs = args;
    Node* rhs = args->next;
    const char* operatorSymbol = (const char*) arg;

    int operatorType = get_operation(operatorSymbol);
    if (operatorType == -1) {
        error(ErrorType_InvalidArgument); // Invalid operator symbol
    }

    return evaluate_operation(operatorType, state, lhs, rhs); // Evaluate the operator with the given operands
}

Value* convert_types(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* value = get_value(state, "value");
    enum ValueType targetType = (enum ValueType) arg;

    return convert_to(value, targetType); // Convert the value to the specified target type
}   

State* create_state() {
    State* state = (State*) malloc(sizeof(State));
    memset(state, 0, sizeof(State)); // Initialize the state to zero

    state->output = stdout; // Default output stream

    da_append(&state->libraryPaths, "."); // Add the current directory to the library paths
    da_append(&state->libraryPaths, "./lib"); // Add the ./lib directory to the library paths
    da_append(&state->libraryPaths, format("%s/.claw/libs", getenv("HOME"))); // Add the user's home lib directory to the library paths

    enter_scope(state); // Start with an initial scope

    // Initialize the state with some built-in functions
    set_value(state, "defun", create_invokable_value(create_invokable(defun, NULL, NULL)));
    set_value(state, "list", create_invokable_value(create_invokable(make_list, NULL, NULL)));
    set_value(state, "if", create_invokable_value(create_invokable(logic_if, NULL, NULL)));
    set_value(state, "while", create_invokable_value(create_invokable(logic_while, NULL, NULL)));
    set_value(state, "for", create_invokable_value(create_invokable(logic_for, NULL, NULL)));
    set_value(state, "lambda", create_invokable_value(create_invokable(lambda, NULL, NULL)));

    set_value(state, "print", create_invokable_value(create_invokable(print_value, create_arguments(1, "value"), NULL)));
    set_value(state, "read", create_invokable_value(create_invokable(read_value, create_arguments(1, "prompt"), NULL)));
    set_value(state, "file-write", create_invokable_value(create_invokable(write_file, create_arguments(2, "filename", "content"), NULL)));
    set_value(state, "file-read", create_invokable_value(create_invokable(read_file, create_arguments(1, "filename"), NULL)));
    set_value(state, "set", create_invokable_value(create_invokable(set_value_internal, create_arguments(2, "name", "value"), NULL)));
    set_value(state, "get", create_invokable_value(create_invokable(get_value_internal, create_arguments(1, "name"), NULL)));
    set_value(state, "+", create_invokable_value(create_invokable(operator, NULL, "+")));
    set_value(state, "-", create_invokable_value(create_invokable(operator, NULL, "-")));
    set_value(state, "*", create_invokable_value(create_invokable(operator, NULL, "*")));
    set_value(state, "/", create_invokable_value(create_invokable(operator, NULL, "/")));
    set_value(state, "%", create_invokable_value(create_invokable(operator, NULL, "%")));
    set_value(state, "==", create_invokable_value(create_invokable(operator, NULL, "==")));
    set_value(state, "!=", create_invokable_value(create_invokable(operator, NULL, "!=")));
    set_value(state, ">", create_invokable_value(create_invokable(operator, NULL, ">")));
    set_value(state, "<", create_invokable_value(create_invokable(operator, NULL, "<")));
    set_value(state, ">=", create_invokable_value(create_invokable(operator, NULL, ">=")));
    set_value(state, "<=", create_invokable_value(create_invokable(operator, NULL, "<=")));
    set_value(state, "and", create_invokable_value(create_invokable(operator, NULL, "and")));
    set_value(state, "or", create_invokable_value(create_invokable(operator, NULL, "or")));
    set_value(state, "not", create_invokable_value(create_invokable(operator, NULL, "not")));
    set_value(state, "eval", create_invokable_value(create_invokable(eval, create_arguments(1, "code"), NULL)));
    set_value(state, "exit", create_invokable_value(create_invokable(exit_program, create_arguments(1, "exit_code"), NULL)));

    set_value(state, "true", create_i8_value(1));
    set_value(state, "false", create_i8_value(0));
    Value* nil();
    set_value(state, "nil", nil());
    set_value(state, "list-empty", make_list(state, NULL, NULL, NULL));
    set_value(state, "list-empty?", create_invokable_value(create_invokable(is_list_empty, create_arguments(1, "list"), NULL)));
    set_value(state, "list-head", create_invokable_value(create_invokable(list_head, create_arguments(1, "list"), NULL)));
    set_value(state, "list-tail", create_invokable_value(create_invokable(list_tail, create_arguments(1, "list"), NULL)));
    set_value(state, "list-length", create_invokable_value(create_invokable(list_length, create_arguments(1, "list"), NULL)));
    set_value(state, "list-append", create_invokable_value(create_invokable(list_append, create_arguments(2, "list", "item"), NULL)));
    set_value(state, "list-prepend", create_invokable_value(create_invokable(list_prepend, create_arguments(2, "list", "item"), NULL)));
    set_value(state, "list-get", create_invokable_value(create_invokable(list_get, create_arguments(2, "list", "index"), NULL)));
    set_value(state, "list-set", create_invokable_value(create_invokable(list_set, create_arguments(3, "list", "index", "value"), NULL)));
    set_value(state, "is-list", create_invokable_value(create_invokable(is_list_function, create_arguments(1, "value"), NULL)));

    set_value(state, "defun-foreign", create_invokable_value(create_invokable(ffi_bind_function, NULL, NULL)));
    set_value(state, "to-cstr", create_invokable_value(create_invokable(ffi_convert_to_cstring, create_arguments(1, "value"), NULL)));
    set_value(state, "load-library", create_invokable_value(create_invokable(ffi_load_library, create_arguments(1, "library_name"), NULL)));

    set_value(state, "import", create_invokable_value(create_invokable(import_module, create_arguments(1, "module_name"), NULL)));
    
    set_value(state, "i8", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value"), (void*) TYPE_i8)));
    set_value(state, "u8", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value"), (void*) TYPE_u8)));
    set_value(state, "i16", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value"), (void*) TYPE_i16)));
    set_value(state, "u16", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value"), (void*) TYPE_u16)));
    set_value(state, "i32", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value"), (void*) TYPE_i32)));
    set_value(state, "u32", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value"), (void*) TYPE_u32)));
    set_value(state, "i64", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value"), (void*) TYPE_i64)));
    set_value(state, "u64", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value"), (void*) TYPE_u64)));
    set_value(state, "f32", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value"), (void*) TYPE_f32)));
    set_value(state, "f64", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value"), (void*) TYPE_f64)));
    set_value(state, "ptr", create_invokable_value(create_invokable(convert_to_ptr, create_arguments(1, "value"), (void*) TYPE_ptr)));
    set_value(state, "string", create_invokable_value(create_invokable(convert_to_string, create_arguments(1, "value"), (void*) TYPE_string)));
    set_value(state, "id", create_invokable_value(create_invokable(convert_to_id, create_arguments(1, "value"), (void*) TYPE_id)));
    set_value(state, "type-of", create_invokable_value(create_invokable(get_type_of, create_arguments(1, "value"), NULL)));

    enter_scope(state); // Start with an initial scope
    return state;
}

void free_state(State* state) {
    exit_scope(state); // Exit all scopes to free values in the current scope
    exit_scope(state); // Exit all scopes to free values in the current scope

    // Free all values in the state
    for (size_t i = 0; i < state->values.count; ++i) {
        free(state->values.items[i].name);
        free_value(state->values.items[i].value);
    }
    free(state->values.items);
    free(state->scopes.items);
    free(state);
}
