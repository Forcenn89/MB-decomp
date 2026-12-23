#include "recovered_application.hpp"

// Original 0x00410380, size 241. Preserve the original message-loop branches.
int CD3DApplication::Run()
{
    HACCEL hAccel = LoadAcceleratorsA(nullptr, MAKEINTRESOURCEA(113));
    MSG msg;
    PeekMessageA(&msg, nullptr, 0, 0, PM_NOREMOVE);
    while (msg.message != WM_QUIT) {
        BOOL bGotMsg;
        if (m_bActive)
            bGotMsg = PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE);
        else
            bGotMsg = GetMessageA(&msg, nullptr, 0, 0);

        if (bGotMsg) {
            int res = m_bUseAccelKeys ? TranslateAcceleratorA(m_hWnd, hAccel, &msg) : 0;
            if (!res) {
                TranslateMessage(&msg);
                DispatchMessageA(&msg);
            }
        } else if (m_bActive && m_bReady) {
            if (FAILED(Render3DEnvironment()))
                DestroyWindow(m_hWnd);
        }
    }
    return static_cast<int>(msg.wParam);
}
