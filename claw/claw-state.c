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

typedef enum {
    ErrorType_None,
    ErrorType_NoValueProvided,
    ErrorType_InsufficientArguments,
    ErrorType_InvalidArgument,
    ErrorType_TypeMismatch,
    ErrorType_MemoryAllocationFailed,
    ErrorType_ModuleNotFound,
    ErrorType_Unknown
} ErrorType;

#define error(type) _error(type, __FILE__, __LINE__)

#if __has_attribute(noreturn)
#define NORETURN __attribute__((noreturn))
#else
#define NORETURN
#endif

NORETURN
static void _error(ErrorType type, const char* file, int line) {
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
        default:
            fprintf(stderr, "%s:%d: Error: Unknown error.\n", file, line);
    }
    
    exit(EXIT_FAILURE);
}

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

#pragma region Special Functions

static Value* defun(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    if (args == NULL) {
        error(ErrorType_InsufficientArguments);
    }

    Value* functionNameValue = evaluate_node(state, args, funcData, arg);
    if (functionNameValue == NULL || functionNameValue->type != ID) {
        error(ErrorType_InvalidArgument);
    }

    char* functionName = functionNameValue->data.strValue;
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
    newFuncData->body = functionBody;

    // Create a new invokable value for the function
    Value* functionValue = create_invokable_value(evaluate_node, newFuncData, NULL);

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
    listValue->type = LIST;
    listValue->data.listValue.items = values.items;
    listValue->data.listValue.count = values.count;
    listValue->data.listValue.capacity = values.capacity;
    return listValue;
}

static Value* logic_if(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    if (args == NULL || args->next == NULL) {
        error(ErrorType_InsufficientArguments); // Need at least two arguments for if
    }

    Value* conditionVal = evaluate_node(state, args, funcData, arg);
    if (conditionVal == NULL || conditionVal->type != INTEGER) {
        error(ErrorType_InvalidArgument); // Invalid condition
    }

    Node* thenNode = args->next;
    Node* elseNode = thenNode->next;

    if (conditionVal->data.intValue != 0) {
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
        if (conditionVal == NULL || conditionVal->type != INTEGER) {
            error(ErrorType_InvalidArgument); // Invalid condition
        }

        if (conditionVal->data.intValue == 0) {
            break; // Exit the loop if the condition is false
        }

        lastResult = evaluate_node(state, bodyNode, funcData, arg); // Evaluate the body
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
    if (variableVal == NULL || variableVal->type != ID) {
        error(ErrorType_InvalidArgument); // Invalid loop variable
    }

    Value* initVal = evaluate_node(state, initNode, funcData, arg);
    if (initVal == NULL) {
        error(ErrorType_InvalidArgument); // Invalid initialization value
    }

    enter_scope(state); // Enter a new scope for the loop variable
    set_value(state, variableVal->data.strValue, initVal); // Set the loop variable

    Value* lastResult = NULL;

    while (1) {
        Value* conditionVal = evaluate_node(state, conditionNode, funcData, arg);
        if (conditionVal == NULL || conditionVal->type != INTEGER) {
            exit_scope(state); // Exit the loop scope before returning
            error(ErrorType_InvalidArgument); // Invalid condition
        }

        if (conditionVal->data.intValue == 0) {
            break; // Exit the loop if the condition is false
        }

        lastResult = evaluate_node(state, bodyNode, funcData, arg); // Evaluate the body

        // Update the loop variable after incrementing
        Value* updatedVarVal = evaluate_node(state, incrementNode, funcData, arg);
        if (updatedVarVal == NULL) {
            exit_scope(state); // Exit the loop scope before returning
            error(ErrorType_InvalidArgument); // Invalid loop variable after increment
        }
        set_value(state, variableVal->data.strValue, updatedVarVal); // Update the loop variable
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
    Value* functionValue = create_invokable_value(evaluate_node, newFuncData, NULL);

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
    if (value->type != INTEGER && value->type != FLOAT) {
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
    Value* promptValue = ensure_type(get_value(state, "prompt"), STRING);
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
    Value* filenameValue = ensure_type(get_value(state, "filename"), STRING);
    return read_file_internal(filenameValue->data.strValue);
}

static Value* write_file(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* filenameValue = ensure_type(get_value(state, "filename"), STRING);
    Value* contentValue = ensure_type(get_value(state, "content"), STRING);

    FILE* file = fopen(filenameValue->data.strValue, "w");
    if (!file) {
        perror("Failed to open file for writing");
        return NULL;
    }

    int ret = fprintf(file, "%s", contentValue->data.strValue);
    fclose(file);
    return create_integer_value(ret); // Return the number of characters written
}

static Value* set_value_internal(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* nameValue = ensure_type(get_value(state, "name"), ID);
    Value* valueValue = get_value(state, "value");
    exit_scope(state); // Exit the current scope to set the value in the outer scope
    set_value(state, nameValue->data.strValue, valueValue);
    enter_scope(state); // Re-enter the scope after setting the value so we don't lose the current scope after 'set' call
    return valueValue;
}

static Value* get_value_internal(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* nameValue = ensure_type(get_value(state, "name"), ID);
    return get_value(state, nameValue->data.strValue);
}

static Value* add(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* a = ensure_number(get_value(state, "a"));
    Value* b = ensure_number(get_value(state, "b"));
    Value* result = NULL;

    if (a->type == INTEGER && b->type == INTEGER) {
        result = create_integer_value(a->data.intValue + b->data.intValue);
    } else {
        double aVal = (a->type == INTEGER) ? (double)a->data.intValue : a->data.floatValue;
        double bVal = (b->type == INTEGER) ? (double)b->data.intValue : b->data.floatValue;
        result = create_float_value(aVal + bVal);
    }

    return result;
}

static Value* subtract(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* a = ensure_number(get_value(state, "a"));
    Value* b = ensure_number(get_value(state, "b"));
    Value* result = NULL;

    if (a->type == INTEGER && b->type == INTEGER) {
        result = create_integer_value(a->data.intValue - b->data.intValue);
    } else {
        double aVal = (a->type == INTEGER) ? (double)a->data.intValue : a->data.floatValue;
        double bVal = (b->type == INTEGER) ? (double)b->data.intValue : b->data.floatValue;
        result = create_float_value(aVal - bVal);
    }

    return result;
}

static Value* multiply(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* a = ensure_number(get_value(state, "a"));
    Value* b = ensure_number(get_value(state, "b"));
    Value* result = NULL;

    if (a->type == INTEGER && b->type == INTEGER) {
        result = create_integer_value(a->data.intValue * b->data.intValue);
    } else {
        double aVal = (a->type == INTEGER) ? (double)a->data.intValue : a->data.floatValue;
        double bVal = (b->type == INTEGER) ? (double)b->data.intValue : b->data.floatValue;
        result = create_float_value(aVal * bVal);
    }

    return result;
}

static Value* divide(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* a = ensure_number(get_value(state, "a"));
    Value* b = ensure_number(get_value(state, "b"));
    Value* result = NULL;

    if (b->type == INTEGER && b->data.intValue == 0) {
        error(ErrorType_InvalidArgument); // Division by zero
    }
    if (b->type == FLOAT && b->data.floatValue == 0.0) {
        error(ErrorType_InvalidArgument); // Division by zero
    }

    if (a->type == INTEGER && b->type == INTEGER) {
        result = create_integer_value(a->data.intValue / b->data.intValue);
    } else {
        double aVal = (a->type == INTEGER) ? (double)a->data.intValue : a->data.floatValue;
        double bVal = (b->type == INTEGER) ? (double)b->data.intValue : b->data.floatValue;
        result = create_float_value(aVal / bVal);
    }

    return result;
}

static Value* modulo(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* a = ensure_number(get_value(state, "a"));
    Value* b = ensure_number(get_value(state, "b"));
    Value* result = NULL;

    if (b->type == INTEGER && b->data.intValue == 0) {
        error(ErrorType_InvalidArgument); // Modulo by zero
    }
    if (b->type == FLOAT && b->data.floatValue == 0.0) {
        error(ErrorType_InvalidArgument); // Modulo by zero
    }

    if (a->type == INTEGER && b->type == INTEGER) {
        result = create_integer_value(a->data.intValue % b->data.intValue);
    } else {
        double aVal = (a->type == INTEGER) ? (double)a->data.intValue : a->data.floatValue;
        double bVal = (b->type == INTEGER) ? (double)b->data.intValue : b->data.floatValue;
        result = create_float_value(fmod(aVal, bVal));
    }

    return result;
}

bool logig_eq_internal(Value* a, Value* b) {
    if (a->type != b->type) {
        return false;
    }

    switch (a->type) {
        case INTEGER:
            return a->data.intValue == b->data.intValue;
        case FLOAT:
            return a->data.floatValue == b->data.floatValue;
        case STRING:
            return strcmp(a->data.strValue, b->data.strValue) == 0;
        case ID:
            return strcmp(a->data.idValue, b->data.idValue) == 0;
        case INVOKABLE:
            return a->data.invokableValue.func == b->data.invokableValue.func &&
                   a->data.invokableValue.funcData == b->data.invokableValue.funcData;
        case LIST:
            if (a->data.listValue.count != b->data.listValue.count) {
                return false;
            }
            for (size_t i = 0; i < a->data.listValue.count; ++i) {
                if (!logig_eq_internal(a->data.listValue.items[i], b->data.listValue.items[i])) {
                    return false;
                }
            }
            return true;
        default:
            return false;
    }
}

static Value* logic_eq(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* a = get_value(state, "a");
    Value* b = ensure_type(get_value(state, "b"), a->type);

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = INTEGER; // Using INTEGER type to represent boolean (0 or 1)
    result->data.intValue = logig_eq_internal(a, b) ? 1 : 0;
    return result;
}

static Value* logic_not(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* a = ensure_type(get_value(state, "a"), INTEGER);

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = INTEGER; // Using INTEGER type to represent boolean (0 or 1)
    result->data.intValue = (a->data.intValue == 0) ? 1 : 0; // Negate the value
    return result;
}

static Value* logic_neq(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* a = get_value(state, "a");
    Value* b = ensure_type(get_value(state, "b"), a->type);

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = INTEGER; // Using INTEGER type to represent boolean (0 or 1)
    result->data.intValue = !logig_eq_internal(a, b) ? 1 : 0;
    return result;
}

static Value* logic_and(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    if (args == NULL) {
        error(ErrorType_InsufficientArguments);
    }

    Value* firstVal = evaluate_node(state, args, funcData, arg);
    if (firstVal == NULL || firstVal->type != INTEGER) {
        error(ErrorType_InvalidArgument);
    }

    int result = (firstVal->data.intValue != 0); // Start with the first value

    args = args->next; // Move to the next argument

    while (args != NULL) {
        Value* val = evaluate_node(state, args, funcData, arg);
        if (val == NULL || val->type != INTEGER) {
            error(ErrorType_InvalidArgument);
        }
        if (val->data.intValue == 0) {
            result = 0; // Short-circuit: if any value is false (0), the result is false
            break;
        }
        args = args->next;
    }

    Value* finalResult = (Value*) malloc(sizeof(Value));
    finalResult->type = INTEGER; // Using INTEGER type to represent boolean (0 or 1)
    finalResult->data.intValue = result ? 1 : 0;
    return finalResult;
}

static Value* logic_or(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    if (args == NULL) {
        error(ErrorType_InsufficientArguments);
    }

    Value* firstVal = evaluate_node(state, args, funcData, arg);
    if (firstVal == NULL || firstVal->type != INTEGER) {
        error(ErrorType_InvalidArgument);
    }

    int result = (firstVal->data.intValue != 0); // Start with the first value

    args = args->next; // Move to the next argument

    while (args != NULL) {
        Value* val = evaluate_node(state, args, funcData, arg);
        if (val == NULL || val->type != INTEGER) {
            error(ErrorType_InvalidArgument);
        }
        if (val->data.intValue != 0) {
            result = 1; // Short-circuit: if any value is true (non-zero), the result is true
            break;
        }
        args = args->next;
    }

    Value* finalResult = (Value*) malloc(sizeof(Value));
    finalResult->type = INTEGER; // Using INTEGER type to represent boolean (0 or 1)
    finalResult->data.intValue = result ? 1 : 0;
    return finalResult;
}

static Value* logic_gt(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* a = ensure_number(get_value(state, "a"));
    Value* b = ensure_number(get_value(state, "b"));

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = INTEGER; // Using INTEGER type to represent boolean (0 or 1)
    if (a->type == INTEGER && b->type == INTEGER) {
        result->data.intValue = (a->data.intValue > b->data.intValue) ? 1 : 0;
    } else {
        double aVal = (a->type == INTEGER) ? (double)a->data.intValue : a->data.floatValue;
        double bVal = (b->type == INTEGER) ? (double)b->data.intValue : b->data.floatValue;
        result->data.intValue = (aVal > bVal) ? 1 : 0;
    }
    return result;
}

static Value* logic_lt(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* a = ensure_number(get_value(state, "a"));
    Value* b = ensure_number(get_value(state, "b"));

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = INTEGER; // Using INTEGER type to represent boolean (0 or 1)
    if (a->type == INTEGER && b->type == INTEGER) {
        result->data.intValue = (a->data.intValue < b->data.intValue) ? 1 : 0;
    } else {
        double aVal = (a->type == INTEGER) ? (double)a->data.intValue : a->data.floatValue;
        double bVal = (b->type == INTEGER) ? (double)b->data.intValue : b->data.floatValue;
        result->data.intValue = (aVal < bVal) ? 1 : 0;
    }
    return result;
}

static Value* logic_gte(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* a = ensure_number(get_value(state, "a"));
    Value* b = ensure_number(get_value(state, "b"));

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = INTEGER; // Using INTEGER type to represent boolean (0 or 1)
    if (a->type == INTEGER && b->type == INTEGER) {
        result->data.intValue = (a->data.intValue >= b->data.intValue) ? 1 : 0;
    } else {
        double aVal = (a->type == INTEGER) ? (double)a->data.intValue : a->data.floatValue;
        double bVal = (b->type == INTEGER) ? (double)b->data.intValue : b->data.floatValue;
        result->data.intValue = (aVal >= bVal) ? 1 : 0;
    }
    return result;
}

static Value* logic_lte(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* a = ensure_number(get_value(state, "a"));
    Value* b = ensure_number(get_value(state, "b"));

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = INTEGER; // Using INTEGER type to represent boolean (0 or 1)
    if (a->type == INTEGER && b->type == INTEGER) {
        result->data.intValue = (a->data.intValue <= b->data.intValue) ? 1 : 0;
    } else {
        double aVal = (a->type == INTEGER) ? (double)a->data.intValue : a->data.floatValue;
        double bVal = (b->type == INTEGER) ? (double)b->data.intValue : b->data.floatValue;
        result->data.intValue = (aVal <= bVal) ? 1 : 0;
    }
    return result;
}

static Value* eval(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* stringVal = ensure_type(get_value(state, "code"), STRING);
    State* newState = create_state(); // Create a new state for evaluation
    newState->output = state->output; // Use the same output stream

    size_t start = state->scopes.count > 0 ? state->scopes.items[0] : 0;
    for (size_t i = start; i < state->values.count; ++i) {
        set_value(newState, state->values.items[i].name, state->values.items[i].value);
    }

    const char* input = stringVal->data.strValue;
    Node* rootNode = tokenize(&input, input);
    
    Value* result = NULL;
    while (rootNode != NULL) {
        result = evaluate_node(newState, rootNode, funcData, arg);
        rootNode = rootNode->next; // Move to the next node
    }

    free_state(newState); // Free the temporary state
    return result; // Return the result of the evaluation
}

static Value* convert_to_integer(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* val = get_value(state, "value");
    if (val == NULL) {
        error(ErrorType_NoValueProvided);
    }

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = INTEGER;

    switch (val->type) {
        case INTEGER:
            result->data.intValue = val->data.intValue;
            break;
        case FLOAT:
            result->data.intValue = (int64_t) val->data.floatValue;
            break;
        case STRING: {
                char* endPtr;
                result->data.intValue = strtoll(val->data.strValue, &endPtr, 10);
                if (*endPtr != '\0') {
                    free(result);
                    error(ErrorType_InvalidArgument); // Invalid integer string
                }
            }
            break;
        default:
            free(result);
            error(ErrorType_TypeMismatch);
    }
    return result;
}

static Value* convert_to_float(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* val = get_value(state, "value");
    if (val == NULL) {
        error(ErrorType_NoValueProvided);
    }

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = FLOAT;

    switch (val->type) {
        case INTEGER:
            result->data.floatValue = (double) val->data.intValue;
            break;
        case FLOAT:
            result->data.floatValue = val->data.floatValue;
            break;
        case STRING: {
                char* endPtr;
                result->data.floatValue = strtod(val->data.strValue, &endPtr);
                if (*endPtr != '\0') {
                    free(result);
                    error(ErrorType_InvalidArgument); // Invalid float string
                }
            }
            break;
        default:
            free(result);
            error(ErrorType_TypeMismatch);
    }
    return result;
}

static Value* convert_to_string(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* val = get_value(state, "value");
    if (val == NULL) {
        error(ErrorType_NoValueProvided);
    }

    Value* result = (Value*) malloc(sizeof(Value));
    result->type = STRING;

    switch (val->type) {
        case INTEGER: {
                char buffer[32];
                snprintf(buffer, sizeof(buffer), "%lld", (long long) val->data.intValue);
                result->data.strValue = strdup(buffer);
            }
            break;
        case FLOAT: {
                char buffer[32];
                snprintf(buffer, sizeof(buffer), "%f", val->data.floatValue);
                result->data.strValue = strdup(buffer);
            }
            break;
        case STRING:
            result->data.strValue = strdup(val->data.strValue);
            break;
        default:
            free(result);
            error(ErrorType_TypeMismatch);
    }
    return result;
}

static Value* exit_program(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* exitCodeValue = ensure_type(get_value(state, "exit_code"), INTEGER);
    if (exitCodeValue == NULL) {
        error(ErrorType_NoValueProvided);
    }
    exit((int) exitCodeValue->data.intValue);
}

static Value* is_list_empty(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* listVal = ensure_type(get_value(state, "list"), LIST);
    
    Value* result = (Value*) malloc(sizeof(Value));
    result->type = INTEGER; // Using INTEGER type to represent boolean (0 or 1)
    result->data.intValue = (listVal->data.listValue.items == NULL || listVal->data.listValue.count == 0) ? 1 : 0; // Return 1 if the list is empty, otherwise return 0
    return result;
}

static Value* list_head(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* listVal = ensure_type(get_value(state, "list"), LIST);
    if (listVal->data.listValue.count == 0) {
        error(ErrorType_InvalidArgument); // Cannot get head of an empty list
    }

    return listVal->data.listValue.items[0]; // Return the first item of the list
}

static Value* list_tail(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* listVal = ensure_type(get_value(state, "list"), LIST);
    if (listVal->data.listValue.count == 0) {
        error(ErrorType_InvalidArgument); // Cannot get tail of an empty list
    }

    Value* tailList = (Value*) malloc(sizeof(Value));
    tailList->type = LIST;
    tailList->data.listValue.count = listVal->data.listValue.count - 1;
    tailList->data.listValue.capacity = listVal->data.listValue.capacity - 1;
    tailList->data.listValue.items = (Value**) malloc(tailList->data.listValue.capacity * sizeof(Value*));
    
    for (size_t i = 1; i < listVal->data.listValue.count; ++i) {
        tailList->data.listValue.items[i - 1] = listVal->data.listValue.items[i]; // Copy items from index 1 to the end
    }

    return tailList; // Return the new list containing the tail
}

static Value* list_length(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* listVal = ensure_type(get_value(state, "list"), LIST);
    
    Value* result = (Value*) malloc(sizeof(Value));
    result->type = INTEGER; // Using INTEGER type to represent the length
    result->data.intValue = (int64_t) listVal->data.listValue.count; // Return the count of items in the list
    return result;
}

static Value* list_append(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* listVal = ensure_type(get_value(state, "list"), LIST);
    Value* newItem = get_value(state, "item");

    da_append(&listVal->data.listValue, newItem); // Append the new item to the list
    return listVal; // Return the modified list
}

static Value* list_prepend(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* listVal = ensure_type(get_value(state, "list"), LIST);
    Value* newItem = get_value(state, "item");

    da_append(&listVal->data.listValue, NULL); // Increase the size of the list by one
    // Shift existing items to the right to make space for the new item at the front
    memmove(&listVal->data.listValue.items[1], &listVal->data.listValue.items[0], (listVal->data.listValue.count - 1) * sizeof(Value*));
    listVal->data.listValue.items[0] = newItem; // Insert the new item at the front of the list

    return listVal; // Return the modified list
}

static Value* list_get(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* listVal = ensure_type(get_value(state, "list"), LIST);
    Value* indexVal = ensure_type(get_value(state, "index"), INTEGER);

    if (indexVal->data.intValue < 0 || (size_t)indexVal->data.intValue >= listVal->data.listValue.count) {
        error(ErrorType_InvalidArgument); // Index out of bounds
    }

    return listVal->data.listValue.items[indexVal->data.intValue]; // Return the item at the specified index
}

static Value* list_set(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* listVal = ensure_type(get_value(state, "list"), LIST);
    Value* indexVal = ensure_type(get_value(state, "index"), INTEGER);
    Value* newItem = get_value(state, "item");

    if (indexVal->data.intValue < 0 || (size_t)indexVal->data.intValue >= listVal->data.listValue.count) {
        error(ErrorType_InvalidArgument); // Index out of bounds
    }

    listVal->data.listValue.items[indexVal->data.intValue] = newItem; // Set the item at the specified index
    return listVal; // Return the modified list
}

static Value* is_list(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* val = get_value(state, "value");
    
    Value* result = (Value*) malloc(sizeof(Value));
    result->type = INTEGER; // Using INTEGER type to represent boolean (0 or 1)
    result->data.intValue = (val != NULL && val->type == LIST) ? 1 : 0; // Return 1 if the value is a list, otherwise return 0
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
                free(toFree);
            }
            free(exprNode);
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
    Value* libNameValue = ensure_type(get_value(state, "library_name"), STRING);
    const char* libName = libNameValue->data.strValue;
    return create_integer_value((intptr_t)load_library(libName)); // Return the library handle as an integer value
}

Value* ffi_convert_to_cstring(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* stringValue = ensure_type(get_value(state, "value"), STRING);
    const char* cString = stringValue->data.strValue;

    // Allocate memory for the C string and copy the contents
    char* cStringCopy = (char*) malloc(strlen(cString) + 1);
    if (cStringCopy == NULL) {
        error(ErrorType_MemoryAllocationFailed); // Handle memory allocation failure
    }
    strcpy(cStringCopy, cString);

    return create_integer_value((intptr_t)cStringCopy); // Return the pointer to the C string as an integer value
}

struct ffi_call_data {
    void* funcPtr;
    ffi_cif cif;
    ffi_type* returnType;
    ffi_type** argTypes;
    size_t argCount;
    const char* funcName; // Store the function name for debugging
};

#define assert_type(value, expectedType) _assert_type(value, expectedType, __FILE__, __LINE__)
void _assert_type(Value* value, ffi_type* expectedType, const char* file, int line) {
    if (value == NULL) {
        printf("%s:%d: Value is NULL\n", file, line); // Debugging output
        error(ErrorType_InvalidArgument); // Value is NULL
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
            if (value->type != INTEGER) {
                printf("%s:%d: Type mismatch: expected INTEGER, got %d\n", file, line, value->type); // Debugging output
                error(ErrorType_TypeMismatch); // Expected an integer type
            }
            break;
        case FFI_TYPE_FLOAT:
        case FFI_TYPE_DOUBLE:
            if (value->type != FLOAT) {
                printf("%s:%d: Type mismatch: expected FLOAT, got %d\n", file, line, value->type); // Debugging output
                error(ErrorType_TypeMismatch); // Expected a float type
            }
            break;
        case FFI_TYPE_POINTER:
            if (value->type != INTEGER) {
                printf("%s:%d: Type mismatch: expected INTEGER (pointer), got %d\n", file, line, value->type); // Debugging output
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
    
    void** argArray = (void**) malloc(argCount * sizeof(void*)); // Allocate memory for the argument array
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

        assert_type(argValue, argTypes[i]); // Ensure the argument type matches the expected ffi_type
        if (argTypes[i] == &ffi_type_uint8 || argTypes[i] == &ffi_type_sint8) {
            argArray[i] = malloc(sizeof(uint8_t));
            *(uint8_t*)argArray[i] = (uint8_t) argValue->data.intValue; // Assuming the argument is an 8-bit integer
        } else if (argTypes[i] == &ffi_type_uint16 || argTypes[i] == &ffi_type_sint16) {
            argArray[i] = malloc(sizeof(uint16_t));
            *(uint16_t*)argArray[i] = (uint16_t) argValue->data.intValue; // Assuming the argument is a 16-bit integer
        } else if (argTypes[i] == &ffi_type_uint32 || argTypes[i] == &ffi_type_sint32) {
            argArray[i] = malloc(sizeof(uint32_t));
            *(uint32_t*)argArray[i] = (uint32_t) argValue->data.intValue; // Assuming the argument is a 32-bit integer
        } else if (argTypes[i] == &ffi_type_uint64 || argTypes[i] == &ffi_type_sint64) {
            argArray[i] = malloc(sizeof(uint64_t));
            *(uint64_t*)argArray[i] = (uint64_t) argValue->data.intValue; // Assuming the argument is a 64-bit integer
        } else if (argTypes[i] == &ffi_type_float) {
            argArray[i] = malloc(sizeof(float));
            *(float*)argArray[i] = (float) argValue->data.floatValue; // Assuming the argument is a float
        } else if (argTypes[i] == &ffi_type_double) {
            argArray[i] = malloc(sizeof(double));
            *(double*)argArray[i] = (double) argValue->data.floatValue; // Assuming the argument is a double
        } else if (argTypes[i] == &ffi_type_pointer) {
            argArray[i] = malloc(sizeof(void*));
            *(void**)argArray[i] = (void*) (intptr_t) argValue->data.intValue; // Assuming the argument is a pointer
        } else {
            free(argArray);
            free(argTypes);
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
    } else if (returnType == &ffi_type_uint8 || returnType == &ffi_type_sint8) {
        result = create_integer_value(*(uint8_t*)returnValue); // Assuming the return value is an 8-bit integer
    } else if (returnType == &ffi_type_uint16 || returnType == &ffi_type_sint16) {
        result = create_integer_value(*(uint16_t*)returnValue); // Assuming the return value is a 16-bit integer
    } else if (returnType == &ffi_type_uint32 || returnType == &ffi_type_sint32) {
        result = create_integer_value(*(uint32_t*)returnValue); // Assuming the return value is a 32-bit integer
    } else if (returnType == &ffi_type_uint64 || returnType == &ffi_type_sint64) {
        result = create_integer_value(*(uint64_t*)returnValue); // Assuming the return value is a 64-bit integer
    } else if (returnType == &ffi_type_float) {
        result = create_float_value(*((float*)returnValue)); // Assuming the return value is a float
    } else if (returnType == &ffi_type_double) {
        result = create_float_value(*((double*)returnValue)); // Assuming the return value is a double
    } else if (returnType == &ffi_type_pointer) {
        result = create_integer_value((intptr_t)(*(void**)returnValue)); // Assuming the return value is a pointer
    } else {
        if (returnValue != NULL) {
            free(returnValue); // Free the allocated return value before erroring
        }
        for (size_t i = 0; i < argCount; ++i) {
            free(argArray[i]); // Free each allocated argument
        }
        free(argArray); // Free the allocated argument array
        error(ErrorType_InvalidArgument); // Unsupported return type
    }

    if (returnValue != NULL) {
        free(returnValue); // Free the allocated return value
    }
    for (size_t i = 0; i < argCount; ++i) {
        free(argArray[i]); // Free each allocated argument
    }
    free(argArray); // Free the allocated argument array

    return result; // Return the result of the function call
}

Value* ffi_bind_function(State* state, Node* args, struct FunctionData* funcData, void* arg) {
    Value* nameValue = ensure_type(get_value(state, "name"), ID);
    Value* argTypesValue = ensure_type(get_value(state, "arg_types"), LIST);
    Value* returnTypeValue = ensure_type(get_value(state, "return_type"), INTEGER);

    // Find the function by name
    void* funcPtr = ffi_find_function(nameValue->data.idValue);

    // Prepare the call interface
    ffi_cif cif;
    size_t argCount = argTypesValue->data.listValue.count;
    ffi_type** argTypes = (ffi_type**) malloc(argCount * sizeof(ffi_type*));
    for (size_t i = 0; i < argCount; ++i) {
        Value* argTypeValue = argTypesValue->data.listValue.items[i];
        if (argTypeValue->type != INTEGER) {
            free(argTypes);
            error(ErrorType_InvalidArgument); // Argument type mismatch
        }
        argTypes[i] = (ffi_type*) argTypeValue->data.intValue; // Assuming the integer value is the ffi_type pointer
    }

    ffi_type* returnType = (ffi_type*) returnTypeValue->data.intValue; // Assuming the integer value is the ffi_type pointer

    if (ffi_prep_cif(&cif, FFI_DEFAULT_ABI, argCount, returnType, argTypes) != FFI_OK) {
        free(argTypes);
        error(ErrorType_InvalidArgument); // Failed to prepare the call interface
    }

    struct ffi_call_data* callData = (struct ffi_call_data*) malloc(sizeof(struct ffi_call_data));
    callData->funcPtr = funcPtr;
    callData->cif = cif;
    callData->returnType = returnType;
    callData->argTypes = argTypes;
    callData->argCount = argCount;
    callData->funcName = strdup(nameValue->data.idValue); // Store the function name for debugging

    Value* invokableValue = create_invokable_value(ffi_call_function, NULL, callData); // Create an invokable value that can be called with the prepared call data
    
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
    Value* moduleNameValue = ensure_type(get_value(state, "module_name"), STRING);
    const char* moduleName = moduleNameValue->data.strValue;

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

State* create_state() {
    State* state = (State*) malloc(sizeof(State));
    memset(state, 0, sizeof(State)); // Initialize the state to zero

    state->output = stdout; // Default output stream

    da_append(&state->libraryPaths, "."); // Add the current directory to the library paths
    da_append(&state->libraryPaths, "./lib"); // Add the ./lib directory to the library paths
    da_append(&state->libraryPaths, format("%s/.claw/libs", getenv("HOME"))); // Add the user's home lib directory to the library paths

    enter_scope(state); // Start with an initial scope

    // Initialize the state with some built-in functions
    set_value(state, "defun", create_invokable_value(defun, NULL, NULL));
    set_value(state, "list", create_invokable_value(make_list, NULL, NULL));
    set_value(state, "if", create_invokable_value(logic_if, NULL, NULL));
    set_value(state, "while", create_invokable_value(logic_while, NULL, NULL));
    set_value(state, "for", create_invokable_value(logic_for, NULL, NULL));
    set_value(state, "lambda", create_invokable_value(lambda, NULL, NULL));

    set_value(state, "print", create_invokable_value(print_value, create_arguments(1, "value"), NULL));
    set_value(state, "read", create_invokable_value(read_value, create_arguments(1, "prompt"), NULL));
    set_value(state, "file-write", create_invokable_value(write_file, create_arguments(2, "filename", "content"), NULL));
    set_value(state, "file-read", create_invokable_value(read_file, create_arguments(1, "filename"), NULL));
    set_value(state, "set", create_invokable_value(set_value_internal, create_arguments(2, "name", "value"), NULL));
    set_value(state, "get", create_invokable_value(get_value_internal, create_arguments(1, "name"), NULL));
    set_value(state, "+", create_invokable_value(add, create_arguments(2, "a", "b"), NULL));
    set_value(state, "-", create_invokable_value(subtract, create_arguments(2, "a", "b"), NULL));
    set_value(state, "*", create_invokable_value(multiply, create_arguments(2, "a", "b"), NULL));
    set_value(state, "/", create_invokable_value(divide, create_arguments(2, "a", "b"), NULL));
    set_value(state, "%", create_invokable_value(modulo, create_arguments(2, "a", "b"), NULL));
    set_value(state, "==", create_invokable_value(logic_eq, create_arguments(2, "a", "b"), NULL));
    set_value(state, "!=", create_invokable_value(logic_neq, create_arguments(2, "a", "b"), NULL));
    set_value(state, ">", create_invokable_value(logic_gt, create_arguments(2, "a", "b"), NULL));
    set_value(state, "<", create_invokable_value(logic_lt, create_arguments(2, "a", "b"), NULL));
    set_value(state, ">=", create_invokable_value(logic_gte, create_arguments(2, "a", "b"), NULL));
    set_value(state, "<=", create_invokable_value(logic_lte, create_arguments(2, "a", "b"), NULL));
    set_value(state, "and", create_invokable_value(logic_and, NULL, NULL));
    set_value(state, "or", create_invokable_value(logic_or, NULL, NULL));
    set_value(state, "not", create_invokable_value(logic_not, create_arguments(1, "a"), NULL));
    set_value(state, "eval", create_invokable_value(eval, create_arguments(1, "code"), NULL));
    set_value(state, "integer", create_invokable_value(convert_to_integer, create_arguments(1, "value"), NULL));
    set_value(state, "float", create_invokable_value(convert_to_float, create_arguments(1, "value"), NULL));
    set_value(state, "string", create_invokable_value(convert_to_string, create_arguments(1, "value"), NULL));
    set_value(state, "exit", create_invokable_value(exit_program, create_arguments(1, "code"), NULL));

    set_value(state, "true", create_integer_value(1));
    set_value(state, "false", create_integer_value(0));
    Value* nil();
    set_value(state, "nil", nil());
    set_value(state, "list-empty", make_list(state, NULL, NULL, NULL));
    set_value(state, "list-empty?", create_invokable_value(is_list_empty, create_arguments(1, "list"), NULL));
    set_value(state, "list-head", create_invokable_value(list_head, create_arguments(1, "list"), NULL));
    set_value(state, "list-tail", create_invokable_value(list_tail, create_arguments(1, "list"), NULL));
    set_value(state, "list-length", create_invokable_value(list_length, create_arguments(1, "list"), NULL));
    set_value(state, "list-append", create_invokable_value(list_append, create_arguments(2, "list", "item"), NULL));
    set_value(state, "list-prepend", create_invokable_value(list_prepend, create_arguments(2, "list", "item"), NULL));
    set_value(state, "list-get", create_invokable_value(list_get, create_arguments(2, "list", "index"), NULL));
    set_value(state, "list-set", create_invokable_value(list_set, create_arguments(3, "list", "index", "value"), NULL));
    set_value(state, "is-list", create_invokable_value(is_list, create_arguments(1, "value"), NULL));

    set_value(state, "defun-foreign", create_invokable_value(ffi_bind_function, create_arguments(3, "name", "arg_types", "return_type"), NULL));
    set_value(state, "to-cstr", create_invokable_value(ffi_convert_to_cstring, create_arguments(1, "value"), NULL));
    set_value(state, "load-library", create_invokable_value(ffi_load_library, create_arguments(1, "library_name"), NULL));

    set_value(state, "import", create_invokable_value(import_module, create_arguments(1, "module_name"), NULL));
    
    static struct {
        const char* name;
        ffi_type* type;
    } mappings[] = {
        { .name = "c-void", .type = &ffi_type_void },
        { .name = "c-uint8", .type = &ffi_type_uint8 },
        { .name = "c-sint8", .type = &ffi_type_sint8 },
        { .name = "c-uint16", .type = &ffi_type_uint16 },
        { .name = "c-sint16", .type = &ffi_type_sint16 },
        { .name = "c-uint32", .type = &ffi_type_uint32 },
        { .name = "c-sint32", .type = &ffi_type_sint32 },
        { .name = "c-uint64", .type = &ffi_type_uint64 },
        { .name = "c-sint64", .type = &ffi_type_sint64 },
        { .name = "c-float", .type = &ffi_type_float },
        { .name = "c-double", .type = &ffi_type_double },
        { .name = "c-pointer", .type = &ffi_type_pointer },
        { .name = "c-longdouble", .type = &ffi_type_longdouble },
        { .name = NULL, .type = NULL } // Sentinel value to mark the end of the array
    };

    for (int i = 0; mappings[i].name != NULL; ++i) {
        set_value(state, mappings[i].name, create_integer_value((intptr_t)mappings[i].type));
    }

    enter_scope(state); // Start with an initial scope
    return state;
}

void free_state(State* state) {
    exit_scope(state); // Exit all scopes to free values in the current scope
    exit_scope(state); // Exit all scopes to free values in the current scope

    // Free all values in the state
    for (size_t i = 0; i < state->values.count; ++i) {
        free(state->values.items[i].name);
        free(state->values.items[i].value);
    }
    free(state->values.items);
    free(state->scopes.items);
    free(state);
}
