#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "claw.h"
#include "claw-tokenize.h"

Value* nil() {
static Value* nilValue = NULL;
    if (nilValue == NULL) {
        nilValue = (Value*) malloc(sizeof(Value));
        nilValue->type = LIST; // Using LIST type to represent nil
        nilValue->data.listValue.items = NULL;
        nilValue->data.listValue.count = 0;
        nilValue->data.listValue.capacity = 0;
    }
    return nilValue;
}

Value* create_invokable_value(InvokableFunction func, struct FunctionData* funcData, void* extraArgument) {
    Value* val = (Value*) malloc(sizeof(Value));
    val->type = INVOKABLE;
    val->data.invokableValue.func = func;
    val->data.invokableValue.funcData = funcData;
    val->data.invokableValue.extraArgument = extraArgument;
    return val;
}

Node* create_integer_node(uint64_t value) {
    Node* node = (Node*) malloc(sizeof(Node));
    node->type = NODE_INTEGER;
    node->value.intValue = value;
    return node;
}

Value* create_integer_value(uint64_t value) {
    Value* val = (Value*) malloc(sizeof(Value));
    val->type = INTEGER;
    val->data.intValue = value;
    return val;
}

Node* create_string_node(const char* value) {
    Node* node = (Node*) malloc(sizeof(Node));
    node->type = NODE_STRING;
    node->value.strValue = strdup(value);
    return node;
}

Value* create_string_value(const char* value) {
    Value* val = (Value*) malloc(sizeof(Value));
    val->type = STRING;
    val->data.strValue = strdup(value); // Duplicate the string to avoid issues with memory management
    return val;
}

Node* create_float_node(double value) {
    Node* node = (Node*) malloc(sizeof(Node));
    node->type = NODE_FLOAT;
    node->value.floatValue = value;
    return node;
}

Value* create_float_value(double value) {
    Value* val = (Value*) malloc(sizeof(Value));
    val->type = FLOAT;
    val->data.floatValue = value;
    return val;
}

Node* create_id_node(const char* value) {
    Node* node = (Node*) malloc(sizeof(Node));
    node->type = NODE_ID;
    node->value.idValue = strdup(value);
    return node;
}

Value* create_id_value(const char* value) {
    Value* val = (Value*) malloc(sizeof(Value));
    val->type = ID;
    val->data.idValue = strdup(value); // Duplicate the string to avoid issues with memory management
    return val;
}

Node* create_symbol_node(const char* value) {
    Node* node = (Node*) malloc(sizeof(Node));
    node->type = NODE_SYMBOL;
    node->value.symbolValue = strdup(value);
    return node;
}

void free_node(Node* node) {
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

Value* evaluate_node(State* state, Node* node, struct FunctionData* funcData, void* extraArgument) {
    if (node == NULL) {
        return NULL;
    }

    Value* result = NULL;

    switch (node->type) {
        case NODE_INTEGER: result = create_integer_value(node->value.intValue); break;
        case NODE_STRING:  result = create_string_value(node->value.strValue); break;
        case NODE_FLOAT:   result = create_float_value(node->value.floatValue); break;
        case NODE_ID:      result = create_id_value(node->value.idValue); break;
        case NODE_SYMBOL:  result = get_value(state, node->value.symbolValue); break;
        case NODE_EXPRESSION: {
            Node* current = node->value.expressionValue;
            result = evaluate_expression(state, &current);
            break;
        }
        case NODE_VALUE:   result = node->value.valueValue; break;
        default: break;
    }

    return result;
}

Value* evaluate_integer(State* state, Node** node) {
    if (node == NULL || *node == NULL || (*node)->type != NODE_INTEGER) {
        return NULL;
    }
    Value* val = create_integer_value((*node)->value.intValue);
    *node = (*node)->next; // Move to the next node after the integer
    return val;
}

Value* evaluate_string(State* state, Node** node) {
    if (node == NULL || *node == NULL || (*node)->type != NODE_STRING) {
        return NULL;
    }
    Value* val = create_string_value((*node)->value.strValue);
    *node = (*node)->next; // Move to the next node after the string
    return val;
}

Value* evaluate_float(State* state, Node** node) {
    if (node == NULL || *node == NULL || (*node)->type != NODE_FLOAT) {
        return NULL;
    }
    Value* val = create_float_value((*node)->value.floatValue);
    *node = (*node)->next; // Move to the next node after the float
    return val;
}

Value* evaluate_id(State* state, Node** node) {
    if (node == NULL || *node == NULL || (*node)->type != NODE_ID) {
        return NULL;
    }
    Value* val = create_id_value((*node)->value.idValue);
    *node = (*node)->next; // Move to the next node after the ID
    return val;
}

Value* evaluate_symbol(State* state, Node** node) {
    if (node == NULL || *node == NULL || (*node)->type != NODE_SYMBOL) {
        return NULL;
    }
    // For simplicity, we treat symbols as strings in this example
    Value* val = get_value(state, (*node)->value.symbolValue);
    *node = (*node)->next; // Move to the next node after the symbol
    return val;
}

Value* evaluate_expression(State* state, Node** node) {
    if (node == NULL || *node == NULL) {
        return nil();
    }
    Value* callable = evaluate_node(state, *node, NULL, NULL);

    if (callable != NULL && callable->type == INVOKABLE) {
        Node* startNode = *node; // Save the starting node for the function call
        *node = (*node)->next; // Move to the next node after the callable

        if (callable->data.invokableValue.funcData != NULL) {
            // if we have function data, we can set up the arguments in the new scope
            struct FunctionData* funcData = callable->data.invokableValue.funcData;
            Node* argNode = funcData->args;
            if (argNode == NULL || argNode->type != NODE_EXPRESSION) {
                fprintf(stderr, "Error: Function arguments are not in an expression node.\n");
                exit(EXIT_FAILURE);
            }
            argNode = argNode->value.expressionValue; // Get the actual argument nodes

            struct {
                size_t count;
                size_t capacity;
                Node** items;
            } argNodes = {0};
            if (argNode != NULL) {
                while (argNode != NULL) { // Limit the number of arguments to the number of values provided
                    da_append(&argNodes, argNode);
                    argNode = argNode->next;
                }
            }

            struct {
                size_t count;
                size_t capacity;
                Value** items;
            } values = {0};

            for (size_t i = 0; i < argNodes.count && *node != NULL; ++i) {
                Value* argValue = evaluate_node(state, *node, NULL, NULL);
                da_append(&values, argValue);
                *node = (*node)->next;
            }

            if (values.count < argNodes.count) {
                Node* newExprNode = (Node*) malloc(sizeof(Node));

                newExprNode->type = NODE_EXPRESSION;
                newExprNode->value.expressionValue = startNode; // The body of the function is the original expression
                newExprNode->next = NULL;

                Node* last = newExprNode->value.expressionValue;
                while (last->next != NULL) {
                    last = last->next;
                }

                Node* remainingArgs = argNodes.items[values.count];
                while (remainingArgs != NULL) {
                    last->next = remainingArgs; // Link the remaining arguments to the new expression node
                    last = last->next;
                    remainingArgs = remainingArgs->next;
                }

                // If there are more expected arguments than provided, we construct a new function data with the remaining arguments and return a new invokable value
                struct FunctionData* create_arguments_from_list(size_t count, Node** list);
                
                struct FunctionData* newFuncData = create_arguments_from_list(argNodes.count - values.count, argNodes.items + values.count);
                newFuncData->body = newExprNode; // The body of the function is the original expression

                return create_invokable_value(evaluate_node, newFuncData, callable->data.invokableValue.extraArgument);
            } else {
                enter_scope(state); // Enter a new scope for the function call
                for (size_t i = 0; i < argNodes.count; ++i) {
                    set_value(state, argNodes.items[i]->value.idValue, values.items[i]);
                }
                Value* result = callable->data.invokableValue.func(state, funcData->body, callable->data.invokableValue.funcData, callable->data.invokableValue.extraArgument);
                exit_scope(state); // Exit the current scope before returning
                return result;
            }
        } else {
            enter_scope(state); // Enter a new scope for the function call
            Value* result = callable->data.invokableValue.func(state, *node, callable->data.invokableValue.funcData, callable->data.invokableValue.extraArgument);
            exit_scope(state); // Exit the scope after the function call
            return result;
        }
    } else {
        Value* make_list(State* state, Node* args, void* arg);
        return make_list(state, *node, NULL);
    }
}

Value* get_value(State* state, const char* name) {
    for (size_t i = 0; i < state->values.count; ++i) {
        if (strcmp(state->values.items[i].name, name) == 0) {
            return state->values.items[i].value;
        }
    }
    return NULL;
}

uint64_t get_integer_value(State* state, const char* name) {
    return get_integer_value_or(state, name, 0);
}

uint64_t get_integer_value_or(State* state, const char* name, uint64_t defaultValue) {
    Value* val = get_value(state, name);
    if (val == NULL || val->type != INTEGER) {
        return defaultValue;
    }
    return val->data.intValue;
}

double get_float_value(State* state, const char* name) {
    return get_float_value_or(state, name, 0.0);
}

double get_float_value_or(State* state, const char* name, double defaultValue) {
    Value* val = get_value(state, name);
    if (val == NULL || val->type != FLOAT) {
        return defaultValue;
    }
    return val->data.floatValue;
}

const char* get_string_value(State* state, const char* name) {
    return get_string_value_or(state, name, NULL);
}

const char* get_string_value_or(State* state, const char* name, const char* defaultValue) {
    Value* val = get_value(state, name);
    if (val == NULL || val->type != STRING) {
        return defaultValue;
    }
    return val->data.strValue;
}

void set_value(State* state, const char* name, Value* value) {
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

void set_integer_value(State* state, const char* name, int64_t value) {
    Value* val = create_integer_value(value);
    set_value(state, name, val);
}

void set_float_value(State* state, const char* name, double value) {
    Value* val = create_float_value(value);
    set_value(state, name, val);
}

void set_string_value(State* state, const char* name, const char* value) {
    Value* val = create_string_value(value);
    set_value(state, name, val);
}

struct FunctionData* create_function_data(Node* args[], size_t argCount) {
    struct FunctionData* funcData = malloc(sizeof(struct FunctionData));
    funcData->args = NULL;
    funcData->body = NULL;

    // Link the argument nodes
    for (size_t i = 0; i < argCount; ++i) {
        if (i == 0) {
            funcData->args = args[i];
        } else {
            Node* lastArg = funcData->args;
            while (lastArg->next != NULL) {
                lastArg = lastArg->next;
            }
            lastArg->next = args[i];
        }
    }

    return funcData;
}

void print_node(Node* node, FILE* output) {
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
            Node* current = node->value.expressionValue;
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

void print_to(Value* value, FILE* output) {
    if (value != NULL) {
        switch (value->type) {
            case INTEGER:
                fprintf(output, "%ld", value->data.intValue);
                break;
            case STRING:
                fprintf(output, "%s", value->data.strValue);
                break;
            case FLOAT:
                fprintf(output, "%f", value->data.floatValue);
                break;
            case ID:
                fprintf(output, "<id:%s>", value->data.idValue);
                break;
            case INVOKABLE:
                if (value->data.invokableValue.funcData != NULL) {
                    fprintf(output, "<function ");
                    print_node(((struct FunctionData*) value->data.invokableValue.funcData)->args, output);
                    fprintf(output, " ");
                    print_node(((struct FunctionData*) value->data.invokableValue.funcData)->body, output);
                    fprintf(output, ">");
                } else {
                    fprintf(output, "<function@%p(%p)>", (void*) value->data.invokableValue.func, (void*) value->data.invokableValue.extraArgument);
                }
                break;
            case LIST:
                fprintf(output, "(");
                for (size_t i = 0; i < value->data.listValue.count; i++) {
                    print_to(value->data.listValue.items[i], output);
                    if (i < value->data.listValue.count - 1) {
                        fprintf(output, " ");
                    }
                }
                fprintf(output, ")");
                break;
            default:
                fprintf(output, "Unknown value type");
        }
    } else {
        fprintf(output, "()");
    }
}
