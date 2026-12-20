#pragma once

#include "render/render_targets.hpp"

#include <glm/glm.hpp>
#include <string>
#include <vulkan/vulkan.h>

namespace kubus {

struct SceneUBO {
    glm::mat4 view{1.0f};
    glm::mat4 proj{1.0f};
    glm::mat4 lightViewProj{1.0f};
    glm::vec4 sunDir{0.45f, 0.78f, 0.42f, 0.0f};
    glm::vec4 cameraPos{0.0f, 5.0f, 10.0f, 0.2f};
    glm::vec4 params{120.0f, 1280.0f, 720.0f, 1.0f};
};

struct ObjectPC {
    glm::mat4 model{1.0f};
    glm::vec4 tint{1.0f, 1.0f, 1.0f, 0.0f};
};

struct CompositePC {
    glm::vec4 resolutionTime{1280.0f, 720.0f, 0.0f, 1.0f};
    glm::vec4 sunInfo{0.45f, 0.78f, 0.42f, 120.0f};
    glm::vec4 extra{0.0f, 0.0f, 0.0f, 0.0f};
};

class ShepardPipeline {
public:
    ShepardPipeline() = default;

    void init(
        VkDevice device,
        const std::string& shaderDir,
        const RenderTargets& targets,
        VkRenderPass presentRenderPass,
        VkBuffer sceneUboBuffer
    );
    void updateCompositeDescriptors(const RenderTargets& targets);
    void destroy();

    VkPipeline shadowPipeline() const { return shadowPipeline_; }
    VkPipelineLayout shadowLayout() const { return shadowLayout_; }

    VkPipeline scenePipeline() const { return scenePipeline_; }
    VkPipeline waterPipeline() const { return waterPipeline_; }
    VkPipelineLayout sceneLayout() const { return sceneLayout_; }
    VkDescriptorSet sceneDescriptorSet() const { return sceneSet_; }

    VkPipeline compositePipeline() const { return compositePipeline_; }
    VkPipelineLayout compositeLayout() const { return compositeLayout_; }
    VkDescriptorSet compositeDescriptorSet() const { return compositeSet_; }

    VkPipeline hudPipeline() const { return hudPipeline_; }
    VkPipelineLayout hudLayout() const { return hudLayout_; }

private:
    VkShaderModule loadShaderModule(const std::string& path) const;

    VkDevice device_ = VK_NULL_HANDLE;
    VkDescriptorPool descriptorPool_ = VK_NULL_HANDLE;

    VkDescriptorSetLayout sceneSetLayout_ = VK_NULL_HANDLE;
    VkDescriptorSet sceneSet_ = VK_NULL_HANDLE;

    VkDescriptorSetLayout compositeSetLayout_ = VK_NULL_HANDLE;
    VkDescriptorSet compositeSet_ = VK_NULL_HANDLE;

    VkPipelineLayout shadowLayout_ = VK_NULL_HANDLE;
    VkPipeline shadowPipeline_ = VK_NULL_HANDLE;

    VkPipelineLayout sceneLayout_ = VK_NULL_HANDLE;
    VkPipeline scenePipeline_ = VK_NULL_HANDLE;
    VkPipeline waterPipeline_ = VK_NULL_HANDLE;

    VkPipelineLayout compositeLayout_ = VK_NULL_HANDLE;
    VkPipeline compositePipeline_ = VK_NULL_HANDLE;

    VkPipelineLayout hudLayout_ = VK_NULL_HANDLE;
    VkPipeline hudPipeline_ = VK_NULL_HANDLE;
};

} // namespace kubus
