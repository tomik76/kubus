#include "app/kubus_app.hpp"
#include "world/water.hpp"
#include <X11/keysym.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <glm/gtc/matrix_transform.hpp>
#include <limits>
#include <stdexcept>

namespace kubus {

void BufferResource::destroy(VkDevice device) {
    if (mapped != nullptr && memory != VK_NULL_HANDLE) {
        vkUnmapMemory(device, memory);
        mapped = nullptr;
    }
    if (buffer != VK_NULL_HANDLE) {
        vkDestroyBuffer(device, buffer, nullptr);
        buffer = VK_NULL_HANDLE;
    }
    if (memory != VK_NULL_HANDLE) {
        vkFreeMemory(device, memory, nullptr);
        memory = VK_NULL_HANDLE;
    }
}

void GpuMesh::destroy(VkDevice device) {
    vbo.destroy(device);
    ibo.destroy(device);
    indexCount = 0;
}

void BearGpuMeshes::destroy(VkDevice device) {
    torso.destroy(device);
    head.destroy(device);
    leftArm.destroy(device);
    rightArm.destroy(device);
    leftLeg.destroy(device);
    rightLeg.destroy(device);
}

KubusApp::~KubusApp() {
    cleanup();
}

std::string KubusApp::resolveShaderDir() const {
    const std::filesystem::path exePath = std::filesystem::read_symlink("/proc/self/exe");
    const std::filesystem::path shaderDir = exePath.parent_path() / "shaders" / "kubus";
    return shaderDir.string();
}

void KubusApp::run() {
    sunDir_ = glm::normalize(glm::vec3(0.46f, 0.79f, 0.40f));

    initWindow();
    initVulkan();
    initWorldAndBuffers();
    resetGame();

    auto prevTime = std::chrono::steady_clock::now();
    while (running_) {
        processEvents();
        if (!running_) {
            break;
        }

        const auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - prevTime).count();
        prevTime = now;
        dt = std::clamp(dt, 0.0f, 0.05f);

        if (windowWidth_ == 0 || windowHeight_ == 0) {
            continue;
        }

        updateSimulation(dt);
        drawFrame();
    }

    if (device_ != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(device_);
    }
}

void KubusApp::initWindow() {
    int screenNum = 0;
    conn_ = xcb_connect(nullptr, &screenNum);
    if (xcb_connection_has_error(conn_)) {
        throw std::runtime_error("Failed to connect to X11/XCB display");
    }

    const xcb_setup_t* setup = xcb_get_setup(conn_);
    xcb_screen_iterator_t iter = xcb_setup_roots_iterator(setup);
    for (int i = 0; i < screenNum; ++i) {
        xcb_screen_next(&iter);
    }
    screen_ = iter.data;

    window_ = xcb_generate_id(conn_);
    const uint32_t valueMask = XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK;
    const uint32_t eventMask =
        XCB_EVENT_MASK_EXPOSURE |
        XCB_EVENT_MASK_STRUCTURE_NOTIFY |
        XCB_EVENT_MASK_KEY_PRESS |
        XCB_EVENT_MASK_KEY_RELEASE |
        XCB_EVENT_MASK_BUTTON_PRESS |
        XCB_EVENT_MASK_BUTTON_RELEASE |
        XCB_EVENT_MASK_POINTER_MOTION;
    const uint32_t valueList[2] = {screen_->white_pixel, eventMask};

    xcb_create_window(
        conn_,
        XCB_COPY_FROM_PARENT,
        window_,
        screen_->root,
        0, 0,
        static_cast<uint16_t>(windowWidth_),
        static_cast<uint16_t>(windowHeight_),
        0,
        XCB_WINDOW_CLASS_INPUT_OUTPUT,
        screen_->root_visual,
        valueMask,
        valueList
    );

    // Window title
    const char* title = "Kubus - Hundred Acre Wood (E.H. Shepard)";
    xcb_change_property(conn_, XCB_PROP_MODE_REPLACE, window_, XCB_ATOM_WM_NAME, XCB_ATOM_STRING, 8, static_cast<uint32_t>(std::strlen(title)), title);

    // Handle window close button (WM_DELETE_WINDOW)
    xcb_intern_atom_cookie_t protoCookie = xcb_intern_atom(conn_, 1, 12, "WM_PROTOCOLS");
    xcb_intern_atom_cookie_t delCookie = xcb_intern_atom(conn_, 0, 16, "WM_DELETE_WINDOW");
    xcb_intern_atom_reply_t* protoReply = xcb_intern_atom_reply(conn_, protoCookie, nullptr);
    xcb_intern_atom_reply_t* delReply = xcb_intern_atom_reply(conn_, delCookie, nullptr);
    if (protoReply && delReply) {
        wmDeleteWin_ = delReply->atom;
        xcb_change_property(conn_, XCB_PROP_MODE_REPLACE, window_, protoReply->atom, XCB_ATOM_ATOM, 32, 1, &wmDeleteWin_);
    }
    std::free(protoReply);
    std::free(delReply);

    keySymbols_ = xcb_key_symbols_alloc(conn_);
    xcb_map_window(conn_, window_);
    xcb_flush(conn_);
}

void KubusApp::initVulkan() {
    VkApplicationInfo appInfo{};
    appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    appInfo.pApplicationName = "kubus";
    appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.pEngineName = "kubus-shepard";
    appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
    appInfo.apiVersion = VK_API_VERSION_1_1;

    const std::array<const char*, 2> instExts{{
        VK_KHR_SURFACE_EXTENSION_NAME,
        VK_KHR_XCB_SURFACE_EXTENSION_NAME
    }};

    VkInstanceCreateInfo instInfo{};
    instInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    instInfo.pApplicationInfo = &appInfo;
    instInfo.enabledExtensionCount = static_cast<uint32_t>(instExts.size());
    instInfo.ppEnabledExtensionNames = instExts.data();
    vkCheck(vkCreateInstance(&instInfo, nullptr, &instance_), "vkCreateInstance");

    VkXcbSurfaceCreateInfoKHR surfInfo{};
    surfInfo.sType = VK_STRUCTURE_TYPE_XCB_SURFACE_CREATE_INFO_KHR;
    surfInfo.connection = conn_;
    surfInfo.window = window_;
    vkCheck(vkCreateXcbSurfaceKHR(instance_, &surfInfo, nullptr, &surface_), "vkCreateXcbSurfaceKHR");

    // Pick physical device supporting swapchain + graphics/present queue
    uint32_t devCount = 0;
    vkCheck(vkEnumeratePhysicalDevices(instance_, &devCount, nullptr), "vkEnumeratePhysicalDevices(count)");
    if (devCount == 0) {
        throw std::runtime_error("No Vulkan physical devices found");
    }
    std::vector<VkPhysicalDevice> devices(devCount);
    vkCheck(vkEnumeratePhysicalDevices(instance_, &devCount, devices.data()), "vkEnumeratePhysicalDevices(list)");

    auto deviceSupports = [&](VkPhysicalDevice pd, uint32_t& outQueueFamily) -> bool {
        uint32_t extCount = 0;
        vkEnumerateDeviceExtensionProperties(pd, nullptr, &extCount, nullptr);
        std::vector<VkExtensionProperties> exts(extCount);
        vkEnumerateDeviceExtensionProperties(pd, nullptr, &extCount, exts.data());
        bool hasSwapchain = false;
        for (const auto& e : exts) {
            if (std::strcmp(e.extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0) {
                hasSwapchain = true;
                break;
            }
        }
        if (!hasSwapchain) return false;

        uint32_t qCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(pd, &qCount, nullptr);
        std::vector<VkQueueFamilyProperties> qProps(qCount);
        vkGetPhysicalDeviceQueueFamilyProperties(pd, &qCount, qProps.data());
        for (uint32_t i = 0; i < qCount; ++i) {
            VkBool32 presentSupport = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(pd, i, surface_, &presentSupport);
            if ((qProps[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && presentSupport == VK_TRUE) {
                outQueueFamily = i;
                return true;
            }
        }
        return false;
    };

    int bestScore = -1;
    for (VkPhysicalDevice pd : devices) {
        uint32_t qf = 0;
        if (!deviceSupports(pd, qf)) continue;
        VkPhysicalDeviceProperties props{};
        vkGetPhysicalDeviceProperties(pd, &props);
        int score = 1;
        if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) score = 3;
        else if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) score = 2;
        if (score > bestScore) {
            bestScore = score;
            physicalDevice_ = pd;
            graphicsQueueFamily_ = qf;
        }
    }
    if (physicalDevice_ == VK_NULL_HANDLE) {
        throw std::runtime_error("No suitable Vulkan GPU with graphics + XCB present support found");
    }

    float priority = 1.0f;
    VkDeviceQueueCreateInfo qci{};
    qci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    qci.queueFamilyIndex = graphicsQueueFamily_;
    qci.queueCount = 1;
    qci.pQueuePriorities = &priority;

    const std::array<const char*, 1> devExts{{VK_KHR_SWAPCHAIN_EXTENSION_NAME}};
    VkDeviceCreateInfo dci{};
    dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;
    dci.enabledExtensionCount = static_cast<uint32_t>(devExts.size());
    dci.ppEnabledExtensionNames = devExts.data();
    vkCheck(vkCreateDevice(physicalDevice_, &dci, nullptr, &device_), "vkCreateDevice");
    vkGetDeviceQueue(device_, graphicsQueueFamily_, 0, &graphicsQueue_);

    createSwapchain();
    createPresentRenderPass();
    createPresentFramebuffers();

    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    poolInfo.queueFamilyIndex = graphicsQueueFamily_;
    vkCheck(vkCreateCommandPool(device_, &poolInfo, nullptr, &commandPool_), "vkCreateCommandPool");

    VkCommandBufferAllocateInfo cbInfo{};
    cbInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cbInfo.commandPool = commandPool_;
    cbInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cbInfo.commandBufferCount = 1;
    vkCheck(vkAllocateCommandBuffers(device_, &cbInfo, &commandBuffer_), "vkAllocateCommandBuffers");

    VkSemaphoreCreateInfo semInfo{};
    semInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    vkCheck(vkCreateSemaphore(device_, &semInfo, nullptr, &imageAvailableSem_), "vkCreateSemaphore(acq)");
    vkCheck(vkCreateSemaphore(device_, &semInfo, nullptr, &renderFinishedSem_), "vkCreateSemaphore(fin)");

    VkFenceCreateInfo fenceInfo{};
    fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    vkCheck(vkCreateFence(device_, &fenceInfo, nullptr, &inFlightFence_), "vkCreateFence");

    uboBuffer_ = createBuffer(sizeof(SceneUBO), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, true);
    targets_.init(physicalDevice_, device_, swapchainExtent_);
    pipelines_.init(device_, resolveShaderDir(), targets_, presentRenderPass_, uboBuffer_.buffer);
}

void KubusApp::createSwapchain() {
    VkSurfaceCapabilitiesKHR caps{};
    vkCheck(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice_, surface_, &caps), "getSurfaceCaps");

    uint32_t fmtCount = 0;
    vkCheck(vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &fmtCount, nullptr), "getSurfaceFormats(count)");
    std::vector<VkSurfaceFormatKHR> fmts(fmtCount);
    vkCheck(vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice_, surface_, &fmtCount, fmts.data()), "getSurfaceFormats(list)");

    // Prefer UNORM so E.H. Shepard hex parchment & sepia ink colors appear accurately without double gamma
    VkSurfaceFormatKHR chosen = fmts[0];
    for (const auto& f : fmts) {
        if ((f.format == VK_FORMAT_B8G8R8A8_UNORM || f.format == VK_FORMAT_R8G8B8A8_UNORM) &&
            f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            chosen = f;
            break;
        }
    }
    swapchainFormat_ = chosen.format;

    if (caps.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
        swapchainExtent_ = caps.currentExtent;
    } else {
        swapchainExtent_.width = std::clamp(windowWidth_, caps.minImageExtent.width, caps.maxImageExtent.width);
        swapchainExtent_.height = std::clamp(windowHeight_, caps.minImageExtent.height, caps.maxImageExtent.height);
    }

    uint32_t imgCount = caps.minImageCount + 1;
    if (caps.maxImageCount > 0 && imgCount > caps.maxImageCount) {
        imgCount = caps.maxImageCount;
    }

    VkSwapchainCreateInfoKHR sci{};
    sci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    sci.surface = surface_;
    sci.minImageCount = imgCount;
    sci.imageFormat = chosen.format;
    sci.imageColorSpace = chosen.colorSpace;
    sci.imageExtent = swapchainExtent_;
    sci.imageArrayLayers = 1;
    sci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    sci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    sci.preTransform = caps.currentTransform;
    sci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    sci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    sci.clipped = VK_TRUE;
    vkCheck(vkCreateSwapchainKHR(device_, &sci, nullptr, &swapchain_), "vkCreateSwapchainKHR");

    uint32_t actualCount = 0;
    vkCheck(vkGetSwapchainImagesKHR(device_, swapchain_, &actualCount, nullptr), "getSwapchainImages(count)");
    swapchainImages_.resize(actualCount);
    vkCheck(vkGetSwapchainImagesKHR(device_, swapchain_, &actualCount, swapchainImages_.data()), "getSwapchainImages(list)");

    swapchainViews_.resize(actualCount);
    for (uint32_t i = 0; i < actualCount; ++i) {
        VkImageViewCreateInfo vci{};
        vci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        vci.image = swapchainImages_[i];
        vci.viewType = VK_IMAGE_VIEW_TYPE_2D;
        vci.format = swapchainFormat_;
        vci.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        vci.subresourceRange.baseMipLevel = 0;
        vci.subresourceRange.levelCount = 1;
        vci.subresourceRange.baseArrayLayer = 0;
        vci.subresourceRange.layerCount = 1;
        vkCheck(vkCreateImageView(device_, &vci, nullptr, &swapchainViews_[i]), "vkCreateImageView(swapchain)");
    }
}

void KubusApp::createPresentRenderPass() {
    VkAttachmentDescription att{};
    att.format = swapchainFormat_;
    att.samples = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentReference colorRef{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorRef;

    VkSubpassDependency dep{};
    dep.srcSubpass = VK_SUBPASS_EXTERNAL;
    dep.dstSubpass = 0;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep.srcAccessMask = 0;
    dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo rpi{};
    rpi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpi.attachmentCount = 1;
    rpi.pAttachments = &att;
    rpi.subpassCount = 1;
    rpi.pSubpasses = &subpass;
    rpi.dependencyCount = 1;
    rpi.pDependencies = &dep;
    vkCheck(vkCreateRenderPass(device_, &rpi, nullptr, &presentRenderPass_), "vkCreateRenderPass(present)");
}

void KubusApp::createPresentFramebuffers() {
    presentFramebuffers_.resize(swapchainViews_.size());
    for (size_t i = 0; i < swapchainViews_.size(); ++i) {
        VkFramebufferCreateInfo fbi{};
        fbi.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        fbi.renderPass = presentRenderPass_;
        fbi.attachmentCount = 1;
        fbi.pAttachments = &swapchainViews_[i];
        fbi.width = swapchainExtent_.width;
        fbi.height = swapchainExtent_.height;
        fbi.layers = 1;
        vkCheck(vkCreateFramebuffer(device_, &fbi, nullptr, &presentFramebuffers_[i]), "vkCreateFramebuffer(present)");
    }
}

void KubusApp::destroySwapchain() {
    for (VkFramebuffer fb : presentFramebuffers_) {
        vkDestroyFramebuffer(device_, fb, nullptr);
    }
    presentFramebuffers_.clear();
    for (VkImageView view : swapchainViews_) {
        vkDestroyImageView(device_, view, nullptr);
    }
    swapchainViews_.clear();
    swapchainImages_.clear();
    if (swapchain_ != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(device_, swapchain_, nullptr);
        swapchain_ = VK_NULL_HANDLE;
    }
}

void KubusApp::recreateSwapchain() {
    vkDeviceWaitIdle(device_);
    pendingResize_ = false;
    destroySwapchain();
    createSwapchain();
    createPresentFramebuffers();
    targets_.recreateSceneTargets(swapchainExtent_);
    pipelines_.updateCompositeDescriptors(targets_);
}

BufferResource KubusApp::createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, bool persistentMap) const {
    BufferResource res;
    VkBufferCreateInfo bci{};
    bci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bci.size = size;
    bci.usage = usage;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    vkCheck(vkCreateBuffer(device_, &bci, nullptr, &res.buffer), "vkCreateBuffer");

    VkMemoryRequirements memReqs{};
    vkGetBufferMemoryRequirements(device_, res.buffer, &memReqs);

    VkMemoryAllocateInfo mai{};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = memReqs.size;
    mai.memoryTypeIndex = findMemoryType(
        physicalDevice_,
        memReqs.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
    );
    vkCheck(vkAllocateMemory(device_, &mai, nullptr, &res.memory), "vkAllocateMemory(buffer)");
    vkCheck(vkBindBufferMemory(device_, res.buffer, res.memory, 0), "vkBindBufferMemory");

    if (persistentMap) {
        vkCheck(vkMapMemory(device_, res.memory, 0, size, 0, &res.mapped), "vkMapMemory");
    }
    return res;
}

GpuMesh KubusApp::uploadMesh(const MeshData& data) const {
    GpuMesh gpu;
    if (data.vertices.empty() || data.indices.empty()) {
        return gpu;
    }

    const VkDeviceSize vSize = data.vertices.size() * sizeof(Vertex);
    const VkDeviceSize iSize = data.indices.size() * sizeof(uint32_t);

    gpu.vbo = createBuffer(vSize, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, true);
    std::memcpy(gpu.vbo.mapped, data.vertices.data(), static_cast<size_t>(vSize));
    vkUnmapMemory(device_, gpu.vbo.memory);
    gpu.vbo.mapped = nullptr;

    gpu.ibo = createBuffer(iSize, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, true);
    std::memcpy(gpu.ibo.mapped, data.indices.data(), static_cast<size_t>(iSize));
    vkUnmapMemory(device_, gpu.ibo.memory);
    gpu.ibo.mapped = nullptr;

    gpu.indexCount = static_cast<uint32_t>(data.indices.size());
    return gpu;
}

void KubusApp::initWorldAndBuffers() {
    terrainGpu_ = uploadMesh(Terrain::buildMesh(128));

    WorldPropsData props = WorldProps::buildWorld();
    propsGpu_ = uploadMesh(props.staticMesh);
    colliders_ = std::move(props.colliders);

    waterGpu_ = uploadMesh(Water::buildStreamMesh(140));
    honeyPotGpu_ = uploadMesh(WorldProps::buildHoneyPotMesh());

    BearParts bp = BearMesh::buildParts();
    bearGpu_.torso = uploadMesh(bp.torso);
    bearGpu_.head = uploadMesh(bp.head);
    bearGpu_.leftArm = uploadMesh(bp.leftArm);
    bearGpu_.rightArm = uploadMesh(bp.rightArm);
    bearGpu_.leftLeg = uploadMesh(bp.leftLeg);
    bearGpu_.rightLeg = uploadMesh(bp.rightLeg);

    particleVbo_ = createBuffer(kMaxParticleVerts * sizeof(Vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, true);
    particleIbo_ = createBuffer(kMaxParticleIndices * sizeof(uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, true);
    hudVbo_ = createBuffer(kMaxHudVerts * sizeof(HudVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, true);
}

void KubusApp::resetGame() {
    gameState_.reset();
    player_.reset(glm::vec3(-11.0f, 0.0f, -2.5f), 1.5707963f);
    camera_.reset(player_.position(), 1.5707963f);
    collectibles_.reset();
}

void KubusApp::processEvents() {
    while (xcb_generic_event_t* ev = xcb_poll_for_event(conn_)) {
        const uint8_t type = ev->response_type & ~0x80u;
        switch (type) {
            case XCB_CLIENT_MESSAGE: {
                const auto* cm = reinterpret_cast<xcb_client_message_event_t*>(ev);
                if (cm->data.data32[0] == wmDeleteWin_) {
                    running_ = false;
                }
                break;
            }
            case XCB_CONFIGURE_NOTIFY: {
                const auto* cn = reinterpret_cast<xcb_configure_notify_event_t*>(ev);
                if (cn->width != windowWidth_ || cn->height != windowHeight_) {
                    windowWidth_ = cn->width;
                    windowHeight_ = cn->height;
                    if (windowWidth_ > 0 && windowHeight_ > 0) {
                        pendingResize_ = true;
                    }
                }
                break;
            }
            case XCB_BUTTON_PRESS: {
                const auto* bp = reinterpret_cast<xcb_button_press_event_t*>(ev);
                if (bp->detail == 1) {
                    dragging_ = true;
                    lastMouseX_ = bp->event_x;
                    lastMouseY_ = bp->event_y;
                }
                break;
            }
            case XCB_BUTTON_RELEASE: {
                const auto* br = reinterpret_cast<xcb_button_release_event_t*>(ev);
                if (br->detail == 1) {
                    dragging_ = false;
                }
                break;
            }
            case XCB_MOTION_NOTIFY: {
                const auto* mn = reinterpret_cast<xcb_motion_notify_event_t*>(ev);
                if (dragging_) {
                    camera_.orbit(static_cast<float>(mn->event_x - lastMouseX_), static_cast<float>(mn->event_y - lastMouseY_));
                }
                lastMouseX_ = mn->event_x;
                lastMouseY_ = mn->event_y;
                break;
            }
            case XCB_KEY_PRESS:
            case XCB_KEY_RELEASE: {
                const bool down = (type == XCB_KEY_PRESS);
                const auto* ke = reinterpret_cast<xcb_key_press_event_t*>(ev);
                const xcb_keysym_t sym = xcb_key_symbols_get_keysym(keySymbols_, ke->detail, 0);
                switch (sym) {
                    case XK_w: case XK_W: case XK_Up:    input_.moveForward = down; break;
                    case XK_s: case XK_S: case XK_Down:  input_.moveBack = down; break;
                    case XK_a: case XK_A: case XK_Left:  input_.moveLeft = down; break;
                    case XK_d: case XK_D: case XK_Right: input_.moveRight = down; break;
                    case XK_q: case XK_Q:                input_.orbitLeft = down; break;
                    case XK_e: case XK_E:                input_.orbitRight = down; break;
                    case XK_Shift_L: case XK_Shift_R:    input_.sprint = down; break;
                    case XK_space:                       input_.jumpPressed = down; break;
                    case XK_1: if (down) gameState_.setShaderMode(1); break;
                    case XK_2: if (down) gameState_.setShaderMode(2); break;
                    case XK_3: if (down) gameState_.setShaderMode(3); break;
                    case XK_4: if (down) gameState_.setShaderMode(4); break;
                    case XK_r: case XK_R: if (down) resetGame(); break;
                    case XK_Escape: if (down) running_ = false; break;
                    default: break;
                }
                break;
            }
            default:
                break;
        }
        std::free(ev);
    }
}

void KubusApp::updateSimulation(float dt) {
    gameState_.update(dt);
    camera_.orbitKeys(input_.orbitLeft, input_.orbitRight, dt);

    player_.update(
        input_,
        camera_.forwardXZ(),
        camera_.rightXZ(),
        colliders_,
        gameState_.isStumbling(),
        dt
    );
    camera_.update(player_.position(), dt);

    collectibles_.update(
        gameState_.elapsedTime(),
        dt,
        player_.position(),
        [&](const glm::vec3& potPos) {
            gameState_.collectPot();
            particles_.spawnCollectBurst(potPos);
        },
        [&](const glm::vec2& pushDir) {
            gameState_.triggerStumble(0.65f);
            player_.knockback(pushDir, 7.6f);
        }
    );

    glm::vec3 nearestPot(0.0f);
    hasCompassTarget_ = collectibles_.nearestUncollectedPot(player_.position(), nearestPot);
    if (hasCompassTarget_) {
        const glm::vec3 fwd = camera_.forwardXZ();
        const glm::vec3 right = camera_.rightXZ();
        glm::vec3 toPot = nearestPot - player_.position();
        toPot.y = 0.0f;
        const float len = glm::length(toPot);
        if (len > 1e-4f) {
            toPot /= len;
            compassAngleRad_ = std::atan2(glm::dot(right, toPot), glm::dot(fwd, toPot));
        } else {
            compassAngleRad_ = 0.0f;
        }
    }

    particles_.update(
        gameState_.elapsedTime(),
        dt,
        player_.position(),
        collectibles_.swarms(),
        hasCompassTarget_,
        nearestPot
    );
}

void KubusApp::drawFrame() {
    vkCheck(vkWaitForFences(device_, 1, &inFlightFence_, VK_TRUE, UINT64_MAX), "vkWaitForFences");

    if (pendingResize_) {
        recreateSwapchain();
    }

    uint32_t imageIndex = 0;
    const VkResult acqRes = vkAcquireNextImageKHR(device_, swapchain_, UINT64_MAX, imageAvailableSem_, VK_NULL_HANDLE, &imageIndex);
    if (acqRes == VK_ERROR_OUT_OF_DATE_KHR) {
        recreateSwapchain();
        return;
    }
    if (acqRes != VK_SUCCESS && acqRes != VK_SUBOPTIMAL_KHR) {
        vkCheck(acqRes, "vkAcquireNextImageKHR");
    }

    // Safe to overwrite host-visible dynamic buffers now that inFlightFence_ is signaled
    const float w = static_cast<float>(swapchainExtent_.width);
    const float h = static_cast<float>(swapchainExtent_.height);
    const float aspect = w / std::max(h, 1.0f);

    glm::mat4 proj = glm::perspective(glm::radians(52.0f), aspect, 0.2f, 120.0f);
    proj[1][1] *= -1.0f;

    glm::mat4 lightProj = glm::ortho(-28.0f, 28.0f, -28.0f, 28.0f, 1.0f, 95.0f);
    lightProj[1][1] *= -1.0f;
    const glm::vec3 shadowCenter = player_.position();
    const glm::mat4 lightView = glm::lookAt(shadowCenter + sunDir_ * 42.0f, shadowCenter, glm::vec3(0.0f, 1.0f, 0.0f));
    lightViewProj_ = lightProj * lightView;

    SceneUBO ubo{};
    ubo.view = camera_.viewMatrix();
    ubo.proj = proj;
    ubo.lightViewProj = lightViewProj_;
    ubo.sunDir = glm::vec4(sunDir_, gameState_.elapsedTime());
    ubo.cameraPos = glm::vec4(camera_.position(), 0.2f);
    ubo.params = glm::vec4(120.0f, w, h, static_cast<float>(gameState_.shaderMode()));
    std::memcpy(uboBuffer_.mapped, &ubo, sizeof(SceneUBO));

    // Upload dynamic particle mesh
    const MeshData& pMesh = particles_.mesh();
    const size_t pVertCount = std::min(pMesh.vertices.size(), kMaxParticleVerts);
    const size_t pIdxCount = std::min(pMesh.indices.size(), kMaxParticleIndices);
    if (pVertCount > 0 && pIdxCount > 0) {
        std::memcpy(particleVbo_.mapped, pMesh.vertices.data(), pVertCount * sizeof(Vertex));
        std::memcpy(particleIbo_.mapped, pMesh.indices.data(), pIdxCount * sizeof(uint32_t));
    }
    particleIndexCount_ = static_cast<uint32_t>(pIdxCount);

    // Build & upload procedural ink HUD
    hud_.build(w, h, gameState_, hasCompassTarget_, compassAngleRad_);
    const auto& hudVerts = hud_.vertices();
    const size_t hVertCount = std::min(hudVerts.size(), kMaxHudVerts);
    if (hVertCount > 0) {
        std::memcpy(hudVbo_.mapped, hudVerts.data(), hVertCount * sizeof(HudVertex));
    }
    hudVertexCount_ = static_cast<uint32_t>(hVertCount);

    vkCheck(vkResetFences(device_, 1, &inFlightFence_), "vkResetFences");
    vkCheck(vkResetCommandBuffer(commandBuffer_, 0), "vkResetCommandBuffer");
    recordCommandBuffer(imageIndex);

    const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo si{};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.waitSemaphoreCount = 1;
    si.pWaitSemaphores = &imageAvailableSem_;
    si.pWaitDstStageMask = &waitStage;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &commandBuffer_;
    si.signalSemaphoreCount = 1;
    si.pSignalSemaphores = &renderFinishedSem_;
    vkCheck(vkQueueSubmit(graphicsQueue_, 1, &si, inFlightFence_), "vkQueueSubmit");

    VkPresentInfoKHR pi{};
    pi.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    pi.waitSemaphoreCount = 1;
    pi.pWaitSemaphores = &renderFinishedSem_;
    pi.swapchainCount = 1;
    pi.pSwapchains = &swapchain_;
    pi.pImageIndices = &imageIndex;
    const VkResult presRes = vkQueuePresentKHR(graphicsQueue_, &pi);
    if (presRes == VK_ERROR_OUT_OF_DATE_KHR || presRes == VK_SUBOPTIMAL_KHR || pendingResize_) {
        recreateSwapchain();
    } else {
        vkCheck(presRes, "vkQueuePresentKHR");
    }
}

void KubusApp::recordCommandBuffer(uint32_t imageIndex) {
    VkCommandBufferBeginInfo bi{};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    vkCheck(vkBeginCommandBuffer(commandBuffer_, &bi), "vkBeginCommandBuffer");

    auto drawMesh = [&](const GpuMesh& mesh) {
        if (mesh.indexCount == 0) return;
        const VkDeviceSize offset = 0;
        vkCmdBindVertexBuffers(commandBuffer_, 0, 1, &mesh.vbo.buffer, &offset);
        vkCmdBindIndexBuffer(commandBuffer_, mesh.ibo.buffer, 0, VK_INDEX_TYPE_UINT32);
        vkCmdDrawIndexed(commandBuffer_, mesh.indexCount, 1, 0, 0, 0);
    };

    const BearPose bearPose = BearMesh::computePose(
        player_.position(),
        player_.yaw(),
        player_.walkPhase(),
        player_.walkBlend(),
        player_.hopSquash(),
        gameState_.isStumbling()
    );

    const float time = gameState_.elapsedTime();
    const glm::mat4 identity(1.0f);

    // ----- PASS 1: Directional Shadow Map -----
    {
        VkClearValue shadowClear{};
        shadowClear.depthStencil = {1.0f, 0};

        VkRenderPassBeginInfo rpi{};
        rpi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rpi.renderPass = targets_.shadowRenderPass();
        rpi.framebuffer = targets_.shadowFramebuffer();
        rpi.renderArea.extent = {RenderTargets::kShadowSize, RenderTargets::kShadowSize};
        rpi.clearValueCount = 1;
        rpi.pClearValues = &shadowClear;
        vkCmdBeginRenderPass(commandBuffer_, &rpi, VK_SUBPASS_CONTENTS_INLINE);

        VkViewport vp{0.0f, 0.0f, static_cast<float>(RenderTargets::kShadowSize), static_cast<float>(RenderTargets::kShadowSize), 0.0f, 1.0f};
        VkRect2D sc{{0, 0}, {RenderTargets::kShadowSize, RenderTargets::kShadowSize}};
        vkCmdSetViewport(commandBuffer_, 0, 1, &vp);
        vkCmdSetScissor(commandBuffer_, 0, 1, &sc);
        vkCmdBindPipeline(commandBuffer_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines_.shadowPipeline());

        auto pushShadow = [&](const glm::mat4& model) {
            const glm::mat4 mvp = lightViewProj_ * model;
            vkCmdPushConstants(commandBuffer_, pipelines_.shadowLayout(), VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(glm::mat4), &mvp);
        };

        pushShadow(identity);
        drawMesh(terrainGpu_);
        drawMesh(propsGpu_);

        pushShadow(bearPose.torso);    drawMesh(bearGpu_.torso);
        pushShadow(bearPose.head);     drawMesh(bearGpu_.head);
        pushShadow(bearPose.leftArm);  drawMesh(bearGpu_.leftArm);
        pushShadow(bearPose.rightArm); drawMesh(bearGpu_.rightArm);
        pushShadow(bearPose.leftLeg);  drawMesh(bearGpu_.leftLeg);
        pushShadow(bearPose.rightLeg); drawMesh(bearGpu_.rightLeg);

        for (const HoneyPot& pot : collectibles_.pots()) {
            if (pot.collected) continue;
            glm::mat4 m = glm::translate(glm::mat4(1.0f), pot.pos);
            m = glm::rotate(m, time * 0.7f + pot.bobPhase, glm::vec3(0.0f, 1.0f, 0.0f));
            pushShadow(m);
            drawMesh(honeyPotGpu_);
        }

        vkCmdEndRenderPass(commandBuffer_);
    }

    // ----- PASS 2: Scene & Water -> Watercolor G-Buffer -----
    {
        std::array<VkClearValue, 3> clears{};
        clears[0].color = {{0.962f, 0.935f, 0.875f, 1.0f}};
        clears[1].color = {{0.0f, 1.0f, 0.0f, 0.0f}}; // w=0 marks sky/paper
        clears[2].depthStencil = {1.0f, 0};

        VkRenderPassBeginInfo rpi{};
        rpi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rpi.renderPass = targets_.sceneRenderPass();
        rpi.framebuffer = targets_.sceneFramebuffer();
        rpi.renderArea.extent = swapchainExtent_;
        rpi.clearValueCount = static_cast<uint32_t>(clears.size());
        rpi.pClearValues = clears.data();
        vkCmdBeginRenderPass(commandBuffer_, &rpi, VK_SUBPASS_CONTENTS_INLINE);

        VkViewport vp{0.0f, 0.0f, static_cast<float>(swapchainExtent_.width), static_cast<float>(swapchainExtent_.height), 0.0f, 1.0f};
        VkRect2D sc{{0, 0}, swapchainExtent_};
        vkCmdSetViewport(commandBuffer_, 0, 1, &vp);
        vkCmdSetScissor(commandBuffer_, 0, 1, &sc);

        const VkDescriptorSet sceneSet = pipelines_.sceneDescriptorSet();
        vkCmdBindDescriptorSets(commandBuffer_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines_.sceneLayout(), 0, 1, &sceneSet, 0, nullptr);

        auto pushObj = [&](const glm::mat4& model, const glm::vec4& tint = glm::vec4(1.0f, 1.0f, 1.0f, 0.0f)) {
            ObjectPC pc{model, tint};
            vkCmdPushConstants(commandBuffer_, pipelines_.sceneLayout(), VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(ObjectPC), &pc);
        };

        vkCmdBindPipeline(commandBuffer_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines_.scenePipeline());
        pushObj(identity);
        drawMesh(terrainGpu_);
        drawMesh(propsGpu_);

        pushObj(bearPose.torso);    drawMesh(bearGpu_.torso);
        pushObj(bearPose.head);     drawMesh(bearGpu_.head);
        pushObj(bearPose.leftArm);  drawMesh(bearGpu_.leftArm);
        pushObj(bearPose.rightArm); drawMesh(bearGpu_.rightArm);
        pushObj(bearPose.leftLeg);  drawMesh(bearGpu_.leftLeg);
        pushObj(bearPose.rightLeg); drawMesh(bearGpu_.rightLeg);

        for (const HoneyPot& pot : collectibles_.pots()) {
            if (pot.collected) continue;
            glm::mat4 m = glm::translate(glm::mat4(1.0f), pot.pos);
            m = glm::rotate(m, time * 0.7f + pot.bobPhase, glm::vec3(0.0f, 1.0f, 0.0f));
            pushObj(m);
            drawMesh(honeyPotGpu_);
        }

        if (particleIndexCount_ > 0) {
            pushObj(identity);
            const VkDeviceSize off = 0;
            vkCmdBindVertexBuffers(commandBuffer_, 0, 1, &particleVbo_.buffer, &off);
            vkCmdBindIndexBuffer(commandBuffer_, particleIbo_.buffer, 0, VK_INDEX_TYPE_UINT32);
            vkCmdDrawIndexed(commandBuffer_, particleIndexCount_, 1, 0, 0, 0);
        }

        // Stream water pass into the same G-buffer
        vkCmdBindPipeline(commandBuffer_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines_.waterPipeline());
        pushObj(identity, glm::vec4(1.0f, 1.0f, 1.0f, time));
        drawMesh(waterGpu_);

        vkCmdEndRenderPass(commandBuffer_);
    }

    // ----- PASS 3 & 4: E.H. Shepard Composite + Ink HUD -> Swapchain -----
    {
        VkClearValue clear{};
        clear.color = {{0.962f, 0.935f, 0.875f, 1.0f}};

        VkRenderPassBeginInfo rpi{};
        rpi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
        rpi.renderPass = presentRenderPass_;
        rpi.framebuffer = presentFramebuffers_[imageIndex];
        rpi.renderArea.extent = swapchainExtent_;
        rpi.clearValueCount = 1;
        rpi.pClearValues = &clear;
        vkCmdBeginRenderPass(commandBuffer_, &rpi, VK_SUBPASS_CONTENTS_INLINE);

        VkViewport vp{0.0f, 0.0f, static_cast<float>(swapchainExtent_.width), static_cast<float>(swapchainExtent_.height), 0.0f, 1.0f};
        VkRect2D sc{{0, 0}, swapchainExtent_};
        vkCmdSetViewport(commandBuffer_, 0, 1, &vp);
        vkCmdSetScissor(commandBuffer_, 0, 1, &sc);

        const VkDescriptorSet compSet = pipelines_.compositeDescriptorSet();
        vkCmdBindPipeline(commandBuffer_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines_.compositePipeline());
        vkCmdBindDescriptorSets(commandBuffer_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines_.compositeLayout(), 0, 1, &compSet, 0, nullptr);

        CompositePC compPc{};
        compPc.resolutionTime = glm::vec4(static_cast<float>(swapchainExtent_.width), static_cast<float>(swapchainExtent_.height), time, static_cast<float>(gameState_.shaderMode()));
        compPc.sunInfo = glm::vec4(sunDir_, 120.0f);
        compPc.extra = glm::vec4(gameState_.victoryFade(), gameState_.stumbleFlash(), 0.0f, 0.0f);
        vkCmdPushConstants(commandBuffer_, pipelines_.compositeLayout(), VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(CompositePC), &compPc);
        vkCmdDraw(commandBuffer_, 3, 1, 0, 0);

        if (hudVertexCount_ > 0) {
            const VkDeviceSize off = 0;
            vkCmdBindPipeline(commandBuffer_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelines_.hudPipeline());
            vkCmdBindVertexBuffers(commandBuffer_, 0, 1, &hudVbo_.buffer, &off);
            vkCmdDraw(commandBuffer_, hudVertexCount_, 1, 0, 0);
        }

        vkCmdEndRenderPass(commandBuffer_);
    }

    vkCheck(vkEndCommandBuffer(commandBuffer_), "vkEndCommandBuffer");
}

void KubusApp::cleanup() {
    if (device_ != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(device_);

        hudVbo_.destroy(device_);
        particleIbo_.destroy(device_);
        particleVbo_.destroy(device_);
        bearGpu_.destroy(device_);
        honeyPotGpu_.destroy(device_);
        waterGpu_.destroy(device_);
        propsGpu_.destroy(device_);
        terrainGpu_.destroy(device_);
        uboBuffer_.destroy(device_);

        pipelines_.destroy();
        targets_.destroy();

        if (inFlightFence_ != VK_NULL_HANDLE) {
            vkDestroyFence(device_, inFlightFence_, nullptr);
            inFlightFence_ = VK_NULL_HANDLE;
        }
        if (renderFinishedSem_ != VK_NULL_HANDLE) {
            vkDestroySemaphore(device_, renderFinishedSem_, nullptr);
            renderFinishedSem_ = VK_NULL_HANDLE;
        }
        if (imageAvailableSem_ != VK_NULL_HANDLE) {
            vkDestroySemaphore(device_, imageAvailableSem_, nullptr);
            imageAvailableSem_ = VK_NULL_HANDLE;
        }
        if (commandPool_ != VK_NULL_HANDLE) {
            vkDestroyCommandPool(device_, commandPool_, nullptr);
            commandPool_ = VK_NULL_HANDLE;
        }

        destroySwapchain();

        if (presentRenderPass_ != VK_NULL_HANDLE) {
            vkDestroyRenderPass(device_, presentRenderPass_, nullptr);
            presentRenderPass_ = VK_NULL_HANDLE;
        }

        vkDestroyDevice(device_, nullptr);
        device_ = VK_NULL_HANDLE;
    }

    if (surface_ != VK_NULL_HANDLE && instance_ != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(instance_, surface_, nullptr);
        surface_ = VK_NULL_HANDLE;
    }
    if (instance_ != VK_NULL_HANDLE) {
        vkDestroyInstance(instance_, nullptr);
        instance_ = VK_NULL_HANDLE;
    }

    if (keySymbols_) {
        xcb_key_symbols_free(keySymbols_);
        keySymbols_ = nullptr;
    }
    if (conn_) {
        if (window_) {
            xcb_destroy_window(conn_, window_);
            window_ = 0;
        }
        xcb_disconnect(conn_);
        conn_ = nullptr;
    }
}

} // namespace kubus
