#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "claw-tokenize.h"

static void skip_comments(const char **input) {
  while (**input == ';' && *(*input + 1) == ';') {
    // Skip the comment line
    while (**input != '\n' && **input != '\0') {
      (*input)++;
    }
    if (**input == '\n') {
      (*input)++; // Move past the newline character
    }
  }
}

static void skip_whitespace(const char **input) {
  while (**input == ' ' || **input == '\t' || **input == '\n' ||
         **input == '\r') {
    (*input)++;
  }
}

static void skip_whitespace_and_comments(const char **input) {
  const char *originalInput = *input;
  do {
    originalInput = *input;
    skip_whitespace(input);
    skip_comments(input);
  } while (*input !=
           originalInput); // Continue until no more whitespace is skipped
}

void expect(const char **input, const char *start, char expected) {
  if (**input != expected) {
    fprintf(stderr, "Expected '%c' at position %zu but found '%c'\n", expected,
            (size_t)(*input - start), **input);
    exit(EXIT_FAILURE);
  }
  (*input)++;
}

char peek(const char *input) { return *input; }

Node *tokenize(const char **input, const char *start) {
  skip_whitespace_and_comments(input);

  if (peek(*input) == '\0') {
    return NULL; // End of input
  }

  Node *node = NULL;

  if (peek(*input) == '(') {
    node = tokenize_expression(input, start);
  } else if (peek(*input) == '"') {
    node = tokenize_string(input, start);
  } else if (peek(*input) == '\'') {
    node = tokenize_id(input, start);
  } else if (isdigit(peek(*input)) ||
             (peek(*input) == '-' && isdigit(peek(*(input + 1))))) {
    node = tokenize_number(input, start);
  } else if (isalnum(peek(*input)) ||
             strchr("_+-*/=<>!?@#$%^&|~", peek(*input))) {
    node = tokenize_symbol(input, start);
  } else if (peek(*input) == ')') {
    return NULL; // End of expression
  } else {
    fprintf(stderr, "Unexpected character '%c' at position %zu\n", peek(*input),
            (size_t)(*input - start));
    exit(EXIT_FAILURE);
  }

  if (peek(*input) == '\0') {
    return node; // End of input after token
  }
  node->next = tokenize(input, start); // Recursively tokenize the next part
  return node;
}

Node *tokenize_expression(const char **input, const char *start) {
  expect(input, start, '(');
  Node *head = NULL;
  Node *tail = NULL;
  while (peek(*input) != ')' && peek(*input) != '\0') {
    Node *newNode = tokenize(input, start);
    if (newNode == NULL) {
      break; // No more tokens
    }
    if (head == NULL) {
      head = newNode;
      tail = newNode;
    } else {
      tail->next = newNode;
      tail = newNode;
    }
    skip_whitespace_and_comments(input);
  }
  expect(input, start, ')');

  Node *expressionNode = (Node *)malloc(sizeof(Node));
  expressionNode->type = NODE_EXPRESSION;
  expressionNode->value.expressionValue = head;
  expressionNode->next = NULL;
  return expressionNode; // Return the head of the linked list
}

Node *tokenize_string(const char **input, const char *start) {
  expect(input, start, '"');
  const char *begin = *input;

  struct {
    char *items;
    size_t count;
    size_t capacity;
  } strBuilder = {NULL, 0, 0};

  while (peek(*input) != '"' && peek(*input) != '\0') {
    if (peek(*input) == '\\') {
      (*input)++; // Skip the backslash
      switch (peek(*input)) {
      case 'n':
        da_append(&strBuilder, '\n');
        break;
      case 't':
        da_append(&strBuilder, '\t');
        break;
      case 'r':
        da_append(&strBuilder, '\r');
        break;
      case '\\':
        da_append(&strBuilder, '\\');
        break;
      case '"':
        da_append(&strBuilder, '"');
        break;
      default:
        fprintf(stderr, "Unknown escape sequence '\\%c' at position %zu\n",
                peek(*input), (size_t)(*input - start));
        exit(EXIT_FAILURE);
      }
    } else {
      da_append(&strBuilder, peek(*input));
    }
    (*input)++; // Move to the next character
  }
  
  expect(input, start, '"');
  da_append(&strBuilder, '\0'); // Null-terminate the string

  Node *node = create_string_node(strBuilder.items);
  free(strBuilder.items); // Free the temporary string
  return node;
}

Node *tokenize_symbol(const char **input, const char *start) {
  // valid chars: a-z, A-Z, 0-9, _, +, -, *, /, =, <, >, !, ?, @, #, $, %, ^, &,
  // |, ~
  const char *begin = *input;
  while (isalnum(peek(*input)) || strchr("_+-*/=<>!?@#$%^&|~", peek(*input))) {
    (*input)++;
  }
  size_t length = *input - begin;
  char *symbolValue = (char *)malloc(length + 1);
  strncpy(symbolValue, begin, length);
  symbolValue[length] = '\0'; // Null-terminate the string

  Node *node = create_symbol_node(symbolValue);
  free(symbolValue); // Free the temporary string
  return node;
}

Node *tokenize_number(const char **input, const char *start) {
  const char *begin = *input;
  bool isFloat = false;

  struct {
    char *items;
    size_t count;
    size_t capacity;
  } numBuilder = {NULL, 0, 0};

  if (peek(*input) == '-') {
    da_append(&numBuilder, '-');
    (*input)++; // Skip the negative sign
  }

  int base = 10;
  if (peek(*input) == '0') {
    if (peek(*input + 1) == 'x' || peek(*input + 1) == 'X') {
      base = 16;
      (*input) += 2; // Skip the '0x' or '0X
    } else if (peek(*input + 1) == 'b' || peek(*input + 1) == 'B') {
      base = 2;
      (*input) += 2; // Skip the '0b' or '0B
    } else if (isdigit(peek(*input + 1))) {
      base = 8;
      (*input)++; // Skip the leading '0'
    }
  }
  while (isdigit(peek(*input)) || (base == 16 && isxdigit(peek(*input)))) {
    da_append(&numBuilder, peek(*input));
    (*input)++;
  }
  da_append(&numBuilder, '\0');

  if (peek(*input) == '.') {
    isFloat = true;
    da_append(&numBuilder, '.');
    (*input)++; // Skip the decimal point
    while (isdigit(peek(*input))) {
      da_append(&numBuilder, peek(*input));
      (*input)++;
    }
  }

  char *numberStr = strdup(numBuilder.items);
  free(numBuilder.items); // Free the temporary string
  
  Node *node;
  if (isFloat) {
    double floatValue = strtod(numberStr, NULL);
    node = create_float_node(floatValue);
  } else {
    long long intValue = strtoll(numberStr, NULL, base);
    node = create_integer_node(intValue);
  }

  free(numberStr); // Free the temporary string
  return node;
}

Node *tokenize_id(const char **input, const char *start) {
  expect(input, start, '\'');
  Node *idNode = tokenize_symbol(input, start);
  idNode->type = NODE_ID; // Change the type to NODE_ID
  return idNode;
}
