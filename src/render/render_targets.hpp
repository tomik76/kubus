#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vulkan/vulkan.h>

namespace kubus {

inline void vkCheck(VkResult res, const char* what) {
    if (res != VK_SUCCESS) {
        throw std::runtime_error(std::string("Vulkan error in ") + what + " (code " + std::to_string(static_cast<int>(res)) + ")");
    }
}

uint32_t findMemoryType(VkPhysicalDevice physicalDevice, uint32_t typeFilter, VkMemoryPropertyFlags properties);

struct ImageResource {
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkFormat format = VK_FORMAT_UNDEFINED;

    void destroy(VkDevice device);
};

class RenderTargets {
public:
    static constexpr uint32_t kShadowSize = 2048;

    RenderTargets() = default;

    void init(VkPhysicalDevice physicalDevice, VkDevice device, VkExtent2D extent);
    void recreateSceneTargets(VkExtent2D extent);
    void destroy();

    VkRenderPass shadowRenderPass() const { return shadowRenderPass_; }
    VkFramebuffer shadowFramebuffer() const { return shadowFramebuffer_; }
    VkSampler shadowSampler() const { return shadowSampler_; }
    VkImageView shadowView() const { return shadowDepth_.view; }

    VkRenderPass sceneRenderPass() const { return sceneRenderPass_; }
    VkFramebuffer sceneFramebuffer() const { return sceneFramebuffer_; }
    VkSampler gbufferSampler() const { return gbufferSampler_; }
    VkImageView washView() const { return washImage_.view; }
    VkImageView normalDepthView() const { return normalDepthImage_.view; }
    VkExtent2D sceneExtent() const { return sceneExtent_; }

private:
    VkFormat pickDepthFormat(bool needSampled) const;
    ImageResource createImage2D(
        uint32_t width,
        uint32_t height,
        VkFormat format,
        VkImageUsageFlags usage,
        VkImageAspectFlags aspect
    ) const;
    void createShadowTargets();
    void createSceneTargets(VkExtent2D extent);
    void destroySceneTargets();

    VkPhysicalDevice physicalDevice_ = VK_NULL_HANDLE;
    VkDevice device_ = VK_NULL_HANDLE;

    VkFormat shadowFormat_ = VK_FORMAT_D32_SFLOAT;
    VkFormat sceneDepthFormat_ = VK_FORMAT_D32_SFLOAT;
    VkExtent2D sceneExtent_{1280, 720};

    ImageResource shadowDepth_;
    VkRenderPass shadowRenderPass_ = VK_NULL_HANDLE;
    VkFramebuffer shadowFramebuffer_ = VK_NULL_HANDLE;
    VkSampler shadowSampler_ = VK_NULL_HANDLE;

    ImageResource washImage_;
    ImageResource normalDepthImage_;
    ImageResource sceneDepth_;
    VkRenderPass sceneRenderPass_ = VK_NULL_HANDLE;
    VkFramebuffer sceneFramebuffer_ = VK_NULL_HANDLE;
    VkSampler gbufferSampler_ = VK_NULL_HANDLE;
};

} // namespace kubus
