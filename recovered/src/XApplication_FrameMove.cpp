#include "recovered_application.hpp"
#include "startup_diagnostics.hpp"
#include "recovered_settings.hpp"

// Original 0x00427970, size 1472.
// The update may itself change state; the subsequent branch observes that new
// state in the SAME frame, as in the original executable.
HRESULT XApplication::FrameMove(DWORD frameCount)
{
    if (frameCount > 10)
        frameCount = 10;
    if (state == IN_PROCESS)
        processObj->ProcessFrame(frameCount);

    if (state == START_GAME) {
        if (processObj) { delete processObj; processObj = nullptr; }
        processObj = new XGameObject(this);
        state = IN_PROCESS;
    } else if (state == START_TITLE) {
        const bool firstTitle = (processObj == nullptr);
        if (processObj) { delete processObj; processObj = nullptr; }
        startup_diagnostics::Mark("title.construct.begin");
        XTitleObject* title = new XTitleObject(this);
        startup_diagnostics::Mark("title.construct.end");
        if (firstTitle && RegInfo_GetDisableStartupVideo())
            title->SkipInitialFade();
        processObj = title;
        state = IN_PROCESS;
    } else if (state == START_SELSLOT) {
        if (processObj) { delete processObj; processObj = nullptr; }
        processObj = new XSelectSlot(this);
        state = IN_PROCESS;
    } else if (state == START_SELLEVEL) {
        if (processObj) { delete processObj; processObj = nullptr; }
        processObj = new XSelectLevelObject(this);
        state = IN_PROCESS;
    } else if (state == START_LOGO) {
        if (processObj) { delete processObj; processObj = nullptr; }
        processObj = new XLogoObject(this);
        state = IN_PROCESS;
    } else if (state == START_REGINFO) {
        if (processObj) { delete processObj; processObj = nullptr; }
        processObj = new XRegisterInfoObject(this);
        state = IN_PROCESS;
    } else if (state == START_ENDING) {
        if (processObj) { delete processObj; processObj = nullptr; }
        processObj = new XEndingObject(this);
        state = IN_PROCESS;
    } else if (state == EXIT) {
        PostMessageA(m_hWnd, WM_COMMAND, 0x9c46, 0);
        state = NON;
    }
    return S_OK;
}
