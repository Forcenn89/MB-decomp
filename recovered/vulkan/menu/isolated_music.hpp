#pragma once
#include <memory>
#include <string>
namespace magebros::vulkan {
class IsolatedMusicEngine;
class IsolatedMusic {
public:
    IsolatedMusic();~IsolatedMusic();
    void Close();void SetVolume(int);void Pause();void Resume();bool Poll();
    bool OpenMp3(const std::wstring&);bool OpenMidi(const std::wstring&);
private:
    std::unique_ptr<IsolatedMusicEngine> impl_;
};
}
