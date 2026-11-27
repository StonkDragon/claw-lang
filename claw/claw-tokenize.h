#ifndef CLAW_TOKENIZE_H
#define CLAW_TOKENIZE_H

#include "claw.h"

Node* tokenize(const char** input, const char* start);

Node* tokenize_expression(const char** input, const char* start);
Node* tokenize_string(const char** input, const char* start);
Node* tokenize_symbol(const char** input, const char* start);
Node* tokenize_number(const char** input, const char* start);
Node* tokenize_id(const char** input, const char* start);

#endif
