#pragma once

#include <stddef.h>

#include "common/target.h"

size_t archive_payload(Target target, TargetCPU cpu, const unsigned char **data);
size_t https_payload(TargetCPU cpu, const unsigned char **data);
