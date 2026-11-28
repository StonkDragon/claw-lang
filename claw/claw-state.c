#include <assert.h>
#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ffi.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#include "claw-tokenize.h"
#include "claw-type.h"
#include "claw.h"

const char *value_type_to_string[] = {
    [TYPE_undefined] = "!!UNDEFINED TYPE!!",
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
    [TYPE_nil] = "nil",
    [TYPE_c_varargs] = "varargs"
};

void enter_scope(State *state) {
  da_append(&state->scopes, state->values.count); // Add a new scope
}

void exit_scope(State *state) {
  if (state->scopes.count > 0) {
    size_t lastScopeIndex = state->scopes.items[state->scopes.count - 1];
    // Remove values added in the current scope
    state->values.count = lastScopeIndex;
  }
}

__attribute__((used))
FILE *getStdin() {
  return stdin;
}

__attribute__((used))
FILE* getStdout() {
  return stdout;
}

__attribute__((used))
FILE* getStderr() {
  return stderr;
}

void free_value(Value *value) {
  if (value == NULL)
    return;

  switch (value->type) {
  case TYPE_string:
    if (value->data.stringValue != NULL) {
      free(value->data.stringValue);
      value->data.stringValue = NULL; // Avoid dangling pointer
    }
    break;
  case TYPE_list:
    if (value->data.listValue != NULL) {
      value->data.listValue->count = 0;    // Reset count to avoid double free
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
        free(inv->extraArgument);  // Free the extra argument if allocated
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
  value->type = TYPE_undefined; // Mark the value as nil after freeing
  free(value);
}

#pragma region Special Functions

enum ValueType id_to_type(const char *id) {
  if (id == NULL)
    return TYPE_nil;
  if (strcmp(id, "i8") == 0)
    return TYPE_i8;
  else if (strcmp(id, "i16") == 0)
    return TYPE_i16;
  else if (strcmp(id, "i32") == 0)
    return TYPE_i32;
  else if (strcmp(id, "i64") == 0)
    return TYPE_i64;
  else if (strcmp(id, "u8") == 0)
    return TYPE_u8;
  else if (strcmp(id, "u16") == 0)
    return TYPE_u16;
  else if (strcmp(id, "u32") == 0)
    return TYPE_u32;
  else if (strcmp(id, "u64") == 0)
    return TYPE_u64;
  else if (strcmp(id, "f32") == 0)
    return TYPE_f32;
  else if (strcmp(id, "f64") == 0)
    return TYPE_f64;
  else if (strcmp(id, "ptr") == 0)
    return TYPE_ptr;
  else if (strcmp(id, "list") == 0)
    return TYPE_list;
  else if (strcmp(id, "invokable") == 0)
    return TYPE_invokable;
  else if (strcmp(id, "string") == 0)
    return TYPE_string;
  else if (strcmp(id, "id") == 0)
    return TYPE_id;
  else if (strcmp(id, "varargs") == 0)
    return TYPE_c_varargs;
  else
    return TYPE_undefined; // Unknown type
}

static struct Arguments parse_args(Node* functionArgs, State *state, struct FunctionData *funcData, void *arg) {
    struct Arguments argsList = {0};
    if (functionArgs == NULL || functionArgs->type != NODE_EXPRESSION) {
        return argsList; // Return empty list if no arguments
    } else {
        Node* current = functionArgs->value.expressionValue;
        while (current != NULL) {
            Node* nameNode = current;
            if (nameNode == NULL) {
                error(ErrorType_InvalidArgument);
            }

            char* argName = NULL;
            Node* typeNode = NULL;
            if (nameNode->type == NODE_SYMBOL || nameNode->type == NODE_STRING) {
                argName = strdup(nameNode->value.symbolValue);
                typeNode = current->next; // The next node should be the type
            } else {
                argName = malloc(20);
                snprintf(argName, 20, "arg%zu", argsList.count);
                typeNode = nameNode; // The current node is the type
            }

            if (typeNode == NULL) {
                error(ErrorType_InvalidArgument);
            }
            Value* argTypeValue = evaluate_node(state, typeNode, funcData, arg);
            if (argTypeValue == NULL || argTypeValue->type != TYPE_id) {
                error(ErrorType_InvalidArgument);
            }

            struct Argument newArgType = {
                .name = argName,
                .type = argTypeValue->data.idValue != NULL ? id_to_type(argTypeValue->data.idValue) : TYPE_nil
            };
            da_append(&argsList, newArgType);
            current = typeNode->next; // Move to the next argument pair
        }
    }
    return argsList;
}

static Value *defun(State *state, Node *args, struct FunctionData *funcData,
                    void *arg) {
  if (args == NULL) {
    error(ErrorType_InsufficientArguments);
  }

  Value *functionNameValue = evaluate_node(state, args, funcData, arg);
  if (functionNameValue == NULL || functionNameValue->type != TYPE_id) {
    error(ErrorType_InvalidArgument);
  }

  char *functionName = functionNameValue->data.idValue;
  Node *functionArgs = args->next;
  if (functionArgs == NULL || functionArgs->type != NODE_EXPRESSION) {
    error(ErrorType_InvalidArgument);
  }
  struct Arguments argsList = parse_args(functionArgs, state, funcData, arg);

  Node *functionBody = functionArgs->next;
  if (functionBody == NULL) {
    // function with no arguments
    functionBody = functionArgs;    // The body is the next node after the arguments
    functionArgs = NULL; // No arguments
  }

  struct FunctionData *newFuncData = malloc(sizeof(struct FunctionData));
  newFuncData->args = argsList;
  newFuncData->body = (Node*) malloc(sizeof(Node));
    newFuncData->body->type = NODE_EXPRESSION;
    newFuncData->body->value.expressionValue = functionBody;

  // Create a new invokable value for the function
  Value *functionValue = create_invokable_value(create_invokable(evaluate_node, newFuncData, arg));

  exit_scope(
      state); // Exit the current scope to set the function in the outer scope
  set_value(state, functionName,
            functionValue); // Store the function in the state
  enter_scope(state); // Re-enter the scope after setting the function so we
                      // don't lose the current scope after 'defun' call

  return functionValue;
}

Value *make_list(State *state, Node *args, struct FunctionData *funcData,
                 void *arg) {
  Value *listValue = (Value *)malloc(sizeof(Value));
  listValue->type = TYPE_list;
  listValue->data.listValue = create_list();
  while (args != NULL) {
    Value *val = evaluate_node(state, args, funcData, arg);
    da_append(listValue->data.listValue, val);
    args = args->next;
  }
  return listValue;
}

static Value *logic_if(State *state, Node *args, struct FunctionData *funcData,
                       void *arg) {
  if (args == NULL || args->next == NULL) {
    error(
        ErrorType_InsufficientArguments); // Need at least two arguments for if
  }

  Value *conditionVal = evaluate_node(state, args, funcData, arg);
  if (conditionVal == NULL || !is_integer(conditionVal->type)) {
    error(ErrorType_InvalidArgument); // Invalid condition
  }

  Node *thenNode = args->next;
  Node *elseNode = thenNode->next;

  if (convert_to_i8(conditionVal) != 0) {
    return evaluate_node(state, thenNode, funcData,
                         arg); // Evaluate the 'then' branch
  } else if (elseNode != NULL) {
    return evaluate_node(state, elseNode, funcData,
                         arg); // Evaluate the 'else' branch
  }

  return NULL; // No 'else' branch and condition is false
}

static Value *logic_while(State *state, Node *args,
                          struct FunctionData *funcData, void *arg) {
  if (args == NULL || args->next == NULL) {
    error(ErrorType_InsufficientArguments); // Need at least two arguments for
                                            // while
  }

  Node *conditionNode = args;
  Node *bodyNode = args->next;

  Value *lastResult = NULL;

  while (1) {
    Value *conditionVal = evaluate_node(state, conditionNode, funcData, arg);
    if (conditionVal == NULL || !is_integer(conditionVal->type)) {
      error(ErrorType_InvalidArgument); // Invalid condition
    }

    if (convert_to_i8(conditionVal) == 0) {
      break; // Exit the loop if the condition is false
    }

    Node *bodyNodeCopy = bodyNode; // Create a copy of the body node to evaluate
    while (bodyNodeCopy != NULL) {
      lastResult = evaluate_node(state, bodyNodeCopy, funcData,
                                 arg);   // Evaluate each node in the body
      bodyNodeCopy = bodyNodeCopy->next; // Move to the next node in the body
    }
  }

  return lastResult; // Return the result of the last evaluation of the body
}

static Value *logic_for(State *state, Node *args, struct FunctionData *funcData,
                        void *arg) {
  if (args == NULL || args->next == NULL || args->next->next == NULL ||
      args->next->next->next == NULL || args->next->next->next->next == NULL) {
    error(ErrorType_InsufficientArguments); // Need at least four arguments for
                                            // for
  }

  Node *variableNode = args;
  Node *initNode = args->next;
  Node *conditionNode = args->next->next;
  Node *incrementNode = args->next->next->next;
  Node *bodyNode = args->next->next->next->next;

  Value *variableVal = evaluate_node(state, variableNode, funcData, arg);
  if (variableVal == NULL || variableVal->type != TYPE_id) {
    error(ErrorType_InvalidArgument); // Invalid loop variable
  }

  Value *initVal = evaluate_node(state, initNode, funcData, arg);
  if (initVal == NULL) {
    error(ErrorType_InvalidArgument); // Invalid initialization value
  }

  enter_scope(state); // Enter a new scope for the loop variable
  set_value(state, variableVal->data.idValue, initVal); // Set the loop variable

  Value *lastResult = NULL;

  while (1) {
    Value *conditionVal = evaluate_node(state, conditionNode, funcData, arg);
    if (conditionVal == NULL || !is_integer(conditionVal->type)) {
      exit_scope(state);                // Exit the loop scope before returning
      error(ErrorType_InvalidArgument); // Invalid condition
    }

    if (convert_to_i8(conditionVal) == 0) {
      break; // Exit the loop if the condition is false
    }

    // Evaluate the body
    Node *bodyNodeCopy = bodyNode; // Create a copy of the body node to evaluate
    while (bodyNodeCopy != NULL) {
      lastResult = evaluate_node(state, bodyNodeCopy, funcData,
                                 arg);   // Evaluate each node in the body
      bodyNodeCopy = bodyNodeCopy->next; // Move to the next node in the body
    }

    // Update the loop variable after incrementing
    Value *updatedVarVal = evaluate_node(state, incrementNode, funcData, arg);
    if (updatedVarVal == NULL) {
      exit_scope(state);                // Exit the loop scope before returning
      error(ErrorType_InvalidArgument); // Invalid loop variable after increment
    }
    set_value(state, variableVal->data.idValue,
              updatedVarVal); // Update the loop variable
  }
  exit_scope(state); // Exit the loop scope
  return lastResult; // Return the result of the last evaluation of the body
}

static Value *lambda(State *state, Node *args, struct FunctionData *funcData,
                     void *arg) {
  if (args == NULL || args->next == NULL) {
    error(ErrorType_InsufficientArguments); // Need at least two arguments for
                                            // lambda
  }

  Node *functionArgs = args;
  if (functionArgs == NULL || functionArgs->type != NODE_EXPRESSION) {
    error(ErrorType_InvalidArgument);
  }

  Node *functionBody = functionArgs->next;
  if (functionBody == NULL) {
    // function with no arguments
    functionBody = functionArgs;    // The body is the next node after the arguments
    functionArgs = NULL; // No arguments
  }

  struct FunctionData *newFuncData = malloc(sizeof(struct FunctionData));
  newFuncData->args = (struct Arguments) {0};

  if (functionArgs != NULL) {
    newFuncData->args = parse_args(functionArgs, state, funcData, arg);
  }

  newFuncData->body = functionBody;

  // Create a new invokable value for the function
  Value *functionValue = create_invokable_value(
      create_invokable(evaluate_node, newFuncData, NULL));

  return functionValue;
}

#pragma endregion

#define ensure_type(value, expectedType)                                       \
  _ensure_type(value, expectedType, __FILE__, __LINE__)
static Value *_ensure_type(Value *value, enum ValueType expectedType,
                           const char *file, int line) {
  if (value == NULL) {
    fprintf(stderr, "%s:%d: Error: Value is NULL when expecting type %d\n",
            file, line, expectedType);
    error(ErrorType_InvalidArgument);
  }
  if (value->type != expectedType) {
    fprintf(stderr,
            "%s:%d: Error: Type mismatch. Expected type %d but got type %d\n",
            file, line, expectedType, value->type);
    error(ErrorType_TypeMismatch);
  }
  return value;
}

static Value *ensure_number(Value *value) {
  if (value == NULL) {
    error(ErrorType_InvalidArgument);
  }
  if (!is_numeric(value->type)) {
    error(ErrorType_TypeMismatch);
  }
  return value;
}

static Value *print_value(State *state, Node *args,
                          struct FunctionData *funcData, void *arg) {
  Value *value = get_value(state, "value");
  if (value != NULL) {
    print_to(value, state->output);
    fprintf(state->output, "\n");
  }
  return value;
}

static Value *read_value(State *state, Node *args,
                         struct FunctionData *funcData, void *arg) {
  Value *promptValue = ensure_type(get_value(state, "prompt"), TYPE_string);
  print_to(promptValue, stdout);
  printf(": ");
  fflush(stdout);

  struct {
    size_t count;
    size_t capacity;
    char *items;
  } inputBuffer = {0};

  int ch;
  while ((ch = getchar()) != EOF && ch != '\n') {
    da_append(&inputBuffer, (char)ch);
  }
  da_append(&inputBuffer, '\0');
  Value *value = create_string_value(inputBuffer.items);
  free(inputBuffer.items); // Free the temporary input buffer
  return value;
}

static Value *read_file_internal(const char *filename) {
  FILE *file = fopen(filename, "r");
  if (!file) {
    perror("Failed to open file");
    return NULL;
  }

  fseek(file, 0, SEEK_END);
  long length = ftell(file);
  fseek(file, 0, SEEK_SET);

  char *buffer = (char *)malloc(length + 1);
  if (!buffer) {
    fclose(file);
    perror("Failed to allocate memory for file content");
    return NULL;
  }

  fread(buffer, 1, length, file);
  buffer[length] = '\0'; // Null-terminate the string

  fclose(file);

  Value *val = create_string_value(buffer);
  free(buffer); // Free the temporary buffer
  return val;
}

static Value *read_file(State *state, Node *args, struct FunctionData *funcData,
                        void *arg) {
  Value *filenameValue = ensure_type(get_value(state, "filename"), TYPE_string);
  return read_file_internal(filenameValue->data.stringValue);
}

static Value *write_file(State *state, Node *args,
                         struct FunctionData *funcData, void *arg) {
  Value *filenameValue = ensure_type(get_value(state, "filename"), TYPE_string);
  Value *contentValue = ensure_type(get_value(state, "content"), TYPE_string);

  FILE *file = fopen(filenameValue->data.stringValue, "w");
  if (!file) {
    perror("Failed to open file for writing");
    return NULL;
  }

  int ret = fprintf(file, "%s", contentValue->data.stringValue);
  fclose(file);
  return create_i32_value(ret); // Return the number of characters written
}

static Value *set_value_internal(State *state, Node *args,
                                 struct FunctionData *funcData, void *arg) {
  Value *nameValue = ensure_type(get_value(state, "name"), TYPE_id);
  Value *valueValue = get_value(state, "value");
  exit_scope(
      state); // Exit the current scope to set the value in the outer scope
  set_value(state, nameValue->data.idValue, valueValue);
  enter_scope(state); // Re-enter the scope after setting the value so we don't
                      // lose the current scope after 'set' call
  return valueValue;
}

static Value *get_value_internal(State *state, Node *args,
                                 struct FunctionData *funcData, void *arg) {
  Value *nameValue = ensure_type(get_value(state, "name"), TYPE_id);
  return get_value(state, nameValue->data.idValue);
}

static Value *set_ptr(State *state, Node *args, struct FunctionData *funcData,
                      void *arg) {
  Value *ptrValue = ensure_type(get_value(state, "ptr"), TYPE_ptr);
  Value *typeValue = ensure_type(get_value(state, "type"), TYPE_id);
  Value *valueValue = get_value(state, "value");

  // printf("Value {\n");
  // printf("  .type = %s (%d),\n", value_type_to_string[valueValue->type], valueValue->type);
  // printf("  .data = {\n");
  // printf("    .i8Value = %d,\n", valueValue->data.i8Value);
  // printf("    .i16Value = %d,\n", valueValue->data.i16Value);
  // printf("    .i32Value = %d,\n", valueValue->data.i32Value);
  // printf("    .i64Value = %lld,\n", (long long)valueValue->data.i64Value);
  // printf("    .u8Value = %u,\n", valueValue->data.u8Value);
  // printf("    .u16Value = %u,\n", valueValue->data.u16Value);
  // printf("    .u32Value = %u,\n", valueValue->data.u32Value);
  // printf("    .u64Value = %llu,\n", (unsigned long long)valueValue->data.u64Value);
  // printf("    .f32Value = %f,\n", valueValue->data.f32Value);
  // printf("    .f64Value = %f,\n", valueValue->data.f64Value);
  // printf("    .ptrValue = %p,\n", valueValue->data.ptrValue);
  // printf("    .stringValue = %p,\n", valueValue->data.stringValue);
  // printf("    .listValue = %p,\n", valueValue->data.listValue);
  // printf("    .idValue = %p,\n", valueValue->data.idValue);
  // printf("    .invokableValue = %p,\n", valueValue->data.invokableValue);
  // printf("  }\n");
  // printf("}\n");

  // print_to(valueValue, state->output);
  
  void* ptr = ptrValue->data.ptrValue;
  enum ValueType type = id_to_type(typeValue->data.idValue);

  // printf("Setting pointer value: ptr=%p, type=%s (%d)\n", ptr, value_type_to_string[type], type);
  // printf("Value to set: type=%s (%d)\n", value_type_to_string[valueValue->type], valueValue->type);

  if (!types_compatible(type, valueValue->type)) {
    error(ErrorType_TypeMismatch);
  }

  switch (type) {
    case TYPE_i8:
      *(int8_t*)ptr = valueValue->data.i8Value;
      break;
    case TYPE_i16:
      *(int16_t*)ptr = valueValue->data.i16Value;
      break;
    case TYPE_i32:
      *(int32_t*)ptr = valueValue->data.i32Value;
      break;
    case TYPE_i64:
      *(int64_t*)ptr = valueValue->data.i64Value;
      break;
    case TYPE_u8:
      *(uint8_t*)ptr = valueValue->data.u8Value;
      break;
    case TYPE_u16:
      *(uint16_t*)ptr = valueValue->data.u16Value;
      break;
    case TYPE_u32:
      *(uint32_t*)ptr = valueValue->data.u32Value;
      break;
    case TYPE_u64:
      *(uint64_t*)ptr = valueValue->data.u64Value;
      break;
    case TYPE_f32:
      *(float*)ptr = valueValue->data.f32Value;
      break;
    case TYPE_f64:
      *(double*)ptr = valueValue->data.f64Value;
      break;
    case TYPE_ptr:
      *(void**)ptr = valueValue->data.ptrValue;
      break;
    case TYPE_string:
      *(char**)ptr = valueValue->data.stringValue;
      break;
    default:
      error(ErrorType_TypeMismatch);
  }
  return ptrValue;
}

static Value* get_ptr(State *state, Node *args, struct FunctionData *funcData, void *arg) {
    Value *ptrValue = ensure_type(get_value(state, "ptr"), TYPE_ptr);
    Value *typeValue = ensure_type(get_value(state, "type"), TYPE_id);

    void* ptr = ptrValue->data.ptrValue;
    enum ValueType type = id_to_type(typeValue->data.idValue);
    Value* result = (Value*)malloc(sizeof(Value));
    result->type = type;

    switch (type) {
        case TYPE_i8:
            result->data.i8Value = *(int8_t*)ptr;
            break;
        case TYPE_i16:
            result->data.i16Value = *(int16_t*)ptr;
            break;
        case TYPE_i32:
            result->data.i32Value = *(int32_t*)ptr;
            break;
        case TYPE_i64:
            result->data.i64Value = *(int64_t*)ptr;
            break;
        case TYPE_u8:
            result->data.u8Value = *(uint8_t*)ptr;
            break;
        case TYPE_u16:
            result->data.u16Value = *(uint16_t*)ptr;
            break;
        case TYPE_u32:
            result->data.u32Value = *(uint32_t*)ptr;
            break;
        case TYPE_u64:
            result->data.u64Value = *(uint64_t*)ptr;
            break;
        case TYPE_f32:
            result->data.f32Value = *(float*)ptr;
            break;
        case TYPE_f64:
            result->data.f64Value = *(double*)ptr;
            break;
        case TYPE_ptr:
            result->data.ptrValue = *(void**)ptr;
            break;
        case TYPE_string:
            result->data.stringValue = strdup(*(char**)ptr);
            break;
        default:
            assert(0 && "Unsupported type for get_ptr");
    }
    return result;
}

static Value *eval(State *state, Node *args, struct FunctionData *funcData,
                   void *arg) {
  Value *stringVal = ensure_type(get_value(state, "code"), TYPE_string);
  State *newState = create_state(); // Create a new state for evaluation
  newState->output = state->output; // Use the same output stream

  size_t start = state->scopes.count > 0 ? state->scopes.items[0] : 0;
  for (size_t i = start; i < state->values.count; ++i) {
    set_value(newState, state->values.items[i].name,
              state->values.items[i].value);
  }

  const char *input = stringVal->data.stringValue;
  Node *rootNode = tokenize(&input, input);

  Value *result = NULL;
  while (rootNode != NULL) {
    result = evaluate_node(newState, rootNode, funcData, arg);
    rootNode = rootNode->next; // Move to the next node
  }

  free_state(newState); // Free the temporary state
  return result;        // Return the result of the evaluation
}

static Value *convert_to_string(State *state, Node *args,
                                struct FunctionData *funcData, void *arg) {
  Value *val = get_value(state, "value");
  if (val == NULL) {
    error(ErrorType_NoValueProvided);
  }

  Value *result = (Value *)malloc(sizeof(Value));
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
    result->data.stringValue =
        (string)val->data.ptrValue; // Assuming the pointer is a string
    break;
  case TYPE_list: {
    struct {
      size_t count;
      size_t capacity;
      char *items;
    } buffer = {0};
    da_append(&buffer, '(');
    for (size_t i = 0; i < val->data.listValue->count; ++i) {
      Value *item = val->data.listValue->items[i];
      char *localBuffer = NULL;
      size_t bufferSize = 0;
      FILE *tempStream = open_memstream(&localBuffer, &bufferSize);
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
    fprintf(stderr, "Error: Cannot convert type %s to string\n",
            value_type_to_string[val->type]);
    error(ErrorType_TypeMismatch);
  }
  return result;
}

static Value *convert_to_id(State *state, Node *args,
                            struct FunctionData *funcData, void *arg) {
  Value *val = get_value(state, "value");
  if (val == NULL) {
    error(ErrorType_NoValueProvided);
  }

  Value *result = (Value *)malloc(sizeof(Value));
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

static Value *get_type_of(State *state, Node *args,
                          struct FunctionData *funcData, void *arg) {
  Value *val = get_value(state, "value");
  if (val == NULL) {
    error(ErrorType_NoValueProvided);
  }

  Value *result = (Value *)malloc(sizeof(Value));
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
    case TYPE_nil:
    result->data.stringValue = strdup("any");
    break;
  default:
    fprintf(stderr, "Error: Unknown type %d\n", val->type);
    free_value(result);
    assert(0 && "Unknown type");
  }
  return result;
}

static Value *convert_to_ptr(State *state, Node *args,
                             struct FunctionData *funcData, void *arg) {
  Value *val = get_value(state, "value");
  if (val == NULL) {
    error(ErrorType_NoValueProvided);
  }

  Value *result = (Value *)malloc(sizeof(Value));
  result->type = TYPE_ptr;

  switch (val->type) {
  case TYPE_i8:
    result->data.ptrValue = (ptr)(intptr_t)val->data.i8Value;
    break;
  case TYPE_i16:
    result->data.ptrValue = (ptr)(intptr_t)val->data.i16Value;
    break;
  case TYPE_i32:
    result->data.ptrValue = (ptr)(intptr_t)val->data.i32Value;
    break;
  case TYPE_i64:
    result->data.ptrValue = (ptr)(intptr_t)val->data.i64Value;
    break;
  case TYPE_u8:
    result->data.ptrValue = (ptr)(uintptr_t)val->data.u8Value;
    break;
  case TYPE_u16:
    result->data.ptrValue = (ptr)(uintptr_t)val->data.u16Value;
    break;
  case TYPE_u32:
    result->data.ptrValue = (ptr)(uintptr_t)val->data.u32Value;
    break;
  case TYPE_u64:
    result->data.ptrValue = (ptr)(uintptr_t)val->data.u64Value;
    break;
  case TYPE_ptr:
    result->data.ptrValue = val->data.ptrValue;
    break;
  case TYPE_string:
    result->data.ptrValue = (ptr)val->data.stringValue;
    break;
  default:
    free_value(result);
    error(ErrorType_TypeMismatch);
  }
  return result;
}

static Value *exit_program(State *state, Node *args,
                           struct FunctionData *funcData, void *arg) {
  Value *exitCodeValue = get_value(state, "exit_code");
  if (exitCodeValue == NULL) {
    error(ErrorType_NoValueProvided);
  }
  exit(convert_to_i32(exitCodeValue));
}

static Value *is_list_empty(State *state, Node *args,
                            struct FunctionData *funcData, void *arg) {
  Value *listVal = ensure_type(get_value(state, "list"), TYPE_list);

  Value *result = (Value *)malloc(sizeof(Value));
  result->type = TYPE_i8; // Using i8 type to represent boolean (0 or 1)
  result->data.i8Value =
      (listVal->data.listValue == NULL ||
       listVal->data.listValue->items == NULL ||
       listVal->data.listValue->count == 0)
          ? 1
          : 0; // Return 1 if the list is empty, otherwise return 0
  return result;
}

static Value *list_head(State *state, Node *args, struct FunctionData *funcData,
                        void *arg) {
  Value *listVal = ensure_type(get_value(state, "list"), TYPE_list);
  if (listVal->data.listValue == NULL ||
      listVal->data.listValue->items == NULL ||
      listVal->data.listValue->count == 0) {
    error(ErrorType_InvalidArgument); // Cannot get head of an empty list
  }

  return listVal->data.listValue->items[0]; // Return the first item of the list
}

static Value *list_tail(State *state, Node *args, struct FunctionData *funcData,
                        void *arg) {
  Value *listVal = ensure_type(get_value(state, "list"), TYPE_list);
  if (listVal->data.listValue == NULL ||
      listVal->data.listValue->items == NULL ||
      listVal->data.listValue->count == 0) {
    error(ErrorType_InvalidArgument); // Cannot get tail of an empty list
  }

  Value *tailList = (Value *)malloc(sizeof(Value));
  tailList->type = TYPE_list;
  tailList->data.listValue = create_list();
  tailList->data.listValue->count = listVal->data.listValue->count - 1;
  tailList->data.listValue->capacity = listVal->data.listValue->capacity - 1;
  tailList->data.listValue->items =
      (Value **)realloc(tailList->data.listValue->items,
                        tailList->data.listValue->capacity * sizeof(Value *));

  for (size_t i = 1; i < listVal->data.listValue->count; ++i) {
    tailList->data.listValue->items[i - 1] =
        listVal->data.listValue->items[i]; // Copy items from index 1 to the end
  }

  return tailList; // Return the new list containing the tail
}

static Value *list_length(State *state, Node *args,
                          struct FunctionData *funcData, void *arg) {
  Value *listVal = ensure_type(get_value(state, "list"), TYPE_list);

  if (listVal->data.listValue == NULL) {
    error(ErrorType_InvalidArgument); // Cannot get length of a NULL list
  }

  Value *result = (Value *)malloc(sizeof(Value));
  result->type = TYPE_i64; // Using i64 type to represent the length of the list
  result->data.i64Value = (i64)listVal->data.listValue->count; // Return the count of items in the list
  return result;
}

static Value *list_append(State *state, Node *args,
                          struct FunctionData *funcData, void *arg) {
  Value *listVal = ensure_type(get_value(state, "list"), TYPE_list);
  Value *newItem = get_value(state, "item");

  if (listVal->data.listValue == NULL) {
    listVal->data.listValue =
        create_list(); // Create a new list if it doesn't exist
  }

  da_append(listVal->data.listValue,
            newItem); // Append the new item to the list
  return listVal;     // Return the modified list
}

static Value *list_prepend(State *state, Node *args,
                           struct FunctionData *funcData, void *arg) {
  Value *listVal = ensure_type(get_value(state, "list"), TYPE_list);
  Value *newItem = get_value(state, "item");

  if (listVal->data.listValue == NULL) {
    listVal->data.listValue =
        create_list(); // Create a new list if it doesn't exist
  }

  da_append(listVal->data.listValue,
            NULL); // Increase the size of the list by one
  // Shift existing items to the right to make space for the new item at the
  // front
  memmove(&listVal->data.listValue->items[1],
          &listVal->data.listValue->items[0],
          (listVal->data.listValue->count - 1) * sizeof(Value *));
  listVal->data.listValue->items[0] =
      newItem; // Insert the new item at the front of the list

  return listVal; // Return the modified list
}

static Value *list_get(State *state, Node *args, struct FunctionData *funcData,
                       void *arg) {
  Value *listVal = ensure_type(get_value(state, "list"), TYPE_list);
  Value *indexVal = ensure_number(get_value(state, "index"));

  u64 index = convert_to_u64(indexVal);

  if (index < 0 || index >= listVal->data.listValue->count) {
    error(ErrorType_InvalidArgument); // Index out of bounds
  }

  return listVal->data.listValue
      ->items[index]; // Return the item at the specified index
}

static Value *list_set(State *state, Node *args, struct FunctionData *funcData,
                       void *arg) {
  Value *listVal = ensure_type(get_value(state, "list"), TYPE_list);
  Value *indexVal = ensure_number(get_value(state, "index"));
  Value *newItem = get_value(state, "item");

  u64 index = convert_to_u64(indexVal);

  if (index < 0 || index >= listVal->data.listValue->count) {
    error(ErrorType_InvalidArgument); // Index out of bounds
  }

  listVal->data.listValue->items[index] =
      newItem;    // Set the item at the specified index
  return listVal; // Return the modified list
}

static Value *is_list_function(State *state, Node *args,
                               struct FunctionData *funcData, void *arg) {
  Value *val = get_value(state, "value");

  Value *result = (Value *)malloc(sizeof(Value));
  result->type = TYPE_i8; // Using INTEGER type to represent boolean (0 or 1)
  result->data.i8Value =
      (val != NULL && val->type == TYPE_list)
          ? 1
          : 0; // Return 1 if the value is a list, otherwise return 0
  return result;
}

Value* create_id_value_from_type(enum ValueType type) {
    switch (type) {
        case TYPE_i8: return create_id_value("i8");
        case TYPE_i16: return create_id_value("i16");
        case TYPE_i32: return create_id_value("i32");
        case TYPE_i64: return create_id_value("i64");
        case TYPE_u8: return create_id_value("u8");
        case TYPE_u16: return create_id_value("u16");
        case TYPE_u32: return create_id_value("u32");
        case TYPE_u64: return create_id_value("u64");
        case TYPE_f32: return create_id_value("f32");
        case TYPE_f64: return create_id_value("f64");
        case TYPE_ptr: return create_id_value("ptr");
        case TYPE_list: return create_id_value("list");
        case TYPE_string: return create_id_value("string");
        case TYPE_id: return create_id_value("id");
        case TYPE_invokable: return create_id_value("invokable");
        case TYPE_nil: return NULL; // allow any type
        default:
            error(ErrorType_InvalidArgument); // Unsupported type
    }
}

// format : (name1, type1, name2, type2, ..., nameN, typeN)
struct FunctionData *create_arguments(size_t num, ...) {
  va_list args;
  va_start(args, num);

  struct FunctionData *funcData = (struct FunctionData *)malloc(sizeof(struct FunctionData));
  if (!funcData) {
    va_end(args);
    return NULL; // Memory allocation failed
  }

  funcData->args = (struct Arguments){0};
  funcData->body = NULL; // Body does not need to be set here, as this function
                         // is only for creating argument lists

  for (size_t i = 0; i < num; ++i) {
    char* name = va_arg(args, char *);
    enum ValueType type = va_arg(args, enum ValueType);
    struct Argument argument;
    argument.name = name;
    argument.type = type;
    da_append(&funcData->args, argument);
  }
  
  va_end(args);
  return funcData;
}

static void *ffi_find_function(const char *name) {
  // returns a pointer to the function if found, otherwise NULL
#if defined(_WIN32) || defined(_WIN64)
  HMODULE handle = GetModuleHandle(NULL);
  if (!handle) {
    return NULL;
  }
  FARPROC funcPtr = GetProcAddress(handle, name);
  return (void *)funcPtr; // Return the function pointer
#else
  void *funcPtr = dlsym(RTLD_DEFAULT, name);
  return funcPtr; // Return the function pointer
#endif
}

void *load_library(const char *libName) {
#if defined(_WIN32) || defined(_WIN64)
  HMODULE libHandle = LoadLibraryA(libName);
  if (!libHandle) {
    error(ErrorType_InvalidArgument); // Failed to load library
  }
  return (void *)libHandle;
#else
  void *libHandle = dlopen(libName, RTLD_GLOBAL | RTLD_NOW);
  if (!libHandle) {
    error(ErrorType_InvalidArgument); // Failed to load library
  }
  return libHandle;
#endif
}

static Value *ffi_load_library(State *state, Node *args,
                               struct FunctionData *funcData, void *arg) {
  Value *libNameValue =
      ensure_type(get_value(state, "library_name"), TYPE_string);
  const char *libName = libNameValue->data.stringValue;
  return create_ptr_value(
      load_library(libName)); // Return the library handle as an integer value
}

Value *ffi_convert_to_cstring(State *state, Node *args,
                              struct FunctionData *funcData, void *arg) {
  Value *stringValue = ensure_type(get_value(state, "value"), TYPE_string);
  const char *cString = stringValue->data.stringValue;

  // Allocate memory for the C string and copy the contents
  char *cStringCopy = (char *)malloc(strlen(cString) + 1);
  if (cStringCopy == NULL) {
    error(ErrorType_MemoryAllocationFailed); // Handle memory allocation failure
  }
  strcpy(cStringCopy, cString);

  return create_ptr_value((void *)cStringCopy); // Return the pointer to the C
                                                // string as an integer value
}

struct ffi_call_data {
  void *funcPtr;
  enum ValueType returnType;
  enum ValueType *fixedArgTypes; // Array of fixed argument types
  unsigned int fixedArgCount; // Number of fixed arguments
  const char *funcName; // Store the function name for debugging
  bool isVariadic; // Flag to indicate if the function is variadic
};

#define assert_type(value, expectedType, ffidata, argIndex)                    \
  _assert_type(value, expectedType, __FILE__, __LINE__, (ffidata)->funcName,   \
               argIndex)
void _assert_type(Value *value, ffi_type *expectedType, const char *file,
                  int line, const char *funcName, int argIndex) {
  if (value == NULL) {
    printf("%s:%d: Value is NULL\n", file, line); // Debugging output
    error(ErrorType_InvalidArgument);             // Value is NULL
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
      printf("%s:%d: Type mismatch: expected integer, got %s\n", file, line,
             value_type_to_string[value->type]); // Debugging output
      error(ErrorType_TypeMismatch);             // Expected an integer type
    }
    break;
  case FFI_TYPE_FLOAT:
  case FFI_TYPE_DOUBLE:
    if (!is_float(value->type)) {
      printf("%s:%d: Type mismatch: expected FLOAT, got %s\n", file, line,
             value_type_to_string[value->type]); // Debugging output
      error(ErrorType_TypeMismatch);             // Expected a float type
    }
    break;
  case FFI_TYPE_POINTER:
    if (!is_pointer(value->type) && !is_string(value->type)) {
      printf("%s:%d: Type mismatch: expected INTEGER (pointer), got %s\n", file,
             line, value_type_to_string[value->type]); // Debugging output
      error(ErrorType_TypeMismatch); // Expected an integer type representing a
                                     // pointer
    }
    break;
  case FFI_TYPE_VOID:
    // No value is expected for void return type, so no check is needed
    break;
  default:
    fprintf(stderr, "%s:%d: Unsupported ffi_type: %d\n", file, line,
            expectedType->type);      // Debugging output
    error(ErrorType_InvalidArgument); // Unsupported ffi_type
  }
}

void* convert_value_to_c(Value *value, ffi_type *expectedType) {
  void* argCopy = NULL;
  if (expectedType == &ffi_type_uint8) {
      argCopy = malloc(sizeof(uint8_t));
      *(uint8_t*) argCopy = convert_to_u8(value); // Convert to uint8_t
      return argCopy; // Return the pointer to the allocated memory
    } else if (expectedType == &ffi_type_sint8) {
      argCopy = malloc(sizeof(int8_t));
      *(int8_t*) argCopy = convert_to_i8(value); // Convert to int8_t
      return argCopy; // Return the pointer to the allocated memory
    } else if (expectedType == &ffi_type_uint16) {
      argCopy = malloc(sizeof(uint16_t));
      *(uint16_t*) argCopy = convert_to_u16(value); // Convert to uint16_t
      return argCopy; // Return the pointer to the allocated memory
    } else if (expectedType == &ffi_type_sint16) {
      argCopy = malloc(sizeof(int16_t));
      *(int16_t*) argCopy = convert_to_i16(value); // Convert to int16_t
      return argCopy; // Return the pointer to the allocated memory
    } else if (expectedType == &ffi_type_uint32) {
      argCopy = malloc(sizeof(uint32_t));
      *(uint32_t*) argCopy = convert_to_u32(value); // Convert to uint32_t
      return argCopy; // Return the pointer to the allocated memory
    } else if (expectedType == &ffi_type_sint32) {
      argCopy = malloc(sizeof(int32_t));
      *(int32_t*) argCopy = convert_to_i32(value); // Convert to int32_t
      return argCopy; // Return the pointer to the allocated memory
    } else if (expectedType == &ffi_type_uint64) {
      argCopy = malloc(sizeof(uint64_t));
      *(uint64_t*) argCopy = convert_to_u64(value); // Convert to uint64_t
      return argCopy; // Return the pointer to the allocated memory
    } else if (expectedType == &ffi_type_sint64) {
      argCopy = malloc(sizeof(int64_t));
      *(int64_t*) argCopy = convert_to_i64(value); // Convert to int64_t
      return argCopy; // Return the pointer to the allocated memory
    } else if (expectedType == &ffi_type_float) {
      argCopy = malloc(sizeof(float));
      *(float*) argCopy = convert_to_f32(value); // Convert to float
      return argCopy; // Return the pointer to the allocated memory
    } else if (expectedType == &ffi_type_double) {
      argCopy = malloc(sizeof(double));
      *(double*) argCopy = convert_to_f64(value); // Convert to double
      return argCopy; // Return the pointer to the allocated memory
    } else if (expectedType == &ffi_type_pointer) {
      argCopy = malloc(sizeof(void *));
      *(void**) argCopy = value->data.ptrValue; // Assuming the argument is a pointer
    } else {
      error(ErrorType_InvalidArgument); // Unsupported argument type
    }
    return argCopy;
  }

static ffi_type *get_ffi_type(enum ValueType typeName, bool doVariadicPromotion) {
    static ffi_type* map[] = {
        [TYPE_i8] = &ffi_type_sint8,
        [TYPE_i16] = &ffi_type_sint16,
        [TYPE_i32] = &ffi_type_sint32,
        [TYPE_i64] = &ffi_type_sint64,
        [TYPE_u8] = &ffi_type_uint8,
        [TYPE_u16] = &ffi_type_uint16,
        [TYPE_u32] = &ffi_type_uint32,
        [TYPE_u64] = &ffi_type_uint64,
        [TYPE_f32] = &ffi_type_float,
        [TYPE_f64] = &ffi_type_double,
        [TYPE_ptr] = &ffi_type_pointer,
        [TYPE_string] = &ffi_type_pointer,
        [TYPE_nil] = &ffi_type_void,
        [TYPE_list] = NULL,
        [TYPE_id] = NULL,
        [TYPE_invokable] = NULL,
        [TYPE_c_varargs] = NULL
    };
    static ffi_type* map_for_variadic[] = {
        [TYPE_i8] = &ffi_type_sint32,
        [TYPE_i16] = &ffi_type_sint32,
        [TYPE_i32] = &ffi_type_sint32,
        [TYPE_i64] = &ffi_type_sint64,
        [TYPE_u8] = &ffi_type_uint32,
        [TYPE_u16] = &ffi_type_uint32,
        [TYPE_u32] = &ffi_type_uint32,
        [TYPE_u64] = &ffi_type_uint64,
        [TYPE_f32] = &ffi_type_double,
        [TYPE_f64] = &ffi_type_double,
        [TYPE_ptr] = &ffi_type_pointer,
        [TYPE_string] = &ffi_type_pointer,
        [TYPE_nil] = &ffi_type_void,
        [TYPE_list] = NULL,
        [TYPE_id] = NULL,
        [TYPE_invokable] = NULL,
        [TYPE_c_varargs] = NULL
    };

    if (doVariadicPromotion) {
        return map_for_variadic[typeName];
    }
    return map[typeName];
}

Value *ffi_call_function(State *state, Node *args,
                         struct FunctionData *funcData, void *arg) {
  struct ffi_call_data *callData = (struct ffi_call_data *)arg;
  void *funcPtr = callData->funcPtr;
  enum ValueType returnType = callData->returnType;
  enum ValueType *fixedArgTypes = callData->fixedArgTypes;
  unsigned int fixedArgCount = callData->fixedArgCount;
  bool hasVariadicArgs = callData->isVariadic;

  struct {
    size_t count;
    size_t capacity;
    void** items;
  } argArray = {0};

  struct {
    size_t count;
    size_t capacity;
    ffi_type **items;
  } argTypes = {0};

  for (size_t i = 0; i < fixedArgCount; ++i) {
    Node *currentArgNode = args;
    if (currentArgNode == NULL) {
      error(ErrorType_InsufficientArguments); // Not enough arguments provided
    }
    Value *argValue =
        evaluate_node(state, currentArgNode, NULL,
                      NULL); // Evaluate the argument node to get its value
    if (argValue == NULL) {
      fprintf(stderr, "Argument %zu evaluation returned NULL\n",
              i);                       // Debugging output
      error(ErrorType_InvalidArgument); // Argument evaluation failed
    }
    args = args->next; // Move to the next argument node

    ffi_type *expectedType = get_ffi_type(fixedArgTypes[i], false);

    assert_type(argValue, expectedType, callData,
                i); // Ensure the argument type matches the expected ffi_type
    void* cValue = convert_value_to_c(argValue, expectedType);

    if (cValue == NULL) {
      fprintf(stderr, "Argument %zu conversion to C failed\n", i); // Debugging output
      fprintf(stderr, "Argument %zu has unsupported type: %s\n", i,
              value_type_to_string[argValue->type]); // Debugging output
      error(ErrorType_InvalidArgument); // Argument conversion failed
    }

    da_append(&argArray, cValue); // Store the converted argument for later use
    da_append(&argTypes, expectedType); // Store the ffi_type for later use
  }

  Node *currentArgNode = args;
  for (size_t i = fixedArgCount; currentArgNode != NULL; currentArgNode = currentArgNode->next, ++i) {
    if (currentArgNode == NULL) {
      free(argArray.items);
      error(ErrorType_InsufficientArguments); // Not enough arguments provided
    }
    Value *argValue =
        evaluate_node(state, currentArgNode, NULL,
                      NULL); // Evaluate the argument node to get its value
    if (argValue == NULL) {
      free(argArray.items);
      fprintf(stderr, "Argument %zu evaluation returned NULL\n",
              i);                       // Debugging output
      error(ErrorType_InvalidArgument); // Argument evaluation failed
    }
    args = args->next; // Move to the next argument node

    ffi_type *argType = get_ffi_type(argValue->type, true); // Get the ffi_type for the argument, considering variadic promotion
    if (argType == NULL) {
      free(argArray.items);
      fprintf(stderr, "Argument %zu has unsupported type: %s\n", i,
              value_type_to_string[argValue->type]); // Debugging output
      error(ErrorType_InvalidArgument); // Unsupported argument type
    }
    void* cValue = convert_value_to_c(argValue, argType);
    if (cValue == NULL) {
      free(argArray.items);
      fprintf(stderr, "Argument %zu conversion to C failed\n", i); // Debugging output
      fprintf(stderr, "Argument %zu has unsupported type: %s\n", i,
              value_type_to_string[argValue->type]); // Debugging output
      error(ErrorType_InvalidArgument); // Argument conversion failed
    }
    da_append(&argArray, cValue); // Store the converted argument for later use
    da_append(&argTypes, argType); // Store the ffi_type for later use
  }

  ffi_type* returnTypeFFI = get_ffi_type(returnType, false);
  if (returnTypeFFI == NULL) {
    fprintf(stderr, "Unsupported return type: %s\n",
            value_type_to_string[returnType]); // Debugging output
    error(ErrorType_InvalidArgument); // Unsupported return type
  }

  void *returnValue = NULL;
  if (returnTypeFFI != &ffi_type_void) {
      returnValue = malloc(returnTypeFFI->size); // Allocate memory for the return value
    }
    // printf("Return value: %p\n", returnValue); // Debugging output
    
  ffi_cif cif;

  if (hasVariadicArgs) {
    ffi_status prepStatus = ffi_prep_cif_var(&cif, FFI_DEFAULT_ABI, fixedArgCount,
                                         argArray.count, returnTypeFFI,
                                         argTypes.items);
    if (prepStatus != FFI_OK) {
      fprintf(stderr, "ffi_prep_cif_var failed with status: %d\n", prepStatus); // Debugging output
      error(ErrorType_InvalidArgument); // Handle ffi_prep_cif_var failure
    }
  } else {
    ffi_status prepStatus = ffi_prep_cif(&cif, FFI_DEFAULT_ABI, argArray.count, returnTypeFFI,
                                     argTypes.items);
    if (prepStatus != FFI_OK) {
      fprintf(stderr, "ffi_prep_cif failed with status: %d\n", prepStatus); // Debugging output
      error(ErrorType_InvalidArgument); // Handle ffi_prep_cif failure
    }
  }

  ffi_call(&cif, funcPtr, returnValue,
           (void **)argArray.items); // Call the function with the prepared arguments

  Value *result = NULL;
  if (returnTypeFFI == &ffi_type_void) {
    Value *nil();
    result = nil();
  } else if (returnTypeFFI == &ffi_type_uint8) {
    result = create_u8_value(*(uint8_t *)returnValue);
  } else if (returnTypeFFI == &ffi_type_sint8) {
    result = create_i8_value(*(int8_t *)returnValue);
  } else if (returnTypeFFI == &ffi_type_uint16) {
    result = create_u16_value(*(uint16_t *)returnValue);
  } else if (returnTypeFFI == &ffi_type_sint16) {
    result = create_i16_value(*(int16_t *)returnValue);
  } else if (returnTypeFFI == &ffi_type_uint32) {
    result = create_u32_value(*(uint32_t *)returnValue);
  } else if (returnTypeFFI == &ffi_type_sint32) {
    result = create_i32_value(*(int32_t *)returnValue);
  } else if (returnTypeFFI == &ffi_type_uint64) {
    result = create_u64_value(*(uint64_t *)returnValue);
  } else if (returnTypeFFI == &ffi_type_sint64) {
    result = create_i64_value(*(int64_t *)returnValue);
  } else if (returnTypeFFI == &ffi_type_float) {
    result = create_f32_value(*(float *)returnValue);
  } else if (returnTypeFFI == &ffi_type_double) {
    result = create_f64_value(*(double *)returnValue);
  } else if (returnTypeFFI == &ffi_type_pointer) {
    result = create_ptr_value(*(void **)returnValue);
  } else {
    error(ErrorType_InvalidArgument); // Unsupported return type
  }

//   printf("Function '%s' returned value of type '%s'\n", callData->funcName,
//          value_type_to_string[result->type]); // Debugging output
//   print_to(result, stdout); // Print the result to stdout for debugging
//   putchar(10);

  return result; // Return the result of the function call
}

Value *ffi_bind_function(State *state, Node *args,
                         struct FunctionData *funcData, void *arg) {
  Node *nameNode = args;

  Value *nameValue =
      ensure_type(evaluate_node(state, nameNode, NULL, NULL), TYPE_id);
  struct Arguments arguments = {0};
  enum ValueType returnType = TYPE_nil; // Default to nil, meaning no return type specified

  if (nameNode->next != NULL) {
    Node *argTypesNode = nameNode->next;

    if (argTypesNode->type == NODE_EXPRESSION) { // argument types specified
      
      arguments = parse_args(argTypesNode, state, funcData, arg);
      if (argTypesNode->next != NULL) { // return type specified
        Node *returnTypeNode = argTypesNode->next;
        Value* returnTypeValue = ensure_type(
            evaluate_node(state, returnTypeNode, NULL, NULL), TYPE_id);
        returnType = returnTypeValue ? id_to_type(returnTypeValue->data.idValue) : TYPE_nil;
      }

    } else if (argTypesNode->type == NODE_ID) { // no argument types specified,
                                                // this is the return type
      Value *returnTypeValue = ensure_type(evaluate_node(state, argTypesNode, NULL, NULL), TYPE_id);
      returnType = returnTypeValue ? id_to_type(returnTypeValue->data.idValue) : TYPE_nil;
    } else {
      error(ErrorType_InvalidArgument); // Invalid argument types
    }
  }

  // Find the function by name
  void *funcPtr = ffi_find_function(nameValue->data.idValue);
  if (funcPtr == NULL) {
    fprintf(stderr, "Function '%s' not found.\n", nameValue->data.idValue); // Debugging output
    error(ErrorType_InvalidArgument); // Function not found
  }

  // Prepare the call interface
  size_t argCount = arguments.count;
  enum ValueType *argTypes = NULL;
  if (argCount > 0) {
    argTypes = (enum ValueType *)malloc(sizeof(enum ValueType) * argCount);
    if (argTypes == NULL) {
      error(
          ErrorType_MemoryAllocationFailed); // Handle memory allocation failure
    }
  }

  bool isVarArgs = false; // Flag to indicate if the function has variable arguments

  size_t actualArgCount = 0; // Count of non-string argument types
  for (size_t i = 0; i < argCount; ++i) {
    enum ValueType argTypeValue = arguments.items[i].type;
    if (argTypeValue == TYPE_c_varargs) {
      isVarArgs = true; // Mark that variable arguments are present
      break; // Stop processing further argument types
    }
    argTypes[actualArgCount] = argTypeValue;
    actualArgCount++;
  }
  
  // printf("Binding function '%s' with %zu arguments and return type '%s'\n",
  //        nameValue->data.idValue, actualArgCount,
  //        value_type_to_string[returnType]); // Debugging output
  // for (size_t i = 0; i < actualArgCount; ++i) {
  //   printf("Argument %zu: type '%s'\n", i,
  //          value_type_to_string[argTypes[i]]); // Debugging output
  // }

  struct ffi_call_data *callData = (struct ffi_call_data *)malloc(sizeof(struct ffi_call_data));
  callData->funcPtr = funcPtr;
  callData->returnType = returnType;
  callData->fixedArgTypes = argTypes;
  callData->fixedArgCount = actualArgCount;
  callData->isVariadic = isVarArgs;
  callData->funcName =
      strdup(nameValue->data.idValue); // Store the function name for debugging

  Value *invokableValue = create_invokable_value(
      create_invokable(ffi_call_function, NULL,
                       callData)); // Create an invokable value that can be
                                   // called with the prepared call data

  exit_scope(state); // Exit the current scope to avoid leaking variables
  set_value(state, nameValue->data.idValue,
            invokableValue); // Bind the invokable value to the function name in
                             // the current state
  enter_scope(state);        // Re-enter the scope to continue execution

  return invokableValue; // Return the invokable value representing the bound
                         // function
}

static char *file_data(const char *filename) {
  FILE *file = fopen(filename, "rb");
  if (!file) {
    return NULL; // File not found or could not be opened
  }

  fseek(file, 0, SEEK_END);
  long length = ftell(file);
  fseek(file, 0, SEEK_SET);

  char *buffer = (char *)malloc(length + 1);
  if (!buffer) {
    fclose(file);
    error(ErrorType_MemoryAllocationFailed); // Memory allocation failed
  }

  fread(buffer, 1, length, file);
  buffer[length] = '\0'; // Null-terminate the string
  fclose(file);

  return buffer; // Return the file data as a string
}

static Value *import_module(State *state, Node *args,
                            struct FunctionData *funcData, void *arg) {
  Value *moduleNameValue =
      ensure_type(get_value(state, "module_name"), TYPE_string);
  const char *moduleName = moduleNameValue->data.stringValue;

  char *moduleData = NULL;
  for (size_t i = 0; i < state->libraryPaths.count; ++i) {
    const char *libPath = state->libraryPaths.items[i];
    size_t pathLength = strlen(libPath) + strlen(moduleName) + 7;
    char *tempPath = (char *)malloc(pathLength);
    snprintf(tempPath, pathLength, "%s/%s.claw", libPath, moduleName);

    char *data = file_data(tempPath);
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

  const char *input = moduleData;
  Node *rootNode = tokenize(&input, input);
  Value *result = NULL;
  while (rootNode != NULL) {
    result = evaluate_node(state, rootNode, funcData, arg);
    rootNode = rootNode->next; // Move to the next node
  }

  free(moduleData); // Free the module data after evaluation
  return result;    // Return the result of the module evaluation
}

static char *format(char *fmt, ...) {
  va_list args;
  va_start(args, fmt);
  size_t size = vsnprintf(NULL, 0, fmt, args) +
                1; // Get the size needed for the formatted string
  va_end(args);

  char *buffer = (char *)malloc(size);
  if (!buffer) {
    error(ErrorType_MemoryAllocationFailed); // Memory allocation failed
  }

  va_start(args, fmt);
  vsnprintf(buffer, size, fmt, args); // Format the string into the buffer
  va_end(args);

  return buffer; // Return the formatted string
}

Value *operator(State *state, Node *args, struct FunctionData *funcData,
                void *arg) {
  Node *lhs = args;
  Node *rhs = args->next;
  const char *operatorSymbol = (const char *)arg;

  int operatorType = get_operation(operatorSymbol);
  if (operatorType == -1) {
    error(ErrorType_InvalidArgument); // Invalid operator symbol
  }

  return evaluate_operation(
      operatorType, state, lhs,
      rhs); // Evaluate the operator with the given operands
}

Value *convert_types(State *state, Node *args, struct FunctionData *funcData,
                     void *arg) {
  Value *value = get_value(state, "value");
  enum ValueType targetType = (enum ValueType)arg;

  return convert_to(
      value, targetType); // Convert the value to the specified target type
}

State *create_state() {
  State *state = (State *)malloc(sizeof(State));
  memset(state, 0, sizeof(State)); // Initialize the state to zero

  state->output = stdout; // Default output stream

  da_append(&state->libraryPaths,
            "."); // Add the current directory to the library paths
  da_append(&state->libraryPaths,
            "./lib"); // Add the ./lib directory to the library paths
  da_append(&state->libraryPaths,
            format("%s/.claw/libs",
                   getenv("HOME"))); // Add the user's home lib directory to the
                                     // library paths

  enter_scope(state); // Start with an initial scope

  // Initialize the state with some built-in functions
  set_value(state, "defun", create_invokable_value(create_invokable(defun, NULL, NULL)));
  set_value(state, "list", create_invokable_value(create_invokable(make_list, NULL, NULL)));
  set_value(state, "if", create_invokable_value(create_invokable(logic_if, NULL, NULL)));
  set_value(state, "while", create_invokable_value(create_invokable(logic_while, NULL, NULL)));
  set_value(state, "for", create_invokable_value(create_invokable(logic_for, NULL, NULL)));
  set_value(state, "lambda", create_invokable_value(create_invokable(lambda, NULL, NULL)));

  set_value(state, "print", create_invokable_value(create_invokable(print_value, create_arguments(1, "value", TYPE_nil), NULL)));
  set_value(state, "read", create_invokable_value(create_invokable(read_value, create_arguments(1, "prompt", TYPE_string), NULL)));
  set_value(state, "set", create_invokable_value(create_invokable(set_value_internal, create_arguments(2, "name", TYPE_id, "value", TYPE_nil), NULL)));
  set_value(state, "get", create_invokable_value(create_invokable(get_value_internal, create_arguments(1, "name", TYPE_id), NULL)));
  set_value(state, "set-ptr", create_invokable_value(create_invokable(set_ptr, create_arguments(3, "ptr", TYPE_ptr, "type", TYPE_id, "value", TYPE_nil), NULL)));
  set_value(state, "get-ptr", create_invokable_value(create_invokable(get_ptr, create_arguments(2, "ptr", TYPE_ptr, "type", TYPE_id), NULL)));
  set_value(state, "+", create_invokable_value(create_invokable(operator, NULL, "+")));
  set_value(state, "-", create_invokable_value(create_invokable(operator, NULL, "-")));
  set_value(state, "*", create_invokable_value(create_invokable(operator, NULL, "*")));
  set_value(state, "/", create_invokable_value(create_invokable(operator, NULL, "/")));
  set_value(state, "%", create_invokable_value(create_invokable(operator, NULL, "%")));
  set_value(state, "eq", create_invokable_value(create_invokable(operator, NULL, "==")));
  set_value(state, "ne", create_invokable_value(create_invokable(operator, NULL, "!=")));
  set_value(state, "gt", create_invokable_value(create_invokable(operator, NULL, ">")));
  set_value(state, "lt", create_invokable_value(create_invokable(operator, NULL, "<")));
  set_value(state, "ge", create_invokable_value(create_invokable(operator, NULL, ">=")));
  set_value(state, "le", create_invokable_value(create_invokable(operator, NULL, "<=")));
  set_value(state, "and", create_invokable_value(create_invokable(operator, NULL, "and")));
  set_value(state, "or", create_invokable_value(create_invokable(operator, NULL, "or")));
  set_value(state, "not", create_invokable_value(create_invokable(operator, NULL, "not")));
  set_value(state, "eval", create_invokable_value(create_invokable(eval, create_arguments(1, "code", TYPE_string), NULL)));
  set_value(state, "exit", create_invokable_value(create_invokable(exit_program, create_arguments(1, "exit_code", TYPE_i32), NULL)));

  set_value(state, "true", create_i8_value(1));
  set_value(state, "false", create_i8_value(0));
  Value *nil();
  set_value(state, "nil", nil());
  set_value(state, "list-empty", make_list(state, NULL, NULL, NULL));
  set_value(state, "list-empty?", create_invokable_value(create_invokable(is_list_empty, create_arguments(1, "list", TYPE_list), NULL)));
  set_value(state, "list-head", create_invokable_value(create_invokable(list_head, create_arguments(1, "list", TYPE_list), NULL)));
  set_value(state, "list-tail", create_invokable_value(create_invokable(list_tail, create_arguments(1, "list", TYPE_list), NULL)));
  set_value(state, "list-length", create_invokable_value(create_invokable(list_length, create_arguments(1, "list", TYPE_list), NULL)));
  set_value(state, "list-append", create_invokable_value(create_invokable(list_append, create_arguments(2, "list", TYPE_list, "item", TYPE_nil), NULL)));
  set_value(state, "list-prepend", create_invokable_value(create_invokable(list_prepend, create_arguments(2, "list", TYPE_list, "item", TYPE_nil), NULL)));
  set_value(state, "list-get", create_invokable_value(create_invokable(list_get, create_arguments(2, "list", TYPE_list, "index", TYPE_i64), NULL)));
  set_value(state, "list-set", create_invokable_value(create_invokable(list_set, create_arguments(3, "list", TYPE_list, "index", TYPE_i64, "value", TYPE_nil), NULL)));
  set_value(state, "is-list", create_invokable_value(create_invokable(is_list_function, create_arguments(1, "value"), NULL)));

  set_value(state, "defun-foreign", create_invokable_value(create_invokable(ffi_bind_function, NULL, NULL)));
  set_value(state, "to-cstr", create_invokable_value(create_invokable(ffi_convert_to_cstring, create_arguments(1, "value", TYPE_string), NULL)));
  set_value(state, "load-library", create_invokable_value(create_invokable(ffi_load_library, create_arguments(1, "library_name", TYPE_string), NULL)));

  set_value(state, "import", create_invokable_value(create_invokable(import_module, create_arguments(1, "module_name", TYPE_string), NULL)));

  set_value(state, "i8", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value", TYPE_nil), (void *)TYPE_i8)));
  set_value(state, "u8", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value", TYPE_nil), (void *)TYPE_u8)));
  set_value(state, "i16", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value", TYPE_nil), (void *)TYPE_i16)));
  set_value(state, "u16", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value", TYPE_nil), (void *)TYPE_u16)));
  set_value(state, "i32", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value", TYPE_nil), (void *)TYPE_i32)));
  set_value(state, "u32", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value", TYPE_nil), (void *)TYPE_u32)));
  set_value(state, "i64", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value", TYPE_nil), (void *)TYPE_i64)));
  set_value(state, "u64", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value", TYPE_nil), (void *)TYPE_u64)));
  set_value(state, "f32", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value", TYPE_nil), (void *)TYPE_f32)));
  set_value(state, "f64", create_invokable_value(create_invokable(convert_types, create_arguments(1, "value", TYPE_nil), (void *)TYPE_f64)));
  set_value(state, "ptr", create_invokable_value(create_invokable(convert_to_ptr, create_arguments(1, "value", TYPE_nil), (void *)TYPE_ptr)));
  set_value(state, "string", create_invokable_value(create_invokable(convert_to_string, create_arguments(1, "value", TYPE_nil), (void *)TYPE_string)));
  set_value(state, "id", create_invokable_value(create_invokable(convert_to_id, create_arguments(1, "value", TYPE_nil), (void *)TYPE_id)));
  set_value(state, "type-of", create_invokable_value(create_invokable(get_type_of, create_arguments(1, "value", TYPE_nil), NULL)));

  enter_scope(state); // Start with an initial scope
  return state;
}

void free_state(State *state) {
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
