#include "vulkan_renderer.hpp"
#include "bitmap_filter.hpp"
#include "vulkan_model_pipeline.hpp"
#include "level/level_pipeline.hpp"
#include "fxaa_pipeline.hpp"
#include "smaa_pipeline.hpp"
#include "shadow_matrix.hpp"

#ifdef _WIN32
#include <windows.h>
#else
#include <SDL.h>
#include <SDL_vulkan.h>
#endif
#include <vulkan/vulkan.h>

#include <algorithm>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace magebros::vulkan {
namespace {

void Check(VkResult result, const char* operation) {
    if (result != VK_SUCCESS)
        throw std::runtime_error(std::string(operation) + " failed (Vulkan " +
                                 std::to_string(static_cast<int>(result)) + ")");
}

bool IsPixelFormat(VkFormat format) {
    return format == VK_FORMAT_B8G8R8A8_UNORM || format == VK_FORMAT_B8G8R8A8_SRGB ||
           format == VK_FORMAT_R8G8B8A8_UNORM || format == VK_FORMAT_R8G8B8A8_SRGB;
}

constexpr VkImageUsageFlags kSwapchainUsage =
    VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
constexpr VkImageSubresourceRange kColorRange{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

VkOffset3D ImageOffset(std::uint32_t x, std::uint32_t y, std::int32_t z) {
    return {static_cast<std::int32_t>(x), static_cast<std::int32_t>(y), z};
}

void ColorBarrier(VkCommandBuffer command, VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout,
                  VkPipelineStageFlags from, VkPipelineStageFlags to,
                  VkAccessFlags sourceAccess, VkAccessFlags destinationAccess) {
    VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = kColorRange;
    barrier.oldLayout = oldLayout;
    barrier.newLayout = newLayout;
    barrier.srcAccessMask = sourceAccess;
    barrier.dstAccessMask = destinationAccess;
    vkCmdPipelineBarrier(command, from, to, 0, 0, nullptr, 0, nullptr, 1, &barrier);
}

void BeginTransferDestination(VkCommandBuffer command, VkImage image) {
    ColorBarrier(command, image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                 VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, VK_ACCESS_TRANSFER_WRITE_BIT);
}

void EndTransferToPresent(VkCommandBuffer command, VkImage image) {
    ColorBarrier(command, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                 VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, VK_ACCESS_TRANSFER_WRITE_BIT, 0);
}

void Blit(VkCommandBuffer command, VkImage source, PixelSize sourceSize,
          VkImage destination, PixelRect destinationRect, VkFilter filter) {
    VkImageBlit region{};
    region.srcSubresource = region.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.srcOffsets[1] = ImageOffset(sourceSize.width, sourceSize.height, 1);
    region.dstOffsets[0] = ImageOffset(destinationRect.x, destinationRect.y, 0);
    region.dstOffsets[1] = ImageOffset(destinationRect.x + destinationRect.size.width,
                                       destinationRect.y + destinationRect.size.height, 1);
    vkCmdBlitImage(command, source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                   destination, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region, filter);
}

bool HasSwapchainExtension(VkPhysicalDevice physical) {
    std::uint32_t count = 0;
    if (vkEnumerateDeviceExtensionProperties(physical, nullptr, &count, nullptr) != VK_SUCCESS)
        return false;
    std::vector<VkExtensionProperties> extensions(count);
    if (count && vkEnumerateDeviceExtensionProperties(physical, nullptr, &count,
                                                       extensions.data()) != VK_SUCCESS)
        return false;
    for (const auto& extension : extensions)
        if (std::strcmp(extension.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0)
            return true;
    return false;
}

} // namespace

struct Renderer::Impl {
    VkInstance instance = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VkQueue queue = VK_NULL_HANDLE;
    std::uint32_t family = 0;
    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkExtent2D extent{};
    RendererOptions options{};
    VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
    bool canBlit = false;
    VkFilter colorBlitFilter = VK_FILTER_NEAREST;
    std::uint32_t maxImageSize = 0;
    std::uint64_t presentedFrames = 0;
    std::vector<VkImage> images;
    std::vector<VkSemaphore> renderFinished;
    VkSemaphore imageAvailable = VK_NULL_HANDLE;
    VkFence frameFence = VK_NULL_HANDLE;
    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkCommandBuffer command = VK_NULL_HANDLE;
    VkBuffer uploadBuffer = VK_NULL_HANDLE;
    VkDeviceMemory uploadMemory = VK_NULL_HANDLE;
    std::uint32_t* uploadPixels = nullptr;
    PixelSize uploadSize{};
    VkImage uploadImage = VK_NULL_HANDLE;
    VkDeviceMemory uploadImageMemory = VK_NULL_HANDLE;
    ImageView uploadedBitmap{};
    bool bitmapOnGpu = false;
    std::vector<std::uint32_t> sourceColumns;
    std::vector<BitmapSample> bilinearColumns;
    struct RetiredSwapchain {
        VkSwapchainKHR handle = VK_NULL_HANDLE;
        std::vector<VkSemaphore> semaphores;
    };
    std::vector<RetiredSwapchain> retired;
    bool firstPresentSet = false;
    std::uint32_t firstPresentIndex = 0;
    bool releaseRetiredOnFence = false;
    std::uint32_t previousWidth = 0;
    std::uint32_t previousHeight = 0;
    bool swapchainDirty = true;
    bool modelMode = false;
    bool levelMode = false;
    RenderModel model;
    std::vector<std::uint32_t> vertexShader;
    std::vector<std::uint32_t> fragmentShader;
    std::unique_ptr<ModelPipeline> modelPipeline;
    SceneData level;
    std::vector<std::uint32_t> levelVertexShader;
    std::vector<std::uint32_t> levelFragmentShader;
    std::unique_ptr<LevelPipeline> levelPipeline;
    float textureAnisotropy=1.f;
    std::unique_ptr<LevelPipeline> hudOverlayPipeline;
    std::unique_ptr<FxaaPipeline> fxaaPipeline;
    std::unique_ptr<FxaaPipeline> aoPipeline;
    VkImage aoTarget{}; VkDeviceMemory aoMemory{};
    std::unique_ptr<SmaaPipeline> smaaPipeline;
    std::unique_ptr<LevelPipeline> directionalShadowPipeline;
    VkImage directionalTarget{};VkDeviceMemory directionalMemory{};
    VkImage smaaSource{};VkDeviceMemory smaaMemory{};
    VkExtent2D levelExtent{};
    VkImage levelTarget = VK_NULL_HANDLE;
    VkDeviceMemory levelTargetMemory = VK_NULL_HANDLE;

    ~Impl() { Destroy(); }

    void DestroyColorImage(VkImage& image, VkDeviceMemory& memory) noexcept {
        if (image) vkDestroyImage(device, image, nullptr);
        if (memory) vkFreeMemory(device, memory, nullptr);
        image = VK_NULL_HANDLE;
        memory = VK_NULL_HANDLE;
    }

    void DestroyUpload() noexcept {
        if (uploadPixels) vkUnmapMemory(device, uploadMemory);
        if (uploadBuffer) vkDestroyBuffer(device, uploadBuffer, nullptr);
        if (uploadMemory) vkFreeMemory(device, uploadMemory, nullptr);
        uploadBuffer = VK_NULL_HANDLE;
        uploadMemory = VK_NULL_HANDLE;
        uploadPixels = nullptr;
        uploadSize = {};
        uploadedBitmap = {};
        bitmapOnGpu = false;
        DestroyColorImage(uploadImage, uploadImageMemory);
    }

    void DestroyLevelPipeline() noexcept {
        smaaPipeline.reset();
        fxaaPipeline.reset();
        aoPipeline.reset();
        DestroyColorImage(aoTarget,aoMemory);
        DestroyColorImage(smaaSource,smaaMemory);
        hudOverlayPipeline.reset();
        levelPipeline.reset();
        directionalShadowPipeline.reset();
        DestroyColorImage(directionalTarget,directionalMemory);
        DestroyColorImage(levelTarget, levelTargetMemory);
        levelExtent = {};
    }

    void DestroyRetired() noexcept {
        for (auto& old : retired) {
            for (VkSemaphore semaphore : old.semaphores)
                if (semaphore) vkDestroySemaphore(device, semaphore, nullptr);
            if (old.handle) vkDestroySwapchainKHR(device, old.handle, nullptr);
        }
        retired.clear();
    }

    void RetireCurrent() {
        modelPipeline.reset();
        DestroyLevelPipeline();
        if (swapchain) {
            retired.push_back({swapchain, std::move(renderFinished)});
            swapchain = VK_NULL_HANDLE;
            renderFinished.clear();
        }
        DestroyUpload();
        images.clear();
        extent = {};
        firstPresentSet = false;
    }

    void DestroySwapchain() noexcept {
        if (!device) return;
        modelPipeline.reset();
        DestroyLevelPipeline();
        DestroyUpload();
        for (VkSemaphore semaphore : renderFinished)
            if (semaphore) vkDestroySemaphore(device, semaphore, nullptr);
        renderFinished.clear();
        if (swapchain) vkDestroySwapchainKHR(device, swapchain, nullptr);
        swapchain = VK_NULL_HANDLE;
        images.clear();
        DestroyRetired();
        extent = {};
    }

    void Destroy() noexcept {
        if (device) {
            (void)vkDeviceWaitIdle(device);
            DestroySwapchain();
            if (frameFence) vkDestroyFence(device, frameFence, nullptr);
            if (imageAvailable) vkDestroySemaphore(device, imageAvailable, nullptr);
            if (commandPool) vkDestroyCommandPool(device, commandPool, nullptr);
            vkDestroyDevice(device, nullptr);
        }
        if (surface && instance) vkDestroySurfaceKHR(instance, surface, nullptr);
        if (instance) vkDestroyInstance(instance, nullptr);
        instance = VK_NULL_HANDLE;
        surface = VK_NULL_HANDLE;
        device = VK_NULL_HANDLE;
        physical = VK_NULL_HANDLE;
        frameFence = VK_NULL_HANDLE;
        imageAvailable = VK_NULL_HANDLE;
        commandPool = VK_NULL_HANDLE;
        command = VK_NULL_HANDLE;
    }

    void SelectDevice() {
        std::uint32_t count = 0;
        Check(vkEnumeratePhysicalDevices(instance, &count, nullptr), "Enumerate Vulkan devices");
        if (!count) throw std::runtime_error("No Vulkan-capable device is available to this process.");
        std::vector<VkPhysicalDevice> devices(count);
        Check(vkEnumeratePhysicalDevices(instance, &count, devices.data()), "Read Vulkan devices");
        for (VkPhysicalDevice candidate : devices) {
            if (!HasSwapchainExtension(candidate)) continue;
            VkSurfaceCapabilitiesKHR caps{};
            if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(candidate, surface, &caps) != VK_SUCCESS ||
                (caps.supportedUsageFlags & kSwapchainUsage) != kSwapchainUsage) continue;
            std::uint32_t formatCount = 0;
            if (vkGetPhysicalDeviceSurfaceFormatsKHR(candidate, surface, &formatCount, nullptr) != VK_SUCCESS ||
                !formatCount) continue;
            std::vector<VkSurfaceFormatKHR> formats(formatCount);
            if (vkGetPhysicalDeviceSurfaceFormatsKHR(candidate, surface, &formatCount, formats.data()) != VK_SUCCESS)
                continue;
            bool supported = formats.size() == 1 && formats[0].format == VK_FORMAT_UNDEFINED;
            for (const auto& f : formats) supported = supported || IsPixelFormat(f.format);
            if (!supported) continue;
            std::uint32_t families = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(candidate, &families, nullptr);
            std::vector<VkQueueFamilyProperties> properties(families);
            if (families) vkGetPhysicalDeviceQueueFamilyProperties(candidate, &families, properties.data());
            for (std::uint32_t i = 0; i < families; ++i) {
                VkBool32 present = VK_FALSE;
                if (vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, surface, &present) == VK_SUCCESS &&
                    present && properties[i].queueCount && (properties[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) {
                    physical = candidate;
                    family = i;
                    VkPhysicalDeviceProperties properties{};
                    vkGetPhysicalDeviceProperties(physical, &properties);
                    maxImageSize = properties.limits.maxImageDimension2D;
                    VkPhysicalDeviceFeatures features{};vkGetPhysicalDeviceFeatures(physical,&features);
                    textureAnisotropy=features.samplerAnisotropy?(std::min)(16.f,properties.limits.maxSamplerAnisotropy):1.f;
                    return;
                }
            }
        }
        throw std::runtime_error("No Vulkan device supports the required window, swapchain and pixel-transfer features.");
    }

    void Init(void* nativeInstance, void* nativeWindow, RendererOptions config) {
        #ifdef _WIN32
        if (!nativeInstance || !nativeWindow) throw std::runtime_error("Missing Win32 window handles.");
#else
        (void)nativeInstance;
        if (!nativeWindow) throw std::runtime_error("Missing SDL Vulkan window.");
        auto* window=static_cast<SDL_Window*>(nativeWindow);
#endif
        options = config;
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        app.pApplicationName = "Mage Bros.";
        app.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
        app.pEngineName = "Mage Bros Vulkan";
        app.engineVersion = VK_MAKE_VERSION(0, 1, 0);
        app.apiVersion = VK_API_VERSION_1_0;
        #ifdef _WIN32
        std::vector<const char*> extensions{VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME};
#else
        unsigned extensionCount=0;
        if(!SDL_Vulkan_GetInstanceExtensions(window,&extensionCount,nullptr))
            throw std::runtime_error(SDL_GetError());
        std::vector<const char*> extensions(extensionCount);
        if(!SDL_Vulkan_GetInstanceExtensions(window,&extensionCount,extensions.data()))
            throw std::runtime_error(SDL_GetError());
        extensions.resize(extensionCount);
#endif
        VkInstanceCreateInfo create{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        create.pApplicationInfo = &app;
        create.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
        create.ppEnabledExtensionNames = extensions.data();
        Check(vkCreateInstance(&create, nullptr, &instance), "Create Vulkan instance");
        #ifdef _WIN32
        VkWin32SurfaceCreateInfoKHR winSurface{VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR};
        winSurface.hinstance = static_cast<HINSTANCE>(nativeInstance);
        winSurface.hwnd = static_cast<HWND>(nativeWindow);
        Check(vkCreateWin32SurfaceKHR(instance, &winSurface, nullptr, &surface), "Create Win32 Vulkan surface");
#else
        if(!SDL_Vulkan_CreateSurface(window,instance,&surface))
            throw std::runtime_error(SDL_GetError());
#endif
        SelectDevice();
        const float priority = 1.0f;
        VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        q.queueFamilyIndex = family;
        q.queueCount = 1;
        q.pQueuePriorities = &priority;
        const char* deviceExtensions[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
        VkDeviceCreateInfo createDevice{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        createDevice.queueCreateInfoCount = 1;
        createDevice.pQueueCreateInfos = &q;
        createDevice.enabledExtensionCount = 1;
        createDevice.ppEnabledExtensionNames = deviceExtensions;
        VkPhysicalDeviceFeatures enabledFeatures{};
        enabledFeatures.samplerAnisotropy=textureAnisotropy>1.f?VK_TRUE:VK_FALSE;
        createDevice.pEnabledFeatures=&enabledFeatures;
        Check(vkCreateDevice(physical, &createDevice, nullptr, &device), "Create Vulkan device");
        vkGetDeviceQueue(device, family, 0, &queue);
        VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        pool.queueFamilyIndex = family;
        Check(vkCreateCommandPool(device, &pool, nullptr, &commandPool), "Create command pool");
        VkCommandBufferAllocateInfo commandInfo{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        commandInfo.commandPool = commandPool;
        commandInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        commandInfo.commandBufferCount = 1;
        Check(vkAllocateCommandBuffers(device, &commandInfo, &command), "Allocate command buffer");
        VkSemaphoreCreateInfo semaphore{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        Check(vkCreateSemaphore(device, &semaphore, nullptr, &imageAvailable), "Create acquisition semaphore");
        VkFenceCreateInfo fence{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        fence.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        Check(vkCreateFence(device, &fence, nullptr, &frameFence), "Create frame fence");
    }

    std::uint32_t MemoryType(std::uint32_t compatible, VkMemoryPropertyFlags wanted) const {
        VkPhysicalDeviceMemoryProperties memory{};
        vkGetPhysicalDeviceMemoryProperties(physical, &memory);
        for (std::uint32_t i = 0; i < memory.memoryTypeCount; ++i) {
            if ((compatible & (1u << i)) && (memory.memoryTypes[i].propertyFlags & wanted) == wanted)
                return i;
        }
        throw std::runtime_error("No suitable Vulkan image or upload memory is available.");
    }

    void CreateColorImage(PixelSize size, VkImageUsageFlags usage, VkImage& image, VkDeviceMemory& memory) {
        VkImageCreateInfo info{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        info.imageType = VK_IMAGE_TYPE_2D;
        info.format = format;
        info.extent = {size.width, size.height, 1};
        info.mipLevels = 1;
        info.arrayLayers = 1;
        info.samples = VK_SAMPLE_COUNT_1_BIT;
        info.tiling = VK_IMAGE_TILING_OPTIMAL;
        info.usage = usage;
        info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        Check(vkCreateImage(device, &info, nullptr, &image), "Create Vulkan color image");
        VkMemoryRequirements requirements{};
        vkGetImageMemoryRequirements(device, image, &requirements);
        VkMemoryAllocateInfo allocation{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        allocation.allocationSize = requirements.size;
        allocation.memoryTypeIndex = MemoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        Check(vkAllocateMemory(device, &allocation, nullptr, &memory), "Allocate color image memory");
        Check(vkBindImageMemory(device, image, memory, 0), "Bind color image memory");
    }

    void EnsureUploadBuffer(PixelSize size, bool needsImage) {
        if (uploadPixels && uploadSize == size && (uploadImage != VK_NULL_HANDLE) == needsImage) return;
        DestroyUpload();
        const std::uint64_t pixels = static_cast<std::uint64_t>(size.width) * size.height;
        if (!pixels || pixels > static_cast<std::uint64_t>((std::numeric_limits<std::size_t>::max)() / 4u))
            throw std::runtime_error("Window dimensions exceed addressable memory.");
        const auto bytes = static_cast<VkDeviceSize>(pixels * 4u);
        VkBufferCreateInfo buffer{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        buffer.size = bytes;
        buffer.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        buffer.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        Check(vkCreateBuffer(device, &buffer, nullptr, &uploadBuffer), "Create upload buffer");
        VkMemoryRequirements requirements{};
        vkGetBufferMemoryRequirements(device, uploadBuffer, &requirements);
        VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        alloc.allocationSize = requirements.size;
        alloc.memoryTypeIndex = MemoryType(requirements.memoryTypeBits,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        Check(vkAllocateMemory(device, &alloc, nullptr, &uploadMemory), "Allocate upload memory");
        Check(vkBindBufferMemory(device, uploadBuffer, uploadMemory, 0), "Bind upload memory");
        void* mapped = nullptr;
        Check(vkMapMemory(device, uploadMemory, 0, bytes, 0, &mapped), "Map image upload buffer");
        uploadPixels = static_cast<std::uint32_t*>(mapped);
        uploadSize = size;
        if (needsImage) CreateColorImage(size, VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                                         uploadImage, uploadImageMemory);
    }

    VkFormatFeatureFlags ColorFeatures(VkFormat colorFormat) const {
        VkFormatProperties properties{};
        vkGetPhysicalDeviceFormatProperties(physical, colorFormat, &properties);
        return properties.optimalTilingFeatures;
    }

    bool SupportsBlit(VkFormat colorFormat) const {
        constexpr VkFormatFeatureFlags features = VK_FORMAT_FEATURE_BLIT_SRC_BIT | VK_FORMAT_FEATURE_BLIT_DST_BIT;
        return (ColorFeatures(colorFormat) & features) == features;
    }

    VkPresentModeKHR ChoosePresentMode() const {
        if (options.vsync) return VK_PRESENT_MODE_FIFO_KHR;
        std::uint32_t count = 0;
        Check(vkGetPhysicalDeviceSurfacePresentModesKHR(physical, surface, &count, nullptr), "Query presentation modes");
        std::vector<VkPresentModeKHR> modes(count);
        if (count)
            Check(vkGetPhysicalDeviceSurfacePresentModesKHR(physical, surface, &count, modes.data()), "Read presentation modes");
        for (auto preferred : {VK_PRESENT_MODE_IMMEDIATE_KHR, VK_PRESENT_MODE_MAILBOX_KHR}) {
            if (std::find(modes.begin(), modes.end(), preferred) != modes.end()) return preferred;
        }
        return VK_PRESENT_MODE_FIFO_KHR;
    }

    void Recreate(std::uint32_t width, std::uint32_t height) {
        Check(vkDeviceWaitIdle(device), "Wait for Vulkan device");
        // A fence following an acquire of the first presented image proves the
        // presentation engine has moved on from all earlier swapchains.
        if (releaseRetiredOnFence) {
            DestroyRetired();
            releaseRetiredOnFence = false;
        }
        RetireCurrent();
        VkSurfaceCapabilitiesKHR caps{};
        Check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &caps), "Query surface capabilities");
        if ((caps.supportedUsageFlags & kSwapchainUsage) != kSwapchainUsage)
            throw std::runtime_error("The current window surface does not support the required Vulkan image usages.");
        if (caps.currentExtent.width != (std::numeric_limits<std::uint32_t>::max)()) {
            extent = caps.currentExtent;
        } else {
            extent.width = (std::max)(caps.minImageExtent.width, (std::min)(caps.maxImageExtent.width, width));
            extent.height = (std::max)(caps.minImageExtent.height, (std::min)(caps.maxImageExtent.height, height));
        }
        if (!extent.width || !extent.height) { swapchainDirty = true; return; }
        std::uint32_t n = 0;
        Check(vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &n, nullptr), "Query surface formats");
        if (!n) throw std::runtime_error("No Vulkan surface formats are available.");
        std::vector<VkSurfaceFormatKHR> formats(n);
        Check(vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &n, formats.data()), "Read surface formats");
        VkSurfaceFormatKHR chosen{};
        bool found = false;
        if (formats.size() == 1 && formats[0].format == VK_FORMAT_UNDEFINED) {
            chosen = formats[0]; chosen.format = VK_FORMAT_B8G8R8A8_UNORM; found = true;
        } else {
            for (const auto& f : formats) if (f.format == VK_FORMAT_B8G8R8A8_UNORM) { chosen = f; found = true; break; }
            if (!found) for (const auto& f : formats) if (IsPixelFormat(f.format)) { chosen = f; found = true; break; }
        }
        if (!found) throw std::runtime_error("No supported 32-bit Vulkan surface format is available.");
        if (!SupportsBlit(chosen.format)) {
            const auto usable = std::find_if(formats.begin(), formats.end(), [this](const auto& candidate) {
                return IsPixelFormat(candidate.format) && SupportsBlit(candidate.format);
            });
            if (usable != formats.end()) chosen = *usable;
        }
        format = chosen.format;
        canBlit = SupportsBlit(format);
        colorBlitFilter = (ColorFeatures(format) & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT)
            ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
        presentMode = ChoosePresentMode();
        std::uint32_t imageCount = caps.minImageCount + 1;
        if (caps.maxImageCount && imageCount > caps.maxImageCount) imageCount = caps.maxImageCount;
        const VkCompositeAlphaFlagBitsKHR alphaOptions[] = {VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
            VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR, VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,
            VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR};
        VkCompositeAlphaFlagBitsKHR alpha = alphaOptions[0];
        bool alphaFound = false;
        for (auto option : alphaOptions) if (caps.supportedCompositeAlpha & option) { alpha = option; alphaFound = true; break; }
        if (!alphaFound) throw std::runtime_error("No supported swapchain composite alpha mode.");
        VkSwapchainCreateInfoKHR info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
        info.surface = surface;
        info.minImageCount = imageCount;
        info.imageFormat = chosen.format;
        info.imageColorSpace = chosen.colorSpace;
        info.imageExtent = extent;
        info.imageArrayLayers = 1;
        info.imageUsage = kSwapchainUsage;
        info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        info.preTransform = caps.currentTransform;
        info.compositeAlpha = alpha;
        info.presentMode = presentMode;
        info.clipped = VK_TRUE;
        if (!retired.empty()) info.oldSwapchain = retired.back().handle;
        Check(vkCreateSwapchainKHR(device, &info, nullptr, &swapchain), "Create Vulkan swapchain");
        n = 0;
        Check(vkGetSwapchainImagesKHR(device, swapchain, &n, nullptr), "Query swapchain images");
        if (!n) throw std::runtime_error("Vulkan swapchain contains no images.");
        images.resize(n);
        Check(vkGetSwapchainImagesKHR(device, swapchain, &n, images.data()), "Read swapchain images");
        images.resize(n);
        if (!n) throw std::runtime_error("Vulkan swapchain contains no images.");
        renderFinished.resize(n, VK_NULL_HANDLE);
        VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        for (auto& s : renderFinished)
            Check(vkCreateSemaphore(device, &sem, nullptr, &s), "Create presentation semaphore");
        previousWidth = width;
        previousHeight = height;
        swapchainDirty = false;
    }

    void PrepareLevelPipeline() {
        PixelSize target{extent.width, extent.height};
        const auto requested = options.fullscreenRenderSize;
        const bool needFxaaTarget = options.fxaa || options.smaa || options.ambientOcclusion || options.dynamicLights || options.dynamicShadows;
        if (needFxaaTarget || (requested.width && requested.height && canBlit && requested != target)) {
            VkImageUsageFlags usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
            if (needFxaaTarget) usage |= VK_IMAGE_USAGE_SAMPLED_BIT;
            VkImageFormatProperties properties{};
            if (needFxaaTarget) {
                VkFormatProperties formatProperties{};
                vkGetPhysicalDeviceFormatProperties(physical, format, &formatProperties);
                if (!(formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT))
                    throw std::runtime_error("This Vulkan format does not support linear sampling required by FXAA.");
            }
            if (vkGetPhysicalDeviceImageFormatProperties(physical, format, VK_IMAGE_TYPE_2D,
                    VK_IMAGE_TILING_OPTIMAL, usage, 0, &properties) == VK_SUCCESS) {
                const PixelSize desired = needFxaaTarget ? target : requested;
                const PixelSize limit{(std::min)(desired.width, properties.maxExtent.width),
                                      (std::min)(desired.height, properties.maxExtent.height)};
                target = FitRectangle(desired, limit).size;
                if (target != PixelSize{extent.width, extent.height} || needFxaaTarget)
                    CreateColorImage(target, usage, levelTarget, levelTargetMemory);
            } else if (needFxaaTarget) {
                throw std::runtime_error("This Vulkan format cannot be sampled for FXAA.");
            }
        }
        levelExtent = {target.width, target.height};
        if (levelTarget) {
            const std::vector<VkImage> targets{levelTarget};
            if(options.dynamicShadows&&!level.fitMenuViewport){
                CreateColorImage({kDirectionalShadowSize,kDirectionalShadowSize},VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,directionalTarget,directionalMemory);
                directionalShadowPipeline=std::make_unique<LevelPipeline>(physical,device,queue,commandPool,format,VkExtent2D{kDirectionalShadowSize,kDirectionalShadowSize},PixelSize{kDirectionalShadowSize,kDirectionalShadowSize},std::vector<VkImage>{directionalTarget},levelVertexShader,levelFragmentShader,level,true,true,false,true,true);
            }
            levelPipeline = std::make_unique<LevelPipeline>(physical, device, queue, commandPool, format,
                levelExtent, PixelSize{extent.width,extent.height}, targets, levelVertexShader, levelFragmentShader, level, true, needFxaaTarget, false, needFxaaTarget,false,
                directionalShadowPipeline?directionalShadowPipeline->DepthView():VK_NULL_HANDLE,textureAnisotropy);
            if (needFxaaTarget) {
                if (options.fxaaVertexShader.empty() || options.fxaaFragmentShader.empty())
                    throw std::runtime_error("FXAA shaders were not loaded by the launcher.");
                std::vector<VkImage> compositeTargets=images;
                if(options.smaa){
                    CreateColorImage({extent.width,extent.height},VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,smaaSource,smaaMemory);
                    compositeTargets={smaaSource};
                }
                if (options.ambientOcclusion) {
                    VkExtent2D halfExtent{(std::max)(1u,(levelExtent.width+1)/2), (std::max)(1u,(levelExtent.height+1)/2)};
                    CreateColorImage({halfExtent.width,halfExtent.height},VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,aoTarget,aoMemory);
                    aoPipeline = std::make_unique<FxaaPipeline>(physical,device,format,halfExtent,levelExtent,levelTarget,levelPipeline->DepthImage(),levelPipeline->DepthView(),levelPipeline->NormalView(),std::vector<VkImage>{aoTarget},options.fxaaVertexShader,options.fxaaFragmentShader,false,false,true,true);
                }
                fxaaPipeline = std::make_unique<FxaaPipeline>(physical,device, format, extent, levelExtent, levelTarget, levelPipeline->DepthImage(), levelPipeline->DepthView(),levelPipeline->NormalView(), compositeTargets,
                    options.fxaaVertexShader, options.fxaaFragmentShader, options.fxaa, options.ambientOcclusion,options.smaa,false,aoPipeline ? aoPipeline->OutputView() : VK_NULL_HANDLE);
                if(options.smaa)smaaPipeline=std::make_unique<SmaaPipeline>(physical,device,commandPool,queue,format,extent,smaaSource,images,options.fxaaVertexShader,options.smaaFragmentShader);
                hudOverlayPipeline = std::make_unique<LevelPipeline>(physical, device, queue, commandPool, format,
                    extent, PixelSize{extent.width,extent.height}, images, levelVertexShader, levelFragmentShader, level, false, false, true);
            }
        } else {
            levelPipeline = std::make_unique<LevelPipeline>(physical, device, queue, commandPool, format,
                levelExtent, PixelSize{extent.width,extent.height}, images, levelVertexShader, levelFragmentShader, level, false,false,false,false,false,VK_NULL_HANDLE,textureAnisotropy);
        }
    }

    void UploadBitmap(const ImageView& image, PixelRect destination, bool linear) {
        const bool rgba = format == VK_FORMAT_R8G8B8A8_UNORM || format == VK_FORMAT_R8G8B8A8_SRGB;
        const auto pixel = [rgba](std::uint32_t p) {
            p |= 0xff000000u;
            return rgba ? (p & 0xff00ff00u) | ((p & 0x000000ffu) << 16) | ((p & 0x00ff0000u) >> 16) : p;
        };
        if (destination.size != uploadSize)
            std::fill_n(uploadPixels, static_cast<std::size_t>(uploadSize.width) * uploadSize.height, 0xff000000u);

        if(!rgba&&image.opaque&&destination.size==PixelSize{image.width,image.height}){
            const auto rowBytes=static_cast<std::size_t>(image.width)*sizeof(std::uint32_t);
            auto* output=uploadPixels+static_cast<std::size_t>(destination.y)*uploadSize.width+destination.x;
            if(image.stridePixels==image.width&&uploadSize.width==image.width){
                std::memcpy(output,image.pixels,rowBytes*image.height);
            }else for(std::uint32_t y=0;y<image.height;++y){
                std::memcpy(output+static_cast<std::size_t>(y)*uploadSize.width,
                    image.pixels+static_cast<std::size_t>(y)*image.stridePixels,rowBytes);
            }
            return;
        }

        if (linear && destination.size != PixelSize{image.width, image.height}) {
            bilinearColumns.resize(destination.size.width);
            for (std::uint32_t x = 0; x < destination.size.width; ++x)
                bilinearColumns[x] = BilinearBitmapSample(x, image.width, destination.size.width);
            for (std::uint32_t y = 0; y < destination.size.height; ++y) {
                const auto row = BilinearBitmapSample(y, image.height, destination.size.height);
                const auto* top = image.pixels + static_cast<std::size_t>(row.first) * image.stridePixels;
                const auto* bottom = image.pixels + static_cast<std::size_t>(row.second) * image.stridePixels;
                auto* output = uploadPixels + static_cast<std::size_t>(destination.y + y) * uploadSize.width + destination.x;
                for (const auto& column : bilinearColumns) {
                    const auto a = MixBitmapRgb(top[column.first], top[column.second], column.fraction);
                    const auto b = MixBitmapRgb(bottom[column.first], bottom[column.second], column.fraction);
                    *output++ = pixel(MixBitmapRgb(a, b, row.fraction));
                }
            }
            return;
        }

        const bool scaleX = destination.size.width != image.width;
        if (scaleX) {
            sourceColumns.resize(destination.size.width);
            for (std::uint32_t x = 0; x < destination.size.width; ++x)
                sourceColumns[x] = static_cast<std::uint32_t>(std::uint64_t(x) * image.width / destination.size.width);
        }
        for (std::uint32_t y = 0; y < destination.size.height; ++y) {
            const auto sy = static_cast<std::uint32_t>(std::uint64_t(y) * image.height / destination.size.height);
            const auto* input = image.pixels + static_cast<std::size_t>(sy) * image.stridePixels;
            auto* output = uploadPixels + static_cast<std::size_t>(destination.y + y) * uploadSize.width + destination.x;
            if (scaleX) {
                for (std::uint32_t x = 0; x < destination.size.width; ++x) output[x] = pixel(input[sourceColumns[x]]);
            } else {
                std::transform(input, input + image.width, output, pixel);
            }
        }
    }

    void RecordBitmap(VkImage target, PixelRect destination, bool drawModel) {
        BeginTransferDestination(command, target);
        if (!uploadImage || !bitmapOnGpu) {
            if (uploadImage) BeginTransferDestination(command, uploadImage);
            VkBufferImageCopy copy{};
            copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            copy.imageExtent = {uploadSize.width, uploadSize.height, 1};
            vkCmdCopyBufferToImage(command, uploadBuffer, uploadImage ? uploadImage : target,
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
            if (uploadImage)
                ColorBarrier(command, uploadImage, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                             VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                             VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT);
        }

        if (uploadImage) {
            if (destination.size != PixelSize{extent.width, extent.height}) {
                VkClearColorValue black{};
                black.float32[3] = 1.0f;
                vkCmdClearColorImage(command, target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black, 1, &kColorRange);
                ColorBarrier(command, target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                             VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                             VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
            }
            Blit(command, uploadImage, uploadSize, target, destination,
                 drawModel ? VK_FILTER_NEAREST : colorBlitFilter);
        }

        if (drawModel) {
            ColorBarrier(command, target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                         VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                         VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT);
        } else {
            EndTransferToPresent(command, target);
        }
    }

    void Draw(const ImageView* image, std::uint32_t width, std::uint32_t height, bool drawModel, float angle,
              const std::array<float,16>* levelMatrix, const std::vector<SceneDraw>* actors,
              std::uint32_t clearColor = 0xff000000u, double animationTicks = 0.0) {
        if (!device) throw std::runtime_error("Vulkan renderer has not been initialized.");
        if (!levelMatrix && (!image || !image->pixels || !image->width || !image->height ||
            image->stridePixels < image->width || std::uint64_t(image->stridePixels) * image->height >
                (std::numeric_limits<std::size_t>::max)() / sizeof(std::uint32_t)))
            throw std::runtime_error("Invalid source pixel buffer.");
        if (!width || !height) return;
        if (swapchainDirty || previousWidth != width || previousHeight != height) Recreate(width, height);
        if (!swapchain) return;

        Check(vkWaitForFences(device, 1, &frameFence, VK_TRUE, UINT64_MAX), "Wait for previous frame");
        if (releaseRetiredOnFence) {
            DestroyRetired();
            releaseRetiredOnFence = false;
        }
        const PixelSize output{extent.width, extent.height};
        PixelRect bitmapDestination{};
        if (levelMatrix) {
            if (!actors) throw std::runtime_error("Missing level actors.");
            if (!levelPipeline) PrepareLevelPipeline();
        } else {
            if (drawModel && !modelPipeline)
                modelPipeline = std::make_unique<ModelPipeline>(physical, device, format, extent, images,
                                                                 vertexShader, fragmentShader, model);
            const PixelSize input{image->width, image->height};
            bitmapDestination = drawModel ? PixelRect{0, 0, output} : FitRectangle(input, output);
            const bool blit = canBlit && input != output && input.width <= maxImageSize && input.height <= maxImageSize &&
                (drawModel || bitmapDestination.size == input || colorBlitFilter == VK_FILTER_LINEAR);
            EnsureUploadBuffer(blit ? input : output, blit);
            const bool unchanged=!drawModel&&image->revision&&image->revision==uploadedBitmap.revision&&
                image->pixels==uploadedBitmap.pixels&&image->width==uploadedBitmap.width&&
                image->height==uploadedBitmap.height&&image->stridePixels==uploadedBitmap.stridePixels&&
                image->opaque==uploadedBitmap.opaque;
            if(!unchanged){
                UploadBitmap(*image, blit ? PixelRect{0, 0, input} : bitmapDestination, !drawModel);
                uploadedBitmap=drawModel?ImageView{}:*image;
                bitmapOnGpu=false;
            }
        }

        std::uint32_t index = 0;
        const VkResult acquired = vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, imageAvailable, VK_NULL_HANDLE, &index);
        if (acquired == VK_ERROR_OUT_OF_DATE_KHR) { swapchainDirty = true; return; }
        if (acquired != VK_SUCCESS && acquired != VK_SUBOPTIMAL_KHR) Check(acquired, "Acquire swapchain image");
        if (index >= images.size()) throw std::runtime_error("Vulkan returned an invalid image index.");
        const bool firstPresentReacquired = firstPresentSet && index == firstPresentIndex;
        Check(vkResetCommandBuffer(command, 0), "Reset command buffer");
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        Check(vkBeginCommandBuffer(command, &begin), "Begin command buffer");
        if (levelMatrix) {
            LightFrame frameLights=CollectPointLights(*actors,*levelMatrix,output,options.dynamicLights&&!level.fitMenuViewport);
            GeometryShadowFrame shadows{};
            if(directionalShadowPipeline&&!level.fitMenuViewport){
                const float aspect=float(output.width)/output.height;
                shadows.lightMatrix=DirectionalShadowMatrix(-(*levelMatrix)[12]/(2.41421356f/aspect),aspect);
                shadows.parameters={1,1.f/kDirectionalShadowSize,.00002f,.65f};
                // Matches SideWalls: five 40-unit columns, 320 units high.
                shadows.startWall={200,320,0,1};
                directionalShadowPipeline->Record(command,0,shadows.lightMatrix,*actors,{kDirectionalShadowSize,kDirectionalShadowSize},0,animationTicks);
            }
            levelPipeline->Record(command, levelTarget ? 0u : index, *levelMatrix, *actors, output,
                                  clearColor, animationTicks,shadows);
            if (levelTarget) {
                if (options.fxaa || options.smaa || options.ambientOcclusion || options.dynamicLights || options.dynamicShadows) {
                    if (!fxaaPipeline) throw std::runtime_error("FXAA pipeline is unavailable.");
                    if (aoPipeline) aoPipeline->Record(command,0,frameLights);
                    fxaaPipeline->Record(command, options.smaa?0u:index,frameLights);
                    if(options.smaa)smaaPipeline->Record(command,index);
                    if (!hudOverlayPipeline) throw std::runtime_error("HUD overlay pipeline is unavailable.");
                    hudOverlayPipeline->Record(command, index, *levelMatrix, *actors, output, clearColor, animationTicks);
                } else {
                    BeginTransferDestination(command, images[index]);
                    Blit(command, levelTarget, {levelExtent.width, levelExtent.height}, images[index],
                         {0, 0, output}, colorBlitFilter);
                    EndTransferToPresent(command, images[index]);
                }
            }
        } else {
            RecordBitmap(images[index], bitmapDestination, drawModel);
            if (drawModel) modelPipeline->Record(command, index, angle);
        }
        Check(vkEndCommandBuffer(command), "End command buffer");

        const VkPipelineStageFlags waitStage = levelMatrix
            ? VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT : VK_PIPELINE_STAGE_TRANSFER_BIT;
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.waitSemaphoreCount = 1;
        submit.pWaitSemaphores = &imageAvailable;
        submit.pWaitDstStageMask = &waitStage;
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &command;
        submit.signalSemaphoreCount = 1;
        submit.pSignalSemaphores = &renderFinished[index];
        Check(vkResetFences(device, 1, &frameFence), "Reset frame fence");
        Check(vkQueueSubmit(queue, 1, &submit, frameFence), "Submit Vulkan frame");
        if(!levelMatrix&&uploadImage)bitmapOnGpu=true;
        if (firstPresentReacquired) releaseRetiredOnFence = true;
        VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        present.waitSemaphoreCount = 1;
        present.pWaitSemaphores = &renderFinished[index];
        present.swapchainCount = 1;
        present.pSwapchains = &swapchain;
        present.pImageIndices = &index;
        const VkResult shown = vkQueuePresentKHR(queue, &present);
        if (shown == VK_SUCCESS || shown == VK_SUBOPTIMAL_KHR) {
            ++presentedFrames;
            if (!firstPresentSet) {
                firstPresentSet = true;
                firstPresentIndex = index;
            }
        } else if (shown == VK_ERROR_OUT_OF_DATE_KHR) {
            swapchainDirty = true;
        } else {
            Check(shown, "Present Vulkan frame");
        }
        // SUBOPTIMAL images can still be presented. Resize or OUT_OF_DATE
        // triggers a rebuild, so a persistent compositor hint can't force
        // an expensive level reload on each frame.
    }
};

Renderer::Renderer() = default;
Renderer::~Renderer() = default;

bool Renderer::Initialize(void* nativeInstance, void* nativeWindow, std::string& error,
                          RendererOptions options) {
    Shutdown();
    try {
        auto next = std::make_unique<Impl>();
        next->Init(nativeInstance, nativeWindow, options);
        impl_ = std::move(next);
        error.clear();
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

bool Renderer::Present(const ImageView& image, std::uint32_t width, std::uint32_t height,
                       std::string& error) {
    try {
        if (!impl_) throw std::runtime_error("Vulkan renderer has not been initialized.");
        impl_->Draw(&image, width, height, false, 0.0f, nullptr, nullptr);
        error.clear();
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

bool Renderer::SetModel(const RenderModel& model, const std::vector<std::uint32_t>& vertexShader,
                        const std::vector<std::uint32_t>& fragmentShader, std::string& error) {
    try {
        if (!impl_) throw std::runtime_error("Vulkan renderer has not been initialized.");
        if (model.vertices.empty() || model.indices.empty() || vertexShader.empty() || fragmentShader.empty())
            throw std::runtime_error("Model or shaders are empty.");
        Check(vkDeviceWaitIdle(impl_->device), "Wait before changing model");
        impl_->modelPipeline.reset();
        impl_->DestroyLevelPipeline();
        impl_->model = model;
        impl_->vertexShader = vertexShader;
        impl_->fragmentShader = fragmentShader;
        impl_->modelMode = true;
        impl_->levelMode = false;
        error.clear();
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

bool Renderer::PresentModel(const ImageView& image, std::uint32_t width, std::uint32_t height,
                            float angle, std::string& error) {
    try {
        if (!impl_ || !impl_->modelMode) throw std::runtime_error("Vulkan model has not been initialized.");
        impl_->Draw(&image, width, height, true, angle, nullptr, nullptr);
        error.clear();
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

bool Renderer::SetLevel(SceneData scene, const std::vector<std::uint32_t>& vertex,
                        const std::vector<std::uint32_t>& fragment, std::string& error) {
    try {
        if (!impl_) throw std::runtime_error("Vulkan renderer has not been initialized.");
        if (scene.vertices.empty() || scene.indices.empty() || scene.rgba.empty() || vertex.empty() || fragment.empty())
            throw std::runtime_error("Level geometry, texture or shaders are empty.");
        auto nextVertex = vertex;
        auto nextFragment = fragment;
        Check(vkDeviceWaitIdle(impl_->device), "Wait before changing level");
        impl_->modelPipeline.reset();
        impl_->DestroyLevelPipeline();
        impl_->level = std::move(scene);
        impl_->levelVertexShader = std::move(nextVertex);
        impl_->levelFragmentShader = std::move(nextFragment);
        impl_->modelMode = false;
        impl_->levelMode = true;
        error.clear();
        return true;
    } catch (const std::exception& e) { error = e.what(); return false; }
}

bool Renderer::SetPostProcessing(bool fxaa,bool smaa,bool ao,bool lights,bool shadows,std::string& error){
    try{
        if(!impl_)throw std::runtime_error("Vulkan renderer has not been initialized.");
        Check(vkDeviceWaitIdle(impl_->device),"Wait before changing graphics options");
        impl_->DestroyLevelPipeline();
        impl_->options.fxaa=fxaa;impl_->options.smaa=smaa;impl_->options.ambientOcclusion=ao;impl_->options.dynamicLights=lights;impl_->options.dynamicShadows=shadows;
        error.clear();return true;
    }catch(const std::exception& e){error=e.what();return false;}
}

bool Renderer::PresentLevel(std::uint32_t clearColor, std::uint32_t width, std::uint32_t height,
                            const std::array<float,16>& matrix, const std::vector<SceneDraw>& actors,
                            std::string& error,double animationTicks) {
    try {
        if (!impl_ || !impl_->levelMode) throw std::runtime_error("Vulkan level has not been initialized.");
        impl_->Draw(nullptr, width, height, false, 0.0f, &matrix, &actors, clearColor, animationTicks);
        error.clear();
        return true;
    } catch (const std::exception& e) { error = e.what(); return false; }
}

bool Renderer::Use2D(std::string& error) {
    try {
        if (!impl_) throw std::runtime_error("Vulkan renderer has not been initialized.");
        Check(vkDeviceWaitIdle(impl_->device), "Wait before returning to menu");
        impl_->modelPipeline.reset();
        impl_->DestroyLevelPipeline();
        impl_->modelMode = false;
        impl_->levelMode = false;
        impl_->level = {};
        impl_->levelVertexShader.clear();
        impl_->levelFragmentShader.clear();
        // The level swapchain already supports TRANSFER_DST for the menu.
        // Keep its images and presentation semaphores through the 3D -> 2D
        // transition. Resize/out-of-date handling still recreates it in Draw.
        error.clear();
        return true;
    } catch (const std::exception& e) { error = e.what(); return false; }
}

std::uint64_t Renderer::PresentedFrames() const noexcept { return impl_ ? impl_->presentedFrames : 0; }

const char* Renderer::PresentationMode() const noexcept {
    if (!impl_ || !impl_->swapchain) return "unavailable";
    switch (impl_->presentMode) {
    case VK_PRESENT_MODE_IMMEDIATE_KHR: return "IMMEDIATE";
    case VK_PRESENT_MODE_MAILBOX_KHR: return "MAILBOX";
    default: return "FIFO";
    }
}

PixelSize Renderer::LevelRenderSize() const noexcept {
    return impl_ ? PixelSize{impl_->levelExtent.width, impl_->levelExtent.height} : PixelSize{};
}

void Renderer::Shutdown() noexcept { impl_.reset(); }

} // namespace magebros::vulkan
