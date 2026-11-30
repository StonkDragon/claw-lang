#include <stdarg.h>
#include <stdio.h>

#include "claw-parse.h"

#if __has_attribute(noreturn)
__attribute__((noreturn))
#endif
static inline void parser_fail_with_message(Parser* parser, const char* format, ...) {
    va_list args;
    va_start(args, format);

    size_t currentIndex = parser->current;
    if (currentIndex >= parser->tokens.count) {
        currentIndex = parser->tokens.count - 1; // Use the last token if current is out of bounds
    }

    fprintf(stderr, "%s:%d:%d: ", parser->tokens.items[currentIndex].location.fileName, parser->tokens.items[currentIndex].location.line, parser->tokens.items[currentIndex].location.column);
    vfprintf(stderr, format, args);
    fprintf(stderr, "\n");
    va_end(args);
    exit(EXIT_FAILURE);
}

Parser create_parser(TokenList tokens) {
    Parser parser;
    parser.tokens = tokens;
    parser.current = 0;
    return parser;
}

NodeList parse(Parser* parser) {
    NodeList nodes = {0};

    while (parser->current < parser->tokens.count) {
        Node node = parse_node(parser);
        da_append(&nodes, node);
    }

    return nodes;
}

Node parse_node(Parser* parser) {
    Token token = parser->tokens.items[parser->current];

    switch (token.type) {
        case TOKEN_OPEN_PAREN:
            parser->current++; // Consume the '('
            return parse_expression(parser);
        case TOKEN_CLOSE_PAREN:
            parser->current++; // Consume the ')'
            return (Node){0}; // Return an empty node for closing parenthesis
        default:
            return parse_atom(parser);
    }
}

Node parse_expression(Parser* parser) {
    NodeList expressionNodes = {0};

    Location startLocation = parser->tokens.items[parser->current - 1].location; // Location of the opening parenthesis

    while (parser->current < parser->tokens.count && parser->tokens.items[parser->current].type != TOKEN_CLOSE_PAREN) {
        Node node = parse_node(parser);
        da_append(&expressionNodes, node);
    }
    if (parser->current >= parser->tokens.count || parser->tokens.items[parser->current].type != TOKEN_CLOSE_PAREN) {
        parser_fail_with_message(parser, "Expected closing parenthesis for expression");
    }
    parser->current++; // Consume the closing parenthesis

    Node expressionNode;
    expressionNode.type = NODE_EXPRESSION;
    expressionNode.location = startLocation;
    expressionNode.value.expressionValue = expressionNodes;
    return expressionNode;
}

Node parse_atom(Parser* parser) {
    Token token = parser->tokens.items[parser->current];
    Node node;
    node.location = token.location;

    switch (token.type) {
        case TOKEN_NUMBER_INTEGER:
            node.type = NODE_INTEGER;
            node.value.intValue = token.value.integerValue;
            break;
        case TOKEN_NUMBER_FLOAT:
            node.type = NODE_FLOAT;
            node.value.floatValue = token.value.floatValue;
            break;
        case TOKEN_STRING:
            node.type = NODE_STRING;
            node.value.strValue = strdup(token.value.strValue);
            break;
        case TOKEN_SYMBOL:
            node.type = NODE_SYMBOL;
            node.value.symbolValue = strdup(token.value.symbolValue);
            break;
        case TOKEN_ID:
            node.type = NODE_ID;
            node.value.idValue = strdup(token.value.idValue);
            break;
        default:
            parser_fail_with_message(parser, "Unexpected token type: %d", token.type);
    }

    parser->current++; // Move to the next token
    return node;
}
