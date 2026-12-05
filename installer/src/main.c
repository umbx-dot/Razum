#include "setup.h"

#include <windows.h>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR command_line, int show) {
    (void)instance;
    (void)previous;
    (void)show;
    bool quiet = wcsstr(command_line, L"--quiet") != NULL;
    set_quiet(quiet);
    if (wcsstr(command_line, L"--uninstall") != NULL) {
        uninstall();
    } else {
        InstallPaths paths;
        if (!install_paths(&paths)) {
            fail(L"Could not find your local application data folder (%%LOCALAPPDATA%%).");
        }
        InstallOptions options = {
            .path = wcsstr(command_line, L"--no-path") == NULL,
            .file_type = wcsstr(command_line, L"--no-file-association") == NULL,
            .cmake = wcsstr(command_line, L"--no-cmake") == NULL,
            .vscode = wcsstr(command_line, L"--no-vscode") == NULL,
        };
        if (quiet || choose_install_options(&paths, &options)) {
            install(&paths, options);
        }
    }
    return 0;
}
