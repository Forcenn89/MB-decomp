#include "recovered_application.hpp"
#include "startup_diagnostics.hpp"

// Manually reconstructed from original 0x00425e40, size 228.
// Compiler security-cookie prologue/epilogue is not written as C++ source.
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR strCmdLine, int)
{
    startup_diagnostics::Mark("winmain.start");
    HANDLE mutex = CreateMutexA(nullptr, TRUE, "JJsoft MageBros Mutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        MessageBoxA(nullptr, "MageBros is already running.", "Mage Bros.",
                    MB_OK | MB_ICONEXCLAMATION);
        return 0;
    }
    XApplication d3dApp;
    if (FAILED(d3dApp.Create(hInst, strCmdLine)))
        return 0;
    Randomize();
    startup_diagnostics::Mark("winmain.run");
    d3dApp.Run();
    ReleaseMutex(mutex);
    CloseHandle(mutex);
    return 0;
}
