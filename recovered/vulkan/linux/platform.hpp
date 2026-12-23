#pragma once
#include "../menu/compat/menu_compat.hpp"
#include <SDL.h>
#include <SDL_vulkan.h>
#include <SDL_ttf.h>
#include <SDL_mixer.h>
#include <chrono>
#include <filesystem>
#include <array>
#include <memory>
#include <string>

namespace magebros::vulkan {
std::filesystem::path ExecutableDirectory();
std::string Utf8(const std::wstring&);
std::wstring Wide(const std::string&);
std::filesystem::path SoundfontPath();
class LinuxSession {
    bool audioOpen_=false;
public:
    LinuxSession();
    ~LinuxSession();
    LinuxSession(const LinuxSession&)=delete;
};
int LinuxScan(SDL_Scancode code);
MenuBitmap LinuxBitmap(const std::filesystem::path&);
TTF_Font* OpenLinuxFont(int size);
void ReserveMapFile(const std::filesystem::path&);
std::array<GamepadState,8> ReadLinuxControllers();
std::string LinuxBindingName(const ActionBinding&);
bool LinuxCapturePad(ActionBinding&,std::uint8_t&,const std::array<GamepadState,8>& previous);
bool LinuxAudioReady();
constexpr int MB_OK=0, MB_YESNO=1, MB_ICONERROR=2, MB_ICONINFORMATION=4, MB_ICONQUESTION=8, IDYES=6;
int MessageBoxA(HWND window,const char* text,const char* title,int flags);
int MessageBoxW(HWND window,const wchar_t* text,const wchar_t* title,int flags);
}
