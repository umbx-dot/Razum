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

size_t archive_payload(Target target, const unsigned char **data) {
    return payload_resource(target == TARGET_WINDOWS ? 327 : 328, data);
}

size_t https_payload(const unsigned char **data) {
    return payload_resource(329, data);
}
