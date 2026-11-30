#ifndef CLAW_PARSE_H
#define CLAW_PARSE_H

#include "claw-common.h"
#include "claw-type.h"
#include "claw-tokenize.h"

typedef struct Node Node;
typedef struct NodeList NodeList;

enum NodeType {
    NODE_INTEGER,
    NODE_FLOAT,
    NODE_STRING,
    NODE_ID,
    NODE_SYMBOL,
    NODE_EXPRESSION
};

struct NodeList {
    size_t count;
    size_t capacity;
    Node* items;
};

struct Node {
    enum NodeType type;
    Location location;
    union {
        int64_t intValue;             // For NODE_INTEGER
        double floatValue;            // For NODE_FLOAT
        char* strValue;               // For NODE_STRING
        char* idValue;                // For NODE_ID
        char* symbolValue;            // For NODE_SYMBOL
        NodeList expressionValue;            // For NODE_EXPRESSION
    } value;
};

typedef struct Parser Parser;

struct Parser {
    TokenList tokens;
    size_t current;
};

Parser create_parser(TokenList tokens);

NodeList parse(Parser* parser);

Node parse_node(Parser* parser);
Node parse_expression(Parser* parser);
Node parse_atom(Parser* parser);

#endif
