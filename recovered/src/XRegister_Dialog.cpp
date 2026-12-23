#include "recovered_settings.hpp"

namespace {
JREGISTERINFO* dialogRegisterInfo = nullptr;
constexpr int kRegisterEditId = 0x400;
constexpr int kRegisterDialogResource = 0x00f9;
}

void DoRegister(HWND parent) {
    JREGISTERINFO* info = recovered_settings_detail::register_info;
    if (info == nullptr) return;

    const HRESULT result = _ExecuteRgisterDialog(parent, info);
    if (result < 0) return;

    _CheckRegistrationKey();
    if (info->registered != 0) {
        MessageBoxA(parent, "Thank you! You have successfully registered Mage Bros.",
                    "Mage Bros.", 0x40);
    }
}

BOOL CALLBACK _ChangeRegisterProc(HWND dialog, UINT message, WPARAM wParam,
                                  LPARAM lParam) {
    if (message == 0x0110) { // WM_INITDIALOG
        dialogRegisterInfo = reinterpret_cast<JREGISTERINFO*>(lParam);
        if (dialogRegisterInfo == nullptr) return FALSE;

        HWND edit = GetDlgItem(dialog, kRegisterEditId);
        HWND ok = GetDlgItem(dialog, 1);
        SendMessageA(edit, 0x00c5, 30, 0); // EM_SETLIMITTEXT
        SetWindowTextA(edit, dialogRegisterInfo->regKey);
        const BOOL enabled = dialogRegisterInfo->registered == 0 ? TRUE : FALSE;
        EnableWindow(edit, enabled);
        EnableWindow(ok, enabled);
        return TRUE;
    }

    if (message != 0x0111) return FALSE; // WM_COMMAND
    const WORD command = static_cast<WORD>(wParam & 0xffffu);
    if (command == 1) { // IDOK
        HWND edit = GetDlgItem(dialog, kRegisterEditId);
        if (dialogRegisterInfo != nullptr)
            GetWindowTextA(edit, dialogRegisterInfo->regKey, 39);
        EndDialog(dialog, 1);
        return TRUE;
    }
    if (command == 2) { // IDCANCEL
        EndDialog(dialog, 2);
        return TRUE;
    }
    return TRUE;
}

HRESULT _ExecuteRgisterDialog(HWND parent, JREGISTERINFO* info) {
    const INT_PTR result = DialogBoxParamA(
        GetModuleHandleA(nullptr), MAKEINTRESOURCEA(kRegisterDialogResource),
        parent, _ChangeRegisterProc, reinterpret_cast<LPARAM>(info));
    return result == 1 ? static_cast<HRESULT>(0)
                       : static_cast<HRESULT>(0x80004005u);
}
