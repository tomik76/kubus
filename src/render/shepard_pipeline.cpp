#include "render/shepard_pipeline.hpp"
#include "render/hud_overlay.hpp"
#include "world/terrain.hpp"

#include <array>
#include <cstddef>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace kubus {

VkShaderModule ShepardPipeline::loadShaderModule(const std::string& path) const {
    std::ifstream file(path, std::ios::ate | std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open SPIR-V shader: " + path);
    }
    const std::streamsize fileSize = file.tellg();
    if (fileSize <= 0 || (fileSize % 4) != 0) {
        throw std::runtime_error("Invalid SPIR-V file size: " + path);
    }
    std::vector<uint32_t> code(static_cast<size_t>(fileSize) / 4);
    file.seekg(0);
    file.read(reinterpret_cast<char*>(code.data()), fileSize);

    VkShaderModuleCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    ci.codeSize = static_cast<size_t>(fileSize);
    ci.pCode = code.data();

    VkShaderModule mod = VK_NULL_HANDLE;
    vkCheck(vkCreateShaderModule(device_, &ci, nullptr, &mod), path.c_str());
    return mod;
}

void ShepardPipeline::init(
    VkDevice device,
    const std::string& shaderDir,
    const RenderTargets& targets,
    VkRenderPass presentRenderPass,
    VkBuffer sceneUboBuffer
) {
    device_ = device;

    // Descriptor pool
    std::array<VkDescriptorPoolSize, 2> poolSizes{{
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1},
        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 3}
    }};
    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.maxSets = 2;
    poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
    poolInfo.pPoolSizes = poolSizes.data();
    vkCheck(vkCreateDescriptorPool(device_, &poolInfo, nullptr, &descriptorPool_), "vkCreateDescriptorPool");

    // Scene set layout (binding 0 = SceneUBO, binding 1 = shadowMap)
    std::array<VkDescriptorSetLayoutBinding, 2> sceneBindings{};
    sceneBindings[0].binding = 0;
    sceneBindings[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    sceneBindings[0].descriptorCount = 1;
    sceneBindings[0].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    sceneBindings[1].binding = 1;
    sceneBindings[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    sceneBindings[1].descriptorCount = 1;
    sceneBindings[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo sceneDsl{};
    sceneDsl.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    sceneDsl.bindingCount = static_cast<uint32_t>(sceneBindings.size());
    sceneDsl.pBindings = sceneBindings.data();
    vkCheck(vkCreateDescriptorSetLayout(device_, &sceneDsl, nullptr, &sceneSetLayout_), "sceneDSL");

    // Composite set layout (binding 0 = gWash, binding 1 = gNormalDepth)
    std::array<VkDescriptorSetLayoutBinding, 2> compBindings{};
    compBindings[0].binding = 0;
    compBindings[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    compBindings[0].descriptorCount = 1;
    compBindings[0].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    compBindings[1].binding = 1;
    compBindings[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    compBindings[1].descriptorCount = 1;
    compBindings[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo compDsl{};
    compDsl.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    compDsl.bindingCount = static_cast<uint32_t>(compBindings.size());
    compDsl.pBindings = compBindings.data();
    vkCheck(vkCreateDescriptorSetLayout(device_, &compDsl, nullptr, &compositeSetLayout_), "compositeDSL");

    // Allocate descriptor sets
    std::array<VkDescriptorSetLayout, 2> layouts{{sceneSetLayout_, compositeSetLayout_}};
    std::array<VkDescriptorSet, 2> sets{};
    VkDescriptorSetAllocateInfo alloc{};
    alloc.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    alloc.descriptorPool = descriptorPool_;
    alloc.descriptorSetCount = static_cast<uint32_t>(layouts.size());
    alloc.pSetLayouts = layouts.data();
    vkCheck(vkAllocateDescriptorSets(device_, &alloc, sets.data()), "vkAllocateDescriptorSets");
    sceneSet_ = sets[0];
    compositeSet_ = sets[1];

    // Write Scene descriptors
    VkDescriptorBufferInfo uboInfo{sceneUboBuffer, 0, sizeof(SceneUBO)};
    VkDescriptorImageInfo shadowImgInfo{targets.shadowSampler(), targets.shadowView(), VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
    std::array<VkWriteDescriptorSet, 2> sceneWrites{};
    sceneWrites[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    sceneWrites[0].dstSet = sceneSet_;
    sceneWrites[0].dstBinding = 0;
    sceneWrites[0].descriptorCount = 1;
    sceneWrites[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    sceneWrites[0].pBufferInfo = &uboInfo;

    sceneWrites[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    sceneWrites[1].dstSet = sceneSet_;
    sceneWrites[1].dstBinding = 1;
    sceneWrites[1].descriptorCount = 1;
    sceneWrites[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    sceneWrites[1].pImageInfo = &shadowImgInfo;
    vkUpdateDescriptorSets(device_, static_cast<uint32_t>(sceneWrites.size()), sceneWrites.data(), 0, nullptr);

    updateCompositeDescriptors(targets);

    // Pipeline layouts
    VkPushConstantRange shadowPc{VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(glm::mat4)};
    VkPipelineLayoutCreateInfo shadowPli{};
    shadowPli.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    shadowPli.pushConstantRangeCount = 1;
    shadowPli.pPushConstantRanges = &shadowPc;
    vkCheck(vkCreatePipelineLayout(device_, &shadowPli, nullptr, &shadowLayout_), "shadowLayout");

    VkPushConstantRange objPc{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(ObjectPC)};
    VkPipelineLayoutCreateInfo scenePli{};
    scenePli.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    scenePli.setLayoutCount = 1;
    scenePli.pSetLayouts = &sceneSetLayout_;
    scenePli.pushConstantRangeCount = 1;
    scenePli.pPushConstantRanges = &objPc;
    vkCheck(vkCreatePipelineLayout(device_, &scenePli, nullptr, &sceneLayout_), "sceneLayout");

    VkPushConstantRange compPc{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(CompositePC)};
    VkPipelineLayoutCreateInfo compPli{};
    compPli.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    compPli.setLayoutCount = 1;
    compPli.pSetLayouts = &compositeSetLayout_;
    compPli.pushConstantRangeCount = 1;
    compPli.pPushConstantRanges = &compPc;
    vkCheck(vkCreatePipelineLayout(device_, &compPli, nullptr, &compositeLayout_), "compositeLayout");

    VkPipelineLayoutCreateInfo hudPli{};
    hudPli.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    vkCheck(vkCreatePipelineLayout(device_, &hudPli, nullptr, &hudLayout_), "hudLayout");

    // Shared Vertex description
    VkVertexInputBindingDescription meshBinding{0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
    std::array<VkVertexInputAttributeDescription, 4> meshAttrs{{
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<uint32_t>(offsetof(Vertex, pos))},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, static_cast<uint32_t>(offsetof(Vertex, normal))},
        {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, static_cast<uint32_t>(offsetof(Vertex, color))},
        {3, 0, VK_FORMAT_R32G32_SFLOAT, static_cast<uint32_t>(offsetof(Vertex, uv))}
    }};

    VkPipelineVertexInputStateCreateInfo meshVI{};
    meshVI.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    meshVI.vertexBindingDescriptionCount = 1;
    meshVI.pVertexBindingDescriptions = &meshBinding;
    meshVI.vertexAttributeDescriptionCount = static_cast<uint32_t>(meshAttrs.size());
    meshVI.pVertexAttributeDescriptions = meshAttrs.data();

    VkPipelineInputAssemblyStateCreateInfo ia{};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineViewportStateCreateInfo vp{};
    vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    vp.viewportCount = 1;
    vp.scissorCount = 1;

    VkPipelineMultisampleStateCreateInfo ms{};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    std::array<VkDynamicState, 2> dynStates{{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR}};
    VkPipelineDynamicStateCreateInfo dyn{};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dyn.dynamicStateCount = static_cast<uint32_t>(dynStates.size());
    dyn.pDynamicStates = dynStates.data();

    auto makeStages = [&](const std::string& vName, const std::string& fName) {
        std::array<VkPipelineShaderStageCreateInfo, 2> stages{};
        stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = loadShaderModule(shaderDir + "/" + vName);
        stages[0].pName = "main";

        stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = loadShaderModule(shaderDir + "/" + fName);
        stages[1].pName = "main";
        return stages;
    };

    // 1. Shadow pipeline
    {
        auto stages = makeStages("shadow.vert.spv", "shadow.frag.spv");
        VkPipelineRasterizationStateCreateInfo rs{};
        rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rs.polygonMode = VK_POLYGON_MODE_FILL;
        rs.cullMode = VK_CULL_MODE_NONE;
        rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        rs.depthBiasEnable = VK_TRUE;
        rs.depthBiasConstantFactor = 1.75f;
        rs.depthBiasSlopeFactor = 2.0f;
        rs.lineWidth = 1.0f;

        VkPipelineDepthStencilStateCreateInfo ds{};
        ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        ds.depthTestEnable = VK_TRUE;
        ds.depthWriteEnable = VK_TRUE;
        ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;

        VkPipelineColorBlendStateCreateInfo cb{};
        cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        cb.attachmentCount = 0;

        VkGraphicsPipelineCreateInfo pi{};
        pi.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pi.stageCount = 2;
        pi.pStages = stages.data();
        pi.pVertexInputState = &meshVI;
        pi.pInputAssemblyState = &ia;
        pi.pViewportState = &vp;
        pi.pRasterizationState = &rs;
        pi.pMultisampleState = &ms;
        pi.pDepthStencilState = &ds;
        pi.pColorBlendState = &cb;
        pi.pDynamicState = &dyn;
        pi.layout = shadowLayout_;
        pi.renderPass = targets.shadowRenderPass();
        vkCheck(vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pi, nullptr, &shadowPipeline_), "shadowPipeline");

        vkDestroyShaderModule(device_, stages[0].module, nullptr);
        vkDestroyShaderModule(device_, stages[1].module, nullptr);
    }

    // 2. Scene & Water pipelines (MRT G-buffer)
    {
        VkPipelineRasterizationStateCreateInfo rs{};
        rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rs.polygonMode = VK_POLYGON_MODE_FILL;
        rs.cullMode = VK_CULL_MODE_NONE;
        rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        rs.lineWidth = 1.0f;

        VkPipelineDepthStencilStateCreateInfo ds{};
        ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
        ds.depthTestEnable = VK_TRUE;
        ds.depthWriteEnable = VK_TRUE;
        ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;

        std::array<VkPipelineColorBlendAttachmentState, 2> cba{};
        cba[0].colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        cba[1] = cba[0];

        VkPipelineColorBlendStateCreateInfo cb{};
        cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        cb.attachmentCount = static_cast<uint32_t>(cba.size());
        cb.pAttachments = cba.data();

        auto sceneStages = makeStages("scene.vert.spv", "scene.frag.spv");
        VkGraphicsPipelineCreateInfo pi{};
        pi.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pi.stageCount = 2;
        pi.pStages = sceneStages.data();
        pi.pVertexInputState = &meshVI;
        pi.pInputAssemblyState = &ia;
        pi.pViewportState = &vp;
        pi.pRasterizationState = &rs;
        pi.pMultisampleState = &ms;
        pi.pDepthStencilState = &ds;
        pi.pColorBlendState = &cb;
        pi.pDynamicState = &dyn;
        pi.layout = sceneLayout_;
        pi.renderPass = targets.sceneRenderPass();
        vkCheck(vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pi, nullptr, &scenePipeline_), "scenePipeline");
        vkDestroyShaderModule(device_, sceneStages[0].module, nullptr);
        vkDestroyShaderModule(device_, sceneStages[1].module, nullptr);

        auto waterStages = makeStages("water.vert.spv", "water.frag.spv");
        pi.pStages = waterStages.data();
        vkCheck(vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pi, nullptr, &waterPipeline_), "waterPipeline");
        vkDestroyShaderModule(device_, waterStages[0].module, nullptr);
        vkDestroyShaderModule(device_, waterStages[1].module, nullptr);
    }

    // 3. E.H. Shepard full-screen composite pipeline
    {
        auto stages = makeStages("shepard_composite.vert.spv", "shepard_composite.frag.spv");
        VkPipelineVertexInputStateCreateInfo emptyVI{};
        emptyVI.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

        VkPipelineRasterizationStateCreateInfo rs{};
        rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rs.polygonMode = VK_POLYGON_MODE_FILL;
        rs.cullMode = VK_CULL_MODE_NONE;
        rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        rs.lineWidth = 1.0f;

        VkPipelineDepthStencilStateCreateInfo ds{};
        ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;

        VkPipelineColorBlendAttachmentState cba{};
        cba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

        VkPipelineColorBlendStateCreateInfo cb{};
        cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        cb.attachmentCount = 1;
        cb.pAttachments = &cba;

        VkGraphicsPipelineCreateInfo pi{};
        pi.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pi.stageCount = 2;
        pi.pStages = stages.data();
        pi.pVertexInputState = &emptyVI;
        pi.pInputAssemblyState = &ia;
        pi.pViewportState = &vp;
        pi.pRasterizationState = &rs;
        pi.pMultisampleState = &ms;
        pi.pDepthStencilState = &ds;
        pi.pColorBlendState = &cb;
        pi.pDynamicState = &dyn;
        pi.layout = compositeLayout_;
        pi.renderPass = presentRenderPass;
        vkCheck(vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pi, nullptr, &compositePipeline_), "compositePipeline");

        vkDestroyShaderModule(device_, stages[0].module, nullptr);
        vkDestroyShaderModule(device_, stages[1].module, nullptr);
    }

    // 4. HUD alpha-blended overlay pipeline
    {
        auto stages = makeStages("hud.vert.spv", "hud.frag.spv");
        VkVertexInputBindingDescription hudBinding{0, sizeof(HudVertex), VK_VERTEX_INPUT_RATE_VERTEX};
        std::array<VkVertexInputAttributeDescription, 3> hudAttrs{{
            {0, 0, VK_FORMAT_R32G32_SFLOAT, static_cast<uint32_t>(offsetof(HudVertex, pos))},
            {1, 0, VK_FORMAT_R32G32_SFLOAT, static_cast<uint32_t>(offsetof(HudVertex, uv))},
            {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, static_cast<uint32_t>(offsetof(HudVertex, color))}
        }};

        VkPipelineVertexInputStateCreateInfo hudVI{};
        hudVI.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
        hudVI.vertexBindingDescriptionCount = 1;
        hudVI.pVertexBindingDescriptions = &hudBinding;
        hudVI.vertexAttributeDescriptionCount = static_cast<uint32_t>(hudAttrs.size());
        hudVI.pVertexAttributeDescriptions = hudAttrs.data();

        VkPipelineRasterizationStateCreateInfo rs{};
        rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
        rs.polygonMode = VK_POLYGON_MODE_FILL;
        rs.cullMode = VK_CULL_MODE_NONE;
        rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        rs.lineWidth = 1.0f;

        VkPipelineDepthStencilStateCreateInfo ds{};
        ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;

        VkPipelineColorBlendAttachmentState cba{};
        cba.blendEnable = VK_TRUE;
        cba.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        cba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        cba.colorBlendOp = VK_BLEND_OP_ADD;
        cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        cba.alphaBlendOp = VK_BLEND_OP_ADD;
        cba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

        VkPipelineColorBlendStateCreateInfo cb{};
        cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
        cb.attachmentCount = 1;
        cb.pAttachments = &cba;

        VkGraphicsPipelineCreateInfo pi{};
        pi.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
        pi.stageCount = 2;
        pi.pStages = stages.data();
        pi.pVertexInputState = &hudVI;
        pi.pInputAssemblyState = &ia;
        pi.pViewportState = &vp;
        pi.pRasterizationState = &rs;
        pi.pMultisampleState = &ms;
        pi.pDepthStencilState = &ds;
        pi.pColorBlendState = &cb;
        pi.pDynamicState = &dyn;
        pi.layout = hudLayout_;
        pi.renderPass = presentRenderPass;
        vkCheck(vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &pi, nullptr, &hudPipeline_), "hudPipeline");

        vkDestroyShaderModule(device_, stages[0].module, nullptr);
        vkDestroyShaderModule(device_, stages[1].module, nullptr);
    }
}

void ShepardPipeline::updateCompositeDescriptors(const RenderTargets& targets) {
    VkDescriptorImageInfo washInfo{targets.gbufferSampler(), targets.washView(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkDescriptorImageInfo ndInfo{targets.gbufferSampler(), targets.normalDepthView(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};

    std::array<VkWriteDescriptorSet, 2> writes{};
    writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[0].dstSet = compositeSet_;
    writes[0].dstBinding = 0;
    writes[0].descriptorCount = 1;
    writes[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    writes[0].pImageInfo = &washInfo;

    writes[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[1].dstSet = compositeSet_;
    writes[1].dstBinding = 1;
    writes[1].descriptorCount = 1;
    writes[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    writes[1].pImageInfo = &ndInfo;

    vkUpdateDescriptorSets(device_, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);
}

void ShepardPipeline::destroy() {
    auto killPipe = [&](VkPipeline& p) {
        if (p != VK_NULL_HANDLE) {
            vkDestroyPipeline(device_, p, nullptr);
            p = VK_NULL_HANDLE;
        }
    };
    auto killLayout = [&](VkPipelineLayout& l) {
        if (l != VK_NULL_HANDLE) {
            vkDestroyPipelineLayout(device_, l, nullptr);
            l = VK_NULL_HANDLE;
        }
    };

    killPipe(hudPipeline_);
    killPipe(compositePipeline_);
    killPipe(waterPipeline_);
    killPipe(scenePipeline_);
    killPipe(shadowPipeline_);

    killLayout(hudLayout_);
    killLayout(compositeLayout_);
    killLayout(sceneLayout_);
    killLayout(shadowLayout_);

    if (compositeSetLayout_ != VK_NULL_HANDLE) {
        vkDestroyDescriptorSetLayout(device_, compositeSetLayout_, nullptr);
        compositeSetLayout_ = VK_NULL_HANDLE;
    }
    if (sceneSetLayout_ != VK_NULL_HANDLE) {
        vkDestroyDescriptorSetLayout(device_, sceneSetLayout_, nullptr);
        sceneSetLayout_ = VK_NULL_HANDLE;
    }
    if (descriptorPool_ != VK_NULL_HANDLE) {
        vkDestroyDescriptorPool(device_, descriptorPool_, nullptr);
        descriptorPool_ = VK_NULL_HANDLE;
    }
}

} // namespace kubus
