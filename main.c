#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "claw/claw-tokenize.h"
#include "claw/claw.h"

char* read_file(const char* filename) {
    FILE* file = fopen(filename, "rb");
    if (!file) {
        fprintf(stderr, "Could not open file: %s\n", filename);
        return NULL;
    }

    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    fseek(file, 0, SEEK_SET);

    char* buffer = malloc(length + 1);
    if (!buffer) {
        fprintf(stderr, "Memory allocation failed\n");
        fclose(file);
        return NULL;
    }

    fread(buffer, 1, length, file);
    buffer[length] = '\0';
    fclose(file);

    return buffer;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <script.claw>\n", argv[0]);
        return 1;
    }

    State* state = create_state();
    if (!state) {
        fprintf(stderr, "Failed to create state\n");
        return 1;
    }

    const char* script = read_file(argv[1]);
    if (!script) {
        free_state(state);
        return 1;
    }

    Node* root = tokenize(&script, script);
    if (!root) {
        fprintf(stderr, "Tokenization failed\n");
        free((void*) script);
        free_state(state);
        return 1;
    }

    while (root) {
        evaluate_node(state, root, NULL, NULL);
        root = root->next;
    }

    return 0;
}
