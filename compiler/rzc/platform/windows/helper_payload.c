#include "platform/helper_payload.h"

#include <windows.h>

static size_t payload_resource(unsigned id, const unsigned char **data) {
    *data = NULL;
    HMODULE module = GetModuleHandleW(NULL);
    HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));
    if (resource == NULL) { return 0; }
    HGLOBAL image = LoadResource(module, resource);
    if (image == NULL) { return 0; }
    *data = LockResource(image);
    return *data == NULL ? 0 : SizeofResource(module, resource);
}

size_t archive_payload(Target target, TargetCPU cpu, const unsigned char **data) {
    if (target == TARGET_WINDOWS) {
        return payload_resource(327, data);
    }
    return payload_resource(cpu == TARGET_CPU_RISCV64 ? 332 : cpu == TARGET_CPU_ARM64 ? 330 : 328, data);
}

size_t https_payload(TargetCPU cpu, const unsigned char **data) {
    return payload_resource(cpu == TARGET_CPU_RISCV64 ? 333 : cpu == TARGET_CPU_ARM64 ? 331 : 329, data);
}
