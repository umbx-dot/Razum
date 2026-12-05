#pragma once

#include <stddef.h>

#include "common/target.h"

size_t archive_payload(Target target, const unsigned char **data);
size_t https_payload(const unsigned char **data);
