#pragma once

#include "game/camera_rig.hpp"
#include "game/collectibles.hpp"
#include "game/game_state.hpp"
#include "game/player_controller.hpp"
#include "render/hud_overlay.hpp"
#include "render/render_targets.hpp"
#include "render/shepard_pipeline.hpp"
#include "world/bear_mesh.hpp"
#include "world/particles.hpp"
#include "world/terrain.hpp"
#include "world/world_props.hpp"

#include <cstdint>
#include <glm/glm.hpp>
#include <string>
#include <vector>
#include <vulkan/vulkan.h>
#include <xcb/xcb.h>
#include <xcb/xcb_keysyms.h>

namespace kubus {

struct BufferResource {
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    void* mapped = nullptr;

    void destroy(VkDevice device);
};

struct GpuMesh {
    BufferResource vbo;
    BufferResource ibo;
    uint32_t indexCount = 0;

    void destroy(VkDevice device);
};

struct BearGpuMeshes {
    GpuMesh torso;
    GpuMesh head;
    GpuMesh leftArm;
    GpuMesh rightArm;
    GpuMesh leftLeg;
    GpuMesh rightLeg;

    void destroy(VkDevice device);
};

class KubusApp {
public:
    KubusApp() = default;
    ~KubusApp();

    void run();

private:
    static constexpr size_t kMaxParticleVerts = 8192;
    static constexpr size_t kMaxParticleIndices = 16384;
    static constexpr size_t kMaxHudVerts = 65536;

    std::string resolveShaderDir() const;

    void initWindow();
    void initVulkan();
    void initWorldAndBuffers();
    void createSwapchain();
    void createPresentRenderPass();
    void createPresentFramebuffers();
    void recreateSwapchain();
    void destroySwapchain();

    BufferResource createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, bool persistentMap) const;
    GpuMesh uploadMesh(const MeshData& data) const;

    void resetGame();
    void processEvents();
    void updateSimulation(float dt);
    void drawFrame();
    void recordCommandBuffer(uint32_t imageIndex);

    void cleanup();

    // XCB Linux window state
    xcb_connection_t* conn_ = nullptr;
    xcb_screen_t* screen_ = nullptr;
    xcb_window_t window_ = 0;
    xcb_atom_t wmDeleteWin_ = 0;
    xcb_key_symbols_t* keySymbols_ = nullptr;
    uint32_t windowWidth_ = 1280;
    uint32_t windowHeight_ = 720;
    bool running_ = true;
    bool pendingResize_ = false;
    bool dragging_ = false;
    int lastMouseX_ = 0;
    int lastMouseY_ = 0;

    // Vulkan core
    VkInstance instance_ = VK_NULL_HANDLE;
    VkSurfaceKHR surface_ = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice_ = VK_NULL_HANDLE;
    VkDevice device_ = VK_NULL_HANDLE;
    VkQueue graphicsQueue_ = VK_NULL_HANDLE;
    uint32_t graphicsQueueFamily_ = 0;

    VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
    VkFormat swapchainFormat_ = VK_FORMAT_B8G8R8A8_UNORM;
    VkExtent2D swapchainExtent_{1280, 720};
    std::vector<VkImage> swapchainImages_;
    std::vector<VkImageView> swapchainViews_;
    VkRenderPass presentRenderPass_ = VK_NULL_HANDLE;
    std::vector<VkFramebuffer> presentFramebuffers_;

    VkCommandPool commandPool_ = VK_NULL_HANDLE;
    VkCommandBuffer commandBuffer_ = VK_NULL_HANDLE;
    VkSemaphore imageAvailableSem_ = VK_NULL_HANDLE;
    VkSemaphore renderFinishedSem_ = VK_NULL_HANDLE;
    VkFence inFlightFence_ = VK_NULL_HANDLE;

    // Renderer resources
    RenderTargets targets_;
    ShepardPipeline pipelines_;
    BufferResource uboBuffer_;
    GpuMesh terrainGpu_;
    GpuMesh propsGpu_;
    GpuMesh waterGpu_;
    GpuMesh honeyPotGpu_;
    BearGpuMeshes bearGpu_;
    BufferResource particleVbo_;
    BufferResource particleIbo_;
    uint32_t particleIndexCount_ = 0;
    BufferResource hudVbo_;
    uint32_t hudVertexCount_ = 0;

    // Game & world state
    std::vector<CircleCollider> colliders_;
    GameState gameState_;
    PlayerController player_;
    CameraRig camera_;
    Collectibles collectibles_;
    Particles particles_;
    HudOverlay hud_;
    InputState input_;

    glm::mat4 lightViewProj_{1.0f};
    glm::vec3 sunDir_{0.46f, 0.79f, 0.40f};
    bool hasCompassTarget_ = false;
    float compassAngleRad_ = 0.0f;
};

} // namespace kubus
