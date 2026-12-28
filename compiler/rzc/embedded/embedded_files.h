#pragma once

typedef struct {
    const char *path;
    const char *text;
    const char *symbols;
} EmbeddedFile;

extern const EmbeddedFile EMBEDDED_FILES[];
extern const int EMBEDDED_FILE_COUNT;
