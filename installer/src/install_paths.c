#include "setup.h"

#include <windows.h>

bool install_paths(InstallPaths *paths) {
    wchar_t local[PATH_SIZE];
    DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", local, PATH_SIZE);
    if (length == 0 || length >= PATH_SIZE) {
        return false;
    }
    int programs = swprintf(paths->programs, PATH_SIZE, L"%ls\\Programs", local);
    if (programs <= 0 || programs >= PATH_SIZE) {
        return false;
    }
    int root = swprintf(paths->root, PATH_SIZE, L"%ls\\razum", paths->programs);
    if (root <= 0 || root >= PATH_SIZE) {
        return false;
    }
    int bin = swprintf(paths->bin, PATH_SIZE, L"%ls\\bin", paths->root);
    int cmake = swprintf(paths->cmake, PATH_SIZE, L"%ls\\cmake", paths->root);
    return bin > 0 && bin < PATH_SIZE && cmake > 0 && cmake < PATH_SIZE;
}
