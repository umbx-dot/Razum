#include "codegen/codegen.h"

size_t assembly_label_width(const char *line, size_t length) {
    size_t index = 0;
    while (index < length && line[index] != ':' && line[index] != ' ' && line[index] != '\t' && line[index] != ';') {
        index++;
    }
    return index < length && line[index] == ':' ? index : 0;
}
