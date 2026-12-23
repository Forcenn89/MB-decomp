#pragma once

#include "screen_layout.hpp"

#include <cstdint>
#include <array>
#include <memory>
#include <string>
#include <vector>

namespace magebros::vulkan {

struct RenderModel;
struct SceneData;
struct SceneDraw;

// Pixels use the integer representation 0xAARRGGBB, row by row, top to bottom.
// This is the initial 2D presentation path; it is independent of DirectDraw.
struct ImageView {
    const std::uint32_t* pixels = nullptr;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t stridePixels = 0;
    bool opaque = false;
    // A nonzero revision allows reuse until the caller changes the pixels.
    std::uint64_t revision = 0;
};

struct RendererOptions {
    bool vsync = true;
    PixelSize fullscreenRenderSize{};
    bool fxaa = false;
    bool smaa = false;
    std::vector<std::uint32_t> smaaFragmentShader;
    bool ambientOcclusion = false;
    bool dynamicLights = false;
    bool dynamicShadows = false;
    std::vector<std::uint32_t> fxaaVertexShader;
    std::vector<std::uint32_t> fxaaFragmentShader;
};

class Renderer {
public:
    Renderer();
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    // nativeInstance is an HINSTANCE and nativeWindow an HWND on Windows.
    bool Initialize(void* nativeInstance, void* nativeWindow, std::string& error,
                    RendererOptions options = {});
    bool Present(const ImageView& image, std::uint32_t clientWidth,
                 std::uint32_t clientHeight, std::string& error);
    // The model pass is experimental and independent of the game loop.
    bool SetModel(const RenderModel& model, const std::vector<std::uint32_t>& vertexShader,
                  const std::vector<std::uint32_t>& fragmentShader, std::string& error);
    bool PresentModel(const ImageView& background, std::uint32_t clientWidth,
                      std::uint32_t clientHeight, float angle, std::string& error);
    bool SetLevel(SceneData scene, const std::vector<std::uint32_t>& vertexShader,
                  const std::vector<std::uint32_t>& fragmentShader, std::string& error);
    bool SetPostProcessing(bool fxaa,bool smaa,bool ao,bool lights,bool shadows,std::string& error);
    bool PresentLevel(std::uint32_t clearColor, std::uint32_t clientWidth,
                      std::uint32_t clientHeight, const std::array<float,16>& viewProjection,
                      const std::vector<SceneDraw>& actors,
                      std::string& error, double animationTicks = 0.0);
    std::uint64_t PresentedFrames() const noexcept;
    const char* PresentationMode() const noexcept;
    PixelSize LevelRenderSize() const noexcept;
    bool Use2D(std::string& error);
    void Shutdown() noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace magebros::vulkan
