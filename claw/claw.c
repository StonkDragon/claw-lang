#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ffi.h>

#include "claw-tokenize.h"
#include "claw.h"
#include "claw-type.h"

Value *nil() {
  static Value *nilValue = NULL;
  if (nilValue == NULL) {
    nilValue = (Value *)malloc(sizeof(Value));
    nilValue->type = TYPE_nil;
  }
  return nilValue;
}

invokable create_invokable(InvokableFunction func, struct FunctionData *funcData, void *extraArgument) {
  invokable invokableValue = (invokable) malloc(sizeof(*invokableValue));
  invokableValue->func = func;
  invokableValue->funcData = funcData;
  invokableValue->extraArgument = extraArgument;
  return invokableValue;
}

list create_list() {
  list newList = (list) malloc(sizeof(*newList));
  newList->count = 0;
  newList->capacity = 4; // Initial capacity
  newList->items = (Value **) malloc(newList->capacity * sizeof(Value *));
  return newList;
}

Node *create_integer_node(uint64_t value) {
  Node *node = (Node *)malloc(sizeof(Node));
  node->type = NODE_INTEGER;
  node->value.intValue = value;
  return node;
}

Node *create_string_node(const char *value) {
  Node *node = (Node *)malloc(sizeof(Node));
  node->type = NODE_STRING;
  node->value.strValue = strdup(value);
  return node;
}

Node *create_float_node(double value) {
  Node *node = (Node *)malloc(sizeof(Node));
  node->type = NODE_FLOAT;
  node->value.floatValue = value;
  return node;
}

Node *create_id_node(const char *value) {
  Node *node = (Node *)malloc(sizeof(Node));
  node->type = NODE_ID;
  node->value.idValue = strdup(value);
  return node;
}

Node *create_symbol_node(const char *value) {
  Node *node = (Node *)malloc(sizeof(Node));
  node->type = NODE_SYMBOL;
  node->value.symbolValue = strdup(value);
  return node;
}

void free_node(Node *node) {
  if (node == NULL) {
    return;
  }

  switch (node->type) {
  case NODE_INTEGER:
    break;
  case NODE_FLOAT:
    break;
  case NODE_ID:
    free(node->value.idValue);
    break;
  case NODE_STRING:
    free(node->value.strValue);
    break;
  case NODE_SYMBOL:
    free(node->value.symbolValue);
    break;
  case NODE_EXPRESSION:
    free_node(node->value.expressionValue);
    break;
  default:
    break;
  }

  free(node);
}

Value *evaluate_node(State *state, Node *node, struct FunctionData *funcData,
                     void *extraArgument) {
  if (node == NULL) {
    return NULL;
  }

  Value *result = NULL;

  switch (node->type) {
  case NODE_INTEGER:
    result = create_i64_value(node->value.intValue);
    break;
  case NODE_STRING:
    result = create_string_value(node->value.strValue);
    break;
  case NODE_FLOAT:
    result = create_f64_value(node->value.floatValue);
    break;
  case NODE_ID:
    result = create_id_value(node->value.idValue);
    break;
  case NODE_SYMBOL:
    result = get_value(state, node->value.symbolValue);
    break;
  case NODE_EXPRESSION: {
    Node *current = node->value.expressionValue;
    result = evaluate_expression(state, &current);
    break;
  }
  case NODE_VALUE:
    result = node->value.valueValue;
    break;
  default:
    break;
  }

  return result;
}

Value *evaluate_integer(State *state, Node **node) {
  if (node == NULL || *node == NULL || (*node)->type != NODE_INTEGER) {
    return NULL;
  }
  Value *val = create_i64_value((*node)->value.intValue);
  *node = (*node)->next; // Move to the next node after the integer
  return val;
}

Value *evaluate_string(State *state, Node **node) {
  if (node == NULL || *node == NULL || (*node)->type != NODE_STRING) {
    return NULL;
  }
  Value *val = create_string_value((*node)->value.strValue);
  *node = (*node)->next; // Move to the next node after the string
  return val;
}

Value *evaluate_float(State *state, Node **node) {
  if (node == NULL || *node == NULL || (*node)->type != NODE_FLOAT) {
    return NULL;
  }
  Value *val = create_f64_value((*node)->value.floatValue);
  *node = (*node)->next; // Move to the next node after the float
  return val;
}

Value *evaluate_id(State *state, Node **node) {
  if (node == NULL || *node == NULL || (*node)->type != NODE_ID) {
    return NULL;
  }
  Value *val = create_id_value((*node)->value.idValue);
  *node = (*node)->next; // Move to the next node after the ID
  return val;
}

Value *evaluate_symbol(State *state, Node **node) {
  if (node == NULL || *node == NULL || (*node)->type != NODE_SYMBOL) {
    return NULL;
  }
  // For simplicity, we treat symbols as strings in this example
  Value *val = get_value(state, (*node)->value.symbolValue);
  *node = (*node)->next; // Move to the next node after the symbol
  return val;
}

Value *evaluate_expression(State *state, Node **node) {
  if (node == NULL || *node == NULL) {
    return nil();
  }
  Value *callable = evaluate_node(state, *node, NULL, NULL);

  if (callable != NULL && callable->type == TYPE_invokable && callable->data.invokableValue != NULL) {
    Node *startNode = *node; // Save the starting node for the function call
    *node = (*node)->next;   // Move to the next node after the callable

    if (callable->data.invokableValue->funcData != NULL) {
      // if we have function data, we can set up the arguments in the new scope
      struct FunctionData *funcData = callable->data.invokableValue->funcData;
      Node *argNode = funcData->args;
      if (argNode == NULL || argNode->type != NODE_EXPRESSION) {
        fprintf(stderr,
                "Error: Function arguments are not in an expression node.\n");
        exit(EXIT_FAILURE);
      }
      argNode = argNode->value.expressionValue; // Get the actual argument nodes

      struct {
        size_t count;
        size_t capacity;
        Node **items;
      } argNodes = {0};
      if (argNode != NULL) {
        while (argNode != NULL) { // Limit the number of arguments to the number
                                  // of values provided
          da_append(&argNodes, argNode);
          argNode = argNode->next;
        }
      }

      struct {
        size_t count;
        size_t capacity;
        Value **items;
      } values = {0};

      for (size_t i = 0; i < argNodes.count && *node != NULL; ++i) {
        Value *argValue = evaluate_node(state, *node, NULL, NULL);
        da_append(&values, argValue);
        *node = (*node)->next;
      }

      if (values.count < argNodes.count) {
        Node *newExprNode = (Node *)malloc(sizeof(Node));

        newExprNode->type = NODE_EXPRESSION;
        newExprNode->value.expressionValue =
            startNode; // The body of the function is the original expression
        newExprNode->next = NULL;

        Node *last = newExprNode->value.expressionValue;
        while (last->next != NULL) {
          last = last->next;
        }

        Node *remainingArgs = argNodes.items[values.count];
        while (remainingArgs != NULL) {
          last->next = remainingArgs; // Link the remaining arguments to the new
                                      // expression node
          last = last->next;
          remainingArgs = remainingArgs->next;
        }

        // If there are more expected arguments than provided, we construct a
        // new function data with the remaining arguments and return a new
        // invokable value
        struct FunctionData *create_arguments_from_list(size_t count,
                                                        Node **list);

        struct FunctionData *newFuncData = create_arguments_from_list(
            argNodes.count - values.count, argNodes.items + values.count);
        newFuncData->body =
            newExprNode; // The body of the function is the original expression

        return create_invokable_value(create_invokable(
            &evaluate_node, newFuncData,
            callable->data.invokableValue->extraArgument));
      } else {
        enter_scope(state); // Enter a new scope for the function call
        for (size_t i = 0; i < argNodes.count; ++i) {
          set_value(state, argNodes.items[i]->value.idValue, values.items[i]);
        }
        Value *result = callable->data.invokableValue->func(
            state, funcData->body, callable->data.invokableValue->funcData,
            callable->data.invokableValue->extraArgument);
        exit_scope(state); // Exit the current scope before returning
        return result;
      }
    } else {
      enter_scope(state); // Enter a new scope for the function call
      Value *result = callable->data.invokableValue->func(
          state, *node, callable->data.invokableValue->funcData,
          callable->data.invokableValue->extraArgument);
      exit_scope(state); // Exit the scope after the function call
      return result;
    }
  } else {
    Node* current = (*node)->next; // Move to the next node after the callable
    Value* result = callable; // Start with the callable as the initial result
    while (current != NULL) {
      free_value(result); // Free the previous result to avoid memory leaks
      result = evaluate_node(state, current, NULL, NULL);
      current = current->next;
    }
    return result; // Return the last evaluated result
  }
}

Value *get_value(State *state, const char *name) {
  for (size_t i = 0; i < state->values.count; ++i) {
    if (strcmp(state->values.items[i].name, name) == 0) {
      return state->values.items[i].value;
    }
  }
  return NULL;
}

void set_value(State *state, const char *name, Value *value) {
  for (size_t i = 0; i < state->values.count; ++i) {
    if (strcmp(state->values.items[i].name, name) == 0) {
      state->values.items[i].value = value;
      return;
    }
  }

  // If the identifier does not exist, add it
  struct ValueAndId newId;
  newId.name = strdup(name);
  newId.value = value;
  da_append(&state->values, newId);
}

#define values(_type) _type get_##_type##_value(State *state, const char *name) { \
    return get_##_type##_value_or((state), (name), (_type)0); \
} \
_type get_##_type##_value_or(State *state, const char *name, _type defaultValue) { \
    Value* val = get_value(state, name); \
    if (val == NULL) { \
        return defaultValue; \
    } \
    if (val->type == TYPE_##_type) { \
        return val->data._type##Value; \
    } else { \
        error(ErrorType_TypeMismatch); \
        return (_type){0}; \
    } \
} \
void set_##_type##_value(State *state, const char *name, _type value) { \
    Value* val = (Value*) malloc(sizeof(Value)); \
    val->type = TYPE_##_type; \
    val->data._type##Value = value; \
    set_value(state, name, val); \
}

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
values(list);
values(string);
values(invokable);

struct FunctionData *create_function_data(Node *args[], size_t argCount) {
  struct FunctionData *funcData = malloc(sizeof(struct FunctionData));
  funcData->args = NULL;
  funcData->body = NULL;

  // Link the argument nodes
  for (size_t i = 0; i < argCount; ++i) {
    if (i == 0) {
      funcData->args = args[i];
    } else {
      Node *lastArg = funcData->args;
      while (lastArg->next != NULL) {
        lastArg = lastArg->next;
      }
      lastArg->next = args[i];
    }
  }

  return funcData;
}

void print_node(Node *node, FILE *output) {
  if (node == NULL) {
    fprintf(output, "()");
    return;
  }

  switch (node->type) {
  case NODE_INTEGER:
    fprintf(output, "%ld", node->value.intValue);
    break;
  case NODE_STRING:
    fprintf(output, "\"%s\"", node->value.strValue);
    break;
  case NODE_FLOAT:
    fprintf(output, "%f", node->value.floatValue);
    break;
  case NODE_ID:
    fprintf(output, "'%s", node->value.idValue);
    break;
  case NODE_SYMBOL:
    fprintf(output, "%s", node->value.symbolValue);
    break;
  case NODE_EXPRESSION:
    fprintf(output, "(");
    Node *current = node->value.expressionValue;
    while (current != NULL) {
      print_node(current, output);
      if (current->next != NULL) {
        fprintf(output, " ");
      }
      current = current->next;
    }
    fprintf(output, ")");
    break;
  case NODE_VALUE:
    print_to(node->value.valueValue, output);
    break;
  default:
    assert(0 && "Unknown node type");
  }
}

void print_to(Value *value, FILE *output) {
  if (value != NULL) {
    switch (value->type) {
    case TYPE_i8:
      fprintf(output, "%d", value->data.i8Value);
      break;
    case TYPE_i16:
      fprintf(output, "%d", value->data.i16Value);
      break;
    case TYPE_i32:
      fprintf(output, "%d", value->data.i32Value);
      break;
    case TYPE_i64:
      fprintf(output, "%ld", value->data.i64Value);
      break;
    case TYPE_u8:
      fprintf(output, "%u", value->data.u8Value);
      break;
    case TYPE_u16:
      fprintf(output, "%u", value->data.u16Value);
      break;
    case TYPE_u32:
      fprintf(output, "%u", value->data.u32Value);
      break;
    case TYPE_u64:
      fprintf(output, "%lu", value->data.u64Value);
      break;
    case TYPE_f32:
      fprintf(output, "%f", value->data.f32Value);
      break;
    case TYPE_f64:
      fprintf(output, "%f", value->data.f64Value);
      break;
    case TYPE_string:
      fprintf(output, "%s", value->data.stringValue);
      break;
    case TYPE_ptr:
      fprintf(output, "<ptr:%p>", value->data.ptrValue);
      break;
    case TYPE_list:
      fprintf(output, "(");
      if (value->data.listValue != NULL) {
        for (size_t i = 0; i < value->data.listValue->count; i++) {
          print_to(value->data.listValue->items[i], output);
          if (i < value->data.listValue->count - 1) {
            fprintf(output, " ");
          }
        }
      }
      fprintf(output, ")");
      break;
    case TYPE_id:
      fprintf(output, "<id:%s>", value->data.idValue);
      break;
    case TYPE_invokable:
      if (value->data.invokableValue == NULL) {
        fprintf(output, "<function: NULL>");
      } else if (value->data.invokableValue->funcData != NULL) {
        fprintf(output, "<function ");
        print_node(((struct FunctionData *)value->data.invokableValue->funcData)->args,
                   output);
        fprintf(output, " ");
        print_node(((struct FunctionData *)value->data.invokableValue->funcData)->body,
                   output);
        fprintf(output, ">");
      } else {
        struct ffi_call_data {
            void* funcPtr;
            ffi_cif cif;
            ffi_type* returnType;
            ffi_type** argTypes;
            size_t argCount;
            const char* funcName; // Store the function name for debugging
        };
        struct ffi_call_data* callData = (struct ffi_call_data*)value->data.invokableValue->extraArgument;
        if (callData != NULL && callData->funcName != NULL) {
            fprintf(output, "<function %s@%p(",
                    callData->funcName,
                    (void *)value->data.invokableValue->func
                );
            for (size_t i = 0; i < callData->argCount; ++i) {
                if (i > 0) {
                    fprintf(output, " ");
                }
                if (callData->argTypes[i] == &ffi_type_uint8) {
                    fprintf(output, "'u8");
                } else if (callData->argTypes[i] == &ffi_type_sint8) {
                    fprintf(output, "'i8");
                } else if (callData->argTypes[i] == &ffi_type_uint16) {
                    fprintf(output, "'u16");
                } else if (callData->argTypes[i] == &ffi_type_sint16) {
                    fprintf(output, "'i16");
                } else if (callData->argTypes[i] == &ffi_type_uint32) {
                    fprintf(output, "'u32");
                } else if (callData->argTypes[i] == &ffi_type_sint32) {
                    fprintf(output, "'i32");
                } else if (callData->argTypes[i] == &ffi_type_uint64) {
                    fprintf(output, "'u64");
                } else if (callData->argTypes[i] == &ffi_type_sint64) {
                    fprintf(output, "'i64");
                } else if (callData->argTypes[i] == &ffi_type_float) {
                    fprintf(output, "'f32");
                } else if (callData->argTypes[i] == &ffi_type_double) {
                    fprintf(output, "'f64");
                } else if (callData->argTypes[i] == &ffi_type_pointer) {
                    fprintf(output, "'ptr");
                } else {
                    fprintf(output, "unknown");
                }
            }
            fprintf(output, ")");
            if (callData->returnType == &ffi_type_void) {
                fprintf(output, " 'void>");
            } else if (callData->returnType == &ffi_type_uint8) {
                fprintf(output, " 'u8>");
            } else if (callData->returnType == &ffi_type_sint8) {
                fprintf(output, " 'i8>");
            } else if (callData->returnType == &ffi_type_uint16) {
                fprintf(output, " 'u16>");
            } else if (callData->returnType == &ffi_type_sint16) {
                fprintf(output, " 'i16>");
            } else if (callData->returnType == &ffi_type_uint32) {
                fprintf(output, " 'u32>");
            } else if (callData->returnType == &ffi_type_sint32) {
                fprintf(output, " 'i32>");
            } else if (callData->returnType == &ffi_type_uint64) {
                fprintf(output, " 'u64>");
            } else if (callData->returnType == &ffi_type_sint64) {
                fprintf(output, " 'i64>");
            } else if (callData->returnType == &ffi_type_float) {
                fprintf(output, " 'f32>");
            } else if (callData->returnType == &ffi_type_double) {
                fprintf(output, " 'f64>");
            } else if (callData->returnType == &ffi_type_pointer) {
                fprintf(output, " 'ptr>");
            } else {
                fprintf(output, " 'unknown>");
            }
        } else {
            fprintf(output, "<function@%p(%p)>", (void*) value->data.invokableValue->func, (void*) value->data.invokableValue->extraArgument);
        }
      }
      break;
    default:
      fprintf(output, "Unknown value type");
    }
  } else {
    fprintf(output, "()");
  }
}
