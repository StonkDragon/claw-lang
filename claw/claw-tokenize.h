#ifndef CLAW_TOKENIZE_H
#define CLAW_TOKENIZE_H

#include "claw-common.h"

typedef struct {
    int line;
    int column;
    const char* fileName;
} Location;

typedef struct Tokenizer {
    const char* data;
    Location location;
} Tokenizer;

typedef enum {
    TOKEN_UNKNOWN = 0,
    TOKEN_OPEN_PAREN,
    TOKEN_CLOSE_PAREN,
    TOKEN_STRING,
    TOKEN_SYMBOL,
    TOKEN_NUMBER_INTEGER,
    TOKEN_NUMBER_FLOAT,
    TOKEN_ID
} TokenType;

typedef struct Token {
    TokenType type;
    union {
        int64_t integerValue;         // For TokenType TOKEN_NUMBER_INTEGER
        double floatValue;            // For TokenType TOKEN_NUMBER_FLOAT
        char *strValue;               // For TokenType TOKEN_STRING
        char *symbolValue;            // For TokenType TOKEN_SYMBOL
        char *idValue;                // For TokenType TOKEN_ID
    } value;
    Location location;
} Token;

typedef struct {
    size_t count;
    size_t capacity;
    Token* items;
} TokenList;

Tokenizer create_tokenizer(const char* data);

TokenList tokenize(Tokenizer* tokenizer);

Token tokenize_token(Tokenizer* tokenizer);
Token tokenize_string(Tokenizer* tokenizer);
Token tokenize_symbol(Tokenizer* tokenizer);
Token tokenize_number(Tokenizer* tokenizer);
Token tokenize_id(Tokenizer* tokenizer);

#endif
