#include "setup.h"
#include "resource_ids.h"

#include <windows.h>

typedef struct {
    const InstallPaths *paths;
    InstallOptions *options;
} InstallDialog;

static INT_PTR CALLBACK install_dialog(HWND window, UINT message, WPARAM command, LPARAM parameter) {
    if (message == WM_INITDIALOG) {
        InstallDialog *dialog = (InstallDialog *)parameter;
        SetWindowLongPtrW(window, DWLP_USER, (LONG_PTR)dialog);
        SetDlgItemTextW(window, INSTALL_TITLE, L"Install Razum " RAZUM_VERSION);
        SetDlgItemTextW(window, INSTALL_DESTINATION, dialog->paths->root);
        CheckDlgButton(window, INSTALL_PATH, dialog->options->path ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(window, INSTALL_FILE_TYPE, BST_UNCHECKED);
        CheckDlgButton(window, INSTALL_CMAKE, dialog->options->cmake ? BST_CHECKED : BST_UNCHECKED);
        VsCode vscode;
        bool available = dialog->options->vscode && find_vscode(&vscode);
        EnableWindow(GetDlgItem(window, INSTALL_FILE_TYPE), dialog->options->file_type);
        EnableWindow(GetDlgItem(window, INSTALL_VSCODE), available);
        return TRUE;
    }
    if (message == WM_COMMAND) {
        switch (LOWORD(command)) {
            case IDOK: {
                InstallDialog *dialog = (InstallDialog *)GetWindowLongPtrW(window, DWLP_USER);
                dialog->options->path = IsDlgButtonChecked(window, INSTALL_PATH) == BST_CHECKED;
                dialog->options->file_type = IsDlgButtonChecked(window, INSTALL_FILE_TYPE) == BST_CHECKED;
                dialog->options->cmake = IsDlgButtonChecked(window, INSTALL_CMAKE) == BST_CHECKED;
                dialog->options->vscode = IsDlgButtonChecked(window, INSTALL_VSCODE) == BST_CHECKED;
                EndDialog(window, IDOK);
                return TRUE;
            }
            case IDCANCEL:
                EndDialog(window, IDCANCEL);
                return TRUE;
        }
    }
    return FALSE;
}

bool choose_install_options(const InstallPaths *paths, InstallOptions *options) {
    InstallDialog dialog = {paths, options};
    INT_PTR result = DialogBoxParamW(NULL, MAKEINTRESOURCEW(INSTALL_DIALOG), NULL, install_dialog, (LPARAM)&dialog);
    if (result == -1) {
        fail(L"Could not open Razum Setup (Windows error %lu).", GetLastError());
    }
    return result == IDOK;
}
