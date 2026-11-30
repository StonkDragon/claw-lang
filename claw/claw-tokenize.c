#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include "claw-tokenize.h"

static inline char peek(Tokenizer* tokenizer) {
    return *tokenizer->data;
}

static inline char peek_next(Tokenizer* tokenizer) {
    if (peek(tokenizer) == '\0') {
        return '\0';
    }
    return *(tokenizer->data + 1);
}

#if __has_attribute(noreturn)
__attribute__((noreturn))
#endif
static inline void tokenizer_fail_with_message(Tokenizer* tokenizer, const char* format, ...) {
    va_list args;
    va_start(args, format);
    fprintf(stderr, "%s:%d:%d: ", tokenizer->location.fileName, tokenizer->location.line, tokenizer->location.column);
    vfprintf(stderr, format, args);
    fprintf(stderr, "\n");
    va_end(args);
    exit(EXIT_FAILURE);
}

static void expect(Tokenizer* tokenizer, char expected) {
    if (peek(tokenizer) != expected) {
        tokenizer_fail_with_message(tokenizer, "Expected '%c', but found '%c'", expected, peek(tokenizer));
    }
}

static char consume(Tokenizer* tokenizer) {
    char currentChar = peek(tokenizer);
    if (currentChar == '\0') {
        tokenizer_fail_with_message(tokenizer, "Unexpected end of input");
    }
    tokenizer->data++;
    if (currentChar == '\n') {
        tokenizer->location.line++;
        tokenizer->location.column = 1;
    } else {
        tokenizer->location.column++;
    }
    return currentChar;
}

static void skip_comments(Tokenizer* tokenizer) {
    while (peek(tokenizer) == ';') {
        // Skip the comment line
        while (peek(tokenizer) != '\n' && peek(tokenizer) != '\0') {
            consume(tokenizer);
        }
        if (peek(tokenizer) == '\n') {
            consume(tokenizer); // Move past the newline character
        }
    }
}

static void skip_whitespace(Tokenizer* tokenizer) {
    while (peek(tokenizer) == ' ' || peek(tokenizer) == '\t' || peek(tokenizer) == '\n' || peek(tokenizer) == '\r') {
        consume(tokenizer);
    }
}

static void skip_whitespace_and_comments(Tokenizer* tokenizer) {
    const char *originalInput = tokenizer->data;
    do {
        originalInput = tokenizer->data;
        skip_whitespace(tokenizer);
        skip_comments(tokenizer);
    } while (tokenizer->data != originalInput); // Continue until no more whitespace is skipped
}

Tokenizer create_tokenizer(const char* fileName) {
    Tokenizer tokenizer;
    tokenizer.location.line = 1;
    tokenizer.location.column = 1;
    tokenizer.location.fileName = fileName;
    tokenizer.data = NULL;

    FILE* file = fopen(fileName, "r");
    if (!file) {
        fprintf(stderr, "Failed to open file: %s\n", fileName);
        exit(EXIT_FAILURE);
    }
    fseek(file, 0, SEEK_END);
    long fileSize = ftell(file);
    fseek(file, 0, SEEK_SET);

    tokenizer.data = (char*) malloc(fileSize + 1);
    if (!tokenizer.data) {
        fprintf(stderr, "Memory allocation failed for tokenizer data\n");
        fclose(file);
        exit(EXIT_FAILURE);
    }
    fread((char*) tokenizer.data, 1, fileSize, file);
    ((char*) tokenizer.data)[fileSize] = '\0'; // Null-terminate the string
    fclose(file);

    return tokenizer;
}

TokenList tokenize(Tokenizer* tokenizer) {
    TokenList tokens = {0, 0, NULL};

    while (peek(tokenizer) != '\0') {
        Token token = tokenize_token(tokenizer);
        if (token.type != 0) { // Only add valid tokens
            da_append(&tokens, token);
        } else if (peek(tokenizer) != '\0') { // If we haven't reached the end of input, but got an invalid token
            tokenizer_fail_with_message(tokenizer, "Failed to tokenize input at line %d, column %d", tokenizer->location.line, tokenizer->location.column);
        }
    }

    return tokens;
}

Token tokenize_token(Tokenizer* tokenizer) {
    skip_whitespace_and_comments(tokenizer);

    if (peek(tokenizer) == '\0') {
        return (Token){0}; // Return an empty token to indicate end of input
    }

    Token node = {
        .location = tokenizer->location
    };

    char c = peek(tokenizer); // Consume the opening parenthesis
    if (c == '(') {
        node.type = TOKEN_OPEN_PAREN;
        consume(tokenizer); // Consume the '('
    } else if (c == ')') {
        node.type = TOKEN_CLOSE_PAREN;
        consume(tokenizer); // Consume the ')'
    } else if (c == '"') {
        node = tokenize_string(tokenizer);
    } else if (c == '\'') {
        node = tokenize_id(tokenizer);
    } else if (isdigit(c) || (c == '-' && isdigit(peek_next(tokenizer)))) {
        node = tokenize_number(tokenizer);
    } else if (isalnum(c) || strchr("_+-*/%^&|~", c)) {
        node = tokenize_symbol(tokenizer);
    } else {
        tokenizer_fail_with_message(tokenizer, "Unexpected character: '%c'", c);
    }

    return node;
}

Token tokenize_string(Tokenizer* tokenizer) {
    Location startLocation = tokenizer->location;

    consume(tokenizer); // Consume the opening double quote

    struct {
        char *items;
        size_t count;
        size_t capacity;
    } strBuilder = {NULL, 0, 0};

    while (peek(tokenizer) != '"' && peek(tokenizer) != '\0') {
        char currentChar = consume(tokenizer);
        if (currentChar == '\\') {
            char afterBackslash = consume(tokenizer);
            if (afterBackslash == '\0') {
                tokenizer_fail_with_message(tokenizer, "Unexpected end of input in string escape sequence");
            }
            switch (afterBackslash) {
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
                    tokenizer_fail_with_message(tokenizer, "Unknown escape sequence: \\%c", afterBackslash);
                }
        } else {
            da_append(&strBuilder, currentChar);
        }
    }
    
    expect(tokenizer, '"');
    consume(tokenizer); // Consume the closing double quote
    da_append(&strBuilder, '\0'); // Null-terminate the string

    Token tok = {
        .location = startLocation,
        .type = TOKEN_STRING,
        .value.strValue = strdup(strBuilder.items)
    };
    free(strBuilder.items); // Free the temporary string
    return tok;
}

Token tokenize_symbol(Tokenizer* tokenizer) {
    // valid chars: a-z, A-Z, 0-9, _, +, -, *, /, %, ^, &, |, ~
    struct {
        char *items;
        size_t count;
        size_t capacity;
    } symBuilder = {NULL, 0, 0};

    Location startLocation = tokenizer->location;

    while (isalnum(peek(tokenizer)) || strchr("_+-*/%^&|~", peek(tokenizer))) {
        da_append(&symBuilder, consume(tokenizer));
    }
    da_append(&symBuilder, '\0'); // Null-terminate the string

    Token tok = {
        .location = startLocation,
        .type = TOKEN_SYMBOL,
        .value.symbolValue = strdup(symBuilder.items)
    };
    free(symBuilder.items); // Free the temporary string
    return tok;
}

Token tokenize_number(Tokenizer* tokenizer) {
    bool isFloat = false;

    Location startLocation = tokenizer->location;

    struct {
        char *items;
        size_t count;
        size_t capacity;
    } numBuilder = {NULL, 0, 0};

    if (peek(tokenizer) == '-') {
        da_append(&numBuilder, consume(tokenizer));
    }

    int base = 10;
    if (peek(tokenizer) == '0') {
        if (peek_next(tokenizer) == 'x' || peek_next(tokenizer) == 'X') {
            base = 16;
            consume(tokenizer); // Skip the '0'
            consume(tokenizer); // Skip the 'x' or 'X'
        } else if (peek_next(tokenizer) == 'b' || peek_next(tokenizer) == 'B') {
            base = 2;
            consume(tokenizer); // Skip the '0'
            consume(tokenizer); // Skip the 'b' or 'B'
        } else if (isdigit(peek_next(tokenizer))) {
            base = 8;
            consume(tokenizer); // Skip the leading '0'
        }
    }
    while (isdigit(peek(tokenizer)) || (base == 16 && isxdigit(peek(tokenizer)))) {
        da_append(&numBuilder, consume(tokenizer));
    }
    da_append(&numBuilder, '\0');

    if (peek(tokenizer) == '.') {
        isFloat = true;
        da_append(&numBuilder, consume(tokenizer)); // Consume the dot
        while (isdigit(peek(tokenizer))) {
            da_append(&numBuilder, consume(tokenizer));
        }
    }

    Token node = {
        .location = startLocation
    };
    if (isFloat) {
        double floatValue = strtod(numBuilder.items, NULL);
        node.type = TOKEN_NUMBER_FLOAT;
        node.value.floatValue = floatValue;
    } else {
        long long intValue = strtoll(numBuilder.items, NULL, base);
        node.type = TOKEN_NUMBER_INTEGER;
        node.value.integerValue = intValue;
    }

    free(numBuilder.items); // Free the temporary string
    return node;
}

Token tokenize_id(Tokenizer* tokenizer) {
    Location startLocation = tokenizer->location;
    consume(tokenizer); // Consume the opening single quote

    Token tok = tokenize_symbol(tokenizer);
    tok.type = TOKEN_ID;
    tok.location = startLocation;
    return tok;
}
