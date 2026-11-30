#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include "claw/claw-tokenize.h"
#include "claw/claw-parse.h"
#include "claw/claw-emit.h"

void print_nodes(NodeList nodes, int indent);

void print_node(Node node, int indent) {
    for (int j = 0; j < indent; j++) {
        printf("  ");
    }
    switch (node.type) {
        case NODE_INTEGER:
            printf("Integer: %lld\n", (long long)node.value.intValue);
            break;
        case NODE_FLOAT:
            printf("Float: %f\n", node.value.floatValue);
            break;
        case NODE_STRING:
            printf("String: \"%s\"\n", node.value.strValue);
            break;
        case NODE_ID:
            printf("ID: '%s\n", node.value.idValue);
            break;
        case NODE_SYMBOL:
            printf("Symbol: %s\n", node.value.symbolValue);
            break;
        case NODE_EXPRESSION:
            printf("Expression:\n");
            print_nodes(node.value.expressionValue, indent + 1);
            break;
        default:
            printf("Unknown node type\n");
    }
}

void print_nodes(NodeList nodes, int indent) {
    for (size_t i = 0; i < nodes.count; i++) {
        Node node = nodes.items[i];
        print_node(node, indent);
    }
}

char* format(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    int size = vsnprintf(NULL, 0, fmt, args) + 1; // +1 for null terminator
    va_end(args);

    char* buffer = malloc(size);
    if (!buffer) {
        fprintf(stderr, "Memory allocation failed in format()\n");
        exit(EXIT_FAILURE);
    }

    va_start(args, fmt);
    vsnprintf(buffer, size, fmt, args);
    va_end(args);

    return buffer;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <script.claw>\n", argv[0]);
        return 1;
    }

    const char* fileName = argv[1];

    Tokenizer tokenizer = create_tokenizer(fileName);
    TokenList tokens = tokenize(&tokenizer);

    Parser parser = create_parser(tokens);
    NodeList nodes = parse(&parser);

    FILE* output = stdout; // Or any other file you want to write to
    Emitter emitter = create_emitter(nodes, output);

    da_append(&emitter.libraryPaths, "."); // Add the current directory to the library paths
    da_append(&emitter.libraryPaths, "./lib"); // Add the ./lib directory to the library paths
    da_append(&emitter.libraryPaths, format("%s/.claw/libs", getenv("HOME"))); // Add the user's home lib directory to the library paths

    emit(&emitter);
    
    return 0;
}
