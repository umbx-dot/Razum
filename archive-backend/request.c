#include "backend.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

int archive_field(char *destination, size_t capacity) {
    if (fgets(destination, (int)capacity, stdin) == NULL) { return 0; }
    char *end = strchr(destination, '\n');
    if (end == NULL || end == destination || strchr(destination, '\r') != NULL) { return 0; }
    *end = '\0';
    return 1;
}

int archive_number(int64_t *value) {
    char field[32];
    if (!archive_field(field, sizeof field) || field[0] < '0' || field[0] > '9') { return 0; }
    char *end = NULL;
    errno = 0;
    long long number = strtoll(field, &end, 10);
    if (errno != 0 || *end != '\0' || number < 0 || number > INT64_MAX) { return 0; }
    *value = (int64_t)number;
    return 1;
}
