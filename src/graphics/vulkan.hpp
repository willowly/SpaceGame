#pragma once
#define VK_NO_PROTOTYPES
#include "volk.h"

#include <GLFW/glfw3.h>

#include "helper/string-helper.hpp"

#include "vma/vk_mem_alloc.h"

#include "tracy/TracyVulkan.hpp"

#include "helper/clock.hpp"

#include <iostream>
#include <stdexcept>
#include <cstdlib>
#include <format>
#include <set>
#include "helper/file-helper.hpp"
#include <glm/glm.hpp>
#include "stb_image.h"
#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>

#include "engine/object.hpp"

#include "color.hpp"

// #include <tracy/Tracy.hpp>
// #include <tracy/TracyVulkan.hpp>

#include <chrono>
#include <mutex>
#include <array>
#include <algorithm>
#include <cstring>

#include "camera.hpp"

#include "helper/math-helper.hpp"

#include "imgui/imgui.h"
#include "imgui/backends/imgui_impl_glfw.h"
#include "imgui/backends/imgui_impl_vulkan.h"

#define RENDERER_VULKAN
#include "engine/window.hpp"

#include "material/material.hpp"

#define FRAMES_IN_FLIGHT 2
#define DESCRIPTOR_COUNT 2048
#define TRANSFER_COUNT 128

#define RENDER_TARGET_COUNT 2

using std::string,glm::vec3,glm::vec2,glm::ivec2,glm::mat4,glm::quat;

struct SceneDataBufferObject {
    glm::mat4 view;
    glm::mat4 proj;
    glm::mat4 screen;
    vec2 screenSize;
    vec3 viewDir;
    vec3 mainLightColor;
    vec3 mainLightDirection;
    vec3 ambientLightColor;
};

struct RenderingSettings {
    bool faceCamera = false;
    bool mainPass = true;
    bool shadowPass = true;
    bool frustumCulling = false;
    vec3 boundsMin = vec3(0.0f);
    vec3 boundsMax = vec3(0.0f);
};
 
class Vulkan;

struct Buffer {

    friend class Vulkan;
        int allocationIndex = -1;
        VkBuffer buffer = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
        VmaAllocationInfo allocationInfo;
        string name;
};

struct Image {
    friend class Vulkan;
    private:
        
        VkImage image;
        VkDeviceMemory memory;

};

struct TextureInfo {
    string name;
    int width = 0;
    int height = 0;
};

typedef unsigned int TextureID;

struct MeshBuffer : Buffer {
    VkDeviceSize indexOffset = 0;
    uint32_t indexCount = 0;
    VkBufferMemoryBarrier memoryBarrier;

    MeshBuffer() {

    }

    MeshBuffer(const Buffer& o) {
        allocationIndex = o.allocationIndex;
        buffer = o.buffer;
        allocation = o.allocation;
    }
};

struct MeshPushConstant {
    VkDeviceAddress matrixBuffer;
    unsigned int frameIndex;
    MaterialHandle materialData;
    alignas(32) char extraData[48];
};

struct PipelineOptions {
    VkPolygonMode polygonMode = VK_POLYGON_MODE_FILL;
    VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkBool32 depthTestEnabled = VK_TRUE;
    VkCompareOp depthCompareOp = VK_COMPARE_OP_LESS;
    VkBlendOp blendOp = VK_BLEND_OP_ADD;
    VkBool32 blend = VK_FALSE;
    bool shadowPass;
    VkCullModeFlagBits cullMode = VK_CULL_MODE_NONE;
    VkRenderPass renderPass = VK_NULL_HANDLE;
    string shadowFragmentShader = "";
};

// class DynamicMeshBuffer {
//     int activeBuffer = 0;
//     MeshBuffer buffers[FRAMES_IN_FLIGHT];
//     VkFence fences[FRAMES_IN_FLIGHT];
//     VkCommandBuffer cmdBuffer[FRAMES_IN_FLIGHT];
//     bool meshOutOfDate;

// };



class Vulkan {
    public:
        bool enableValidationLayers = true;

        Window* window;
        
        const uint32_t apiVersion = VK_API_VERSION_1_3;

        struct DirectionalLight {
            vec3 direction = vec3(0.5f,-1.0f,0.3f);
            Color color = Color(2,2,2);
        } mainLight;

        Color ambientLight = Color(0.1f,0.1f,0.1f);

        unsigned int shadowMapSize = 10000;
        float shadowDist = 50;

        int totalDrawCalls;
        int renderedDrawCalls;

        Vulkan(string name,Window* window) {
            this->window = window;
            //global
            createVkInstance(name);
            createSurface();
            pickPhysicalDevice();
            createLogicalDevice();
            setupAllocator();
            createSwapChain();
            createImageViews();
            createRenderPass();
            createCommandPool();
            createFrameCommandBuffers();    
            createDepthResources();
            createShadowResources();
            createSyncObjects();
            
            
            createBufferTransfers();
            
            setupDebugMessenger();
            
            createDescriptorSetLayout();
            createGraphicsPipelineLayout();
            createUniformBuffers();
            createDescriptorPool();
            createDescriptorSets(); // also includes the texture

            createDefaultMatrixBuffer(1000000);
            
            createRenderTargetImages();
            updateRenderTargetDescriptors();
            createFrameBuffers(); //needs to be be after post processing

            postProcessing = createManagedComputePipeline(Vulkan::compCodePath("dither"));

            //tracyCtx = TracyVkContext(physicalDevice, device, graphicsQueue, commandBuffers[0]);
            initImgui();
            
        }
        
        ~Vulkan() {

            waitIdle();

            ImGui_ImplVulkan_Shutdown();
            
            vkDestroyDescriptorPool(device,imguiPool,nullptr);

            cleanupSwapChain();

            vkDestroyDescriptorPool(device, descriptorPool, nullptr);

            vkDestroyDescriptorSetLayout(device, descriptorSetLayout, nullptr);

            for(auto texture : textures) {
                destroyTextureResources(texture);
            }

            //post processing
            cleanupRenderTargetImages();

            // shadows
            destroyImage(shadowImage);
            vkDestroyImageView(device,shadowImageView,nullptr);
            vkDestroyFramebuffer(device,shadowFramebuffer,nullptr);
            vkDestroySampler(device,shadowSampler,nullptr);
            vkDestroyRenderPass(device,shadowRenderPass,nullptr);

            for(auto pipeline : managedPipelines) {
                vkDestroyPipeline(device,pipeline,nullptr);
            }

            vkDestroySwapchainKHR(device, swapChain, nullptr);
            for (size_t i = 0; i < FRAMES_IN_FLIGHT; i++)
            {
                vkDestroySemaphore(device, acquireSemaphores[i], nullptr);
                vkDestroyFence(device, inFlightFences[i], nullptr);
                destroyBuffer(uniformBuffers[i]);
                destroyBuffer(uniformBuffers[i+FRAMES_IN_FLIGHT]); //shadows. probably need a better way to do this
            }
            
            for (size_t i = 0; i < submitSemaphores.size(); i++)
            {
                vkDestroySemaphore(device, submitSemaphores[i], nullptr);
            }

            for (auto buffer_opt : managedBuffers)
            {
                if(buffer_opt) {
                    auto buffer = buffer_opt.value();
                    vmaDestroyBuffer(allocator, buffer.buffer, buffer.allocation);
                }
            }

            
            for(auto& transfer : bufferTransfers) {
                vkWaitForFences(device,1,&transfer.fence,VK_TRUE,UINT64_MAX);
                if(transfer.stagingBuffer.buffer != VK_NULL_HANDLE) {
                    destroyBuffer(transfer.stagingBuffer);
                }
                std::cout << std::endl;
                vkFreeCommandBuffers(device,commandPool,1,&transfer.commandBuffer);
                vkDestroyFence(device,transfer.fence,VK_NULL_HANDLE);
            }

            if (enableValidationLayers) {
                vkDestroyDebugUtilsMessengerEXT(vkInstance, debugMessenger, nullptr);
            }

            //TracyVkDestroy(tracyCtx);

            
            
            vmaDestroyAllocator(allocator);
            
            
            vkDestroyPipelineLayout(device,pipelineLayout,nullptr);

            vkDestroyCommandPool(device, commandPool, nullptr);
            vkDestroyRenderPass(device, renderPass, nullptr);

            vkDestroyDevice(device, nullptr);
            vkDestroySurfaceKHR(vkInstance, vkSurface, nullptr);
            vkDestroyInstance(vkInstance, nullptr);


        }

        void printVMAstats() {
            char* statsString;
            vmaBuildStatsString(allocator,&statsString,VK_TRUE);

            std::cout << statsString << std::endl;
        }

        VkDevice getDevice() {
            return device;
        }

        void addMesh(MeshBuffer& mesh,Material material, glm::mat4 matrix = glm::mat4(1.0f)) {

            renderObjects.push_back(RenderObject(mesh,matrix,material));

        }

        void addMesh(MeshBuffer& mesh,Material material,RenderingSettings settings, glm::mat4 matrix = glm::mat4(1.0f)) {

            renderObjects.push_back(RenderObject(mesh,matrix,material,settings));

        }

        void addMeshInstanced(MeshBuffer& mesh,Material material,RenderingSettings settings, Buffer matrixBuffer,int count) {

            assert(matrixBuffer.buffer != VK_NULL_HANDLE);
            renderObjects.push_back(RenderObject(mesh,matrixBuffer,count,material,settings));

        }

        template<typename T>
        void addMeshInstanced(MeshBuffer& mesh,Material material,T data,RenderingSettings settings, Buffer matrixBuffer,int count) {

            assert(matrixBuffer.buffer != VK_NULL_HANDLE);
            auto renderObject = RenderObject(mesh,matrixBuffer,count,material,settings);
            std::memcpy(&renderObject.extraData,&data,sizeof(T));
            renderObjects.push_back(renderObject);

        }

        template<typename T>
        void addMesh(MeshBuffer& mesh,Material material,T data, glm::mat4 matrix = glm::mat4(1.0f),RenderingSettings settings = RenderingSettings()) {

            static_assert(sizeof(T) <= 48);
            auto renderObject = RenderObject(mesh,matrix,material,settings);
            std::memcpy(&renderObject.extraData,&data,sizeof(T));
            renderObjects.push_back(renderObject);

        }

        vec2 getScreenSize() {
            return screenSize;
        }

        // Example barrier:
        // recordImageBarrier(commandBuffer,postProcessBufferImages[srcIndex].image,postProcessBufferImageLayouts[srcIndex],VK_IMAGE_LAYOUT_GENERAL,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
        // recordImageBarrier(commandBuffer,postProcessBufferImages[dstIndex].image,postProcessBufferImageLayouts[dstIndex],VK_IMAGE_LAYOUT_GENERAL,0,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,0,VK_ACCESS_2_SHADER_STORAGE_READ_BIT);


        // void recordPostProcessPass(VkCommandBuffer commandBuffer,int srcIndex,int dstIndex) {
        //     // Do post processing compute
        //     vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, postProcessPipeline);
        //     vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, postProcessPipelineLayout, 0, 1, &postProcessDescriptorSet, 0, 0);

        //     renderTargetImageLayouts[srcIndex] = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        //     renderTargetImageLayouts[dstIndex] = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;

        //     vkCmdDispatch(commandBuffer, swapChainExtent.width/16, swapChainExtent.height/16, 1);
        // }



        void imguiNewFrame() {
            ImGui_ImplVulkan_NewFrame();
            ImGui_ImplGlfw_NewFrame();

            ImGui::NewFrame();
            imGuiEnabled = true;
        }
 
        void render(const Camera& camera) {

            ZoneScoped;

            if(imGuiEnabled) {
                ImGui::Render();
            }

            totalDrawCalls = 0;
            renderedDrawCalls = 0;
           

            Clock clock;


            //1. Wait For Prev Frame and emit errors
                auto result = vkWaitForFences(device, 1, &inFlightFences[frameIndex], VK_TRUE, UINT64_MAX);
                if(result == VK_TIMEOUT) {
                    std::cout << "Frame render timed out" << std::endl;
                } else {
                    if(result != VK_SUCCESS) {
                        throw std::runtime_error("fence wait error " + std::to_string(result));
                    }
                }

            //2. Frame Hang Detector
                auto time = clock.getTime();
                if(time > 0.1) {
                    std::cout << "frame hang: " << (int)(time*1000) << "ms" << std::endl;
                }

                
            //3. Update scene data buffer and default matrix buffer
                updateDefaultMatrixBuffer(frameIndex);
                updateUniformBuffer(frameIndex,camera);

                bool frameBufferResized = window->getFrameBufferResized();
            
            //4. Get next image and resize if needed
                if(!frameBufferResized) {
                    result = vkAcquireNextImageKHR(device, swapChain, UINT64_MAX, acquireSemaphores[frameIndex], VK_NULL_HANDLE, &imageIndex);
                }
                if (frameBufferResized || result == VK_ERROR_OUT_OF_DATE_KHR) {
                    frameBufferResized = false;
                    recreateSwapChain();
                    return;
                } else if (result != VK_SUCCESS && result != VK_NOT_READY && result != VK_SUBOPTIMAL_KHR && result != VK_TIMEOUT) {
                    throw std::runtime_error("failed to acquire swap chain image!");
                }
            
            vkResetFences(device, 1, &inFlightFences[frameIndex]);

            // 5a. Set up command buffer 
                VkCommandBuffer commandBuffer = commandBuffers[frameIndex];
                vkResetCommandBuffer(commandBuffer, 0);
                VkCommandBufferBeginInfo beginInfo{};
                beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
                beginInfo.flags = 0; // Optional
                beginInfo.pInheritanceInfo = nullptr; // Optional

                if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
                    throw std::runtime_error("failed to begin recording command buffer!");
                }

            // 5b. Record commands
                vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout, 0, 1, &descriptorSet, 0, nullptr);

                recordBeginCommandBufferLabel(commandBuffer,"shadow_pass");
                    // Shadow Pass
                    recordShadowRenderPass(commandBuffer,camera);

                    // Barrier
                    recordBarrierAll(commandBuffer);

                recordEndCommandBufferLabel(commandBuffer);
                
                recordBeginCommandBufferLabel(commandBuffer,"main_pass");
                    // Main Render Pass to render target 0
                    recordMainRenderPass(commandBuffer,camera,0);

                    // Barrier
                    recordBarrierAll(commandBuffer);
                recordEndCommandBufferLabel(commandBuffer);

                recordBeginCommandBufferLabel(commandBuffer,"post process");

                    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, pipelineLayout, 0, 1, &descriptorSet, 0, nullptr);

                    recordImageBarrier(commandBuffer,renderTargetImages[0].image,renderTargetImageLayouts[0],VK_IMAGE_LAYOUT_GENERAL,VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_2_SHADER_READ_BIT);
                    renderTargetImageLayouts[0] = VK_IMAGE_LAYOUT_GENERAL;
                    recordImageBarrier(commandBuffer,renderTargetImages[1].image,renderTargetImageLayouts[1],VK_IMAGE_LAYOUT_GENERAL,VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_2_SHADER_WRITE_BIT);
                    renderTargetImageLayouts[1] = VK_IMAGE_LAYOUT_GENERAL;

                    vkCmdBindPipeline(commandBuffer,VK_PIPELINE_BIND_POINT_COMPUTE,postProcessing);

                    vkCmdDispatch(commandBuffer,swapChainExtent.width / 16,swapChainExtent.height / 16,1);

                    recordBarrierAll(commandBuffer);


                recordEndCommandBufferLabel(commandBuffer);

                recordBeginCommandBufferLabel(commandBuffer,"blit");
                // Transition render target 0 to transfer
                    recordImageBarrier(commandBuffer,renderTargetImages[1].image,renderTargetImageLayouts[1],VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_2_TRANSFER_BIT,VK_ACCESS_2_SHADER_WRITE_BIT,VK_ACCESS_2_TRANSFER_READ_BIT);
                    renderTargetImageLayouts[1] = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;

                    // transition swapchain to transfer
                    recordImageBarrier(commandBuffer,swapChainImages[imageIndex],VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_2_TRANSFER_BIT,0,VK_ACCESS_2_TRANSFER_WRITE_BIT);

                    // blit render target 0 to swapchain
                    recordBlitToSwapchain(commandBuffer,1,imageIndex);

                recordEndCommandBufferLabel(commandBuffer);

                recordBeginCommandBufferLabel(commandBuffer,"present transition");
                    // transition swapchain to present
                    recordImageBarrier(commandBuffer,swapChainImages[imageIndex],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,VK_PIPELINE_STAGE_2_TRANSFER_BIT,0,VK_ACCESS_2_TRANSFER_WRITE_BIT,0);
                recordEndCommandBufferLabel(commandBuffer);
                
                vkEndCommandBuffer(commandBuffer);

            //6. Submit

            VkSubmitInfo submitInfo{};
            submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

  
            VkPipelineStageFlags waitStages[] = {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};
            submitInfo.waitSemaphoreCount = 1;
            submitInfo.pWaitSemaphores = &acquireSemaphores[frameIndex];
            submitInfo.pWaitDstStageMask = waitStages;
            submitInfo.commandBufferCount = 1;
            submitInfo.pCommandBuffers = &commandBuffers[frameIndex];
            submitInfo.signalSemaphoreCount = 1;
            submitInfo.pSignalSemaphores = &submitSemaphores[imageIndex];

            if (vkQueueSubmit(graphicsQueue, 1, &submitInfo, inFlightFences[frameIndex]) != VK_SUCCESS) {
                throw std::runtime_error("failed to submit draw command buffer!");
            }

            VkPresentInfoKHR presentInfo{};
            presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
            presentInfo.waitSemaphoreCount = 1;
            presentInfo.pWaitSemaphores = &submitSemaphores[imageIndex];
            presentInfo.swapchainCount = 1;
            presentInfo.pSwapchains = &swapChain;
            presentInfo.pImageIndices = &imageIndex;
            presentInfo.pResults = nullptr; // Optional

            vkQueuePresentKHR(presentQueue, &presentInfo);

            frameIndex = (frameIndex + 1) % FRAMES_IN_FLIGHT;
            testIndex = (testIndex + 1) % 5;
            imGuiEnabled = false;

            vkQueueWaitIdle(graphicsQueue);
        }

        void recordBarrierAll(VkCommandBuffer commandBuffer) {
            VkDependencyInfo dependencyInfo  {};
            dependencyInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
                
            VkMemoryBarrier2 memoryBarrier = {};
            memoryBarrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
            memoryBarrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
            memoryBarrier.srcAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
            memoryBarrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
            memoryBarrier.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;

            std::array<VkMemoryBarrier2,1> array = {memoryBarrier};

            dependencyInfo.memoryBarrierCount = array.size();
            dependencyInfo.pMemoryBarriers = array.data();

            vkCmdPipelineBarrier2(commandBuffer,&dependencyInfo);
        }

        void clearObjects() {

            renderObjects.clear();

        }

        void clearTextures() {

            for(auto texture : textures) {
                destroyTextureResources(texture);
            }
            textures.clear();

        }
        
        void clearBuffers() {

            for (auto buffer_opt : managedBuffers)
            {
                if(buffer_opt) {
                    auto buffer = buffer_opt.value();
                    vmaDestroyBuffer(allocator, buffer.buffer, buffer.allocation);
                }
            }
            managedBuffers.clear();
            totalAllocatedBuffersCount = 0;

        }

        void clearPipelines() {
            for(auto pipeline : managedPipelines) {
                vkDestroyPipeline(device,pipeline,nullptr);
            }
            managedPipelines.clear();
        }
        
        void clearResources() {

            clearBuffers();
            clearTextures();
            clearPipelines();

        }
        

        TextureID loadTextureFile(string path) {
            int texWidth, texHeight, texChannels;
            stbi_set_flip_vertically_on_load(true);
            stbi_uc* pixels = stbi_load(path.c_str(), &texWidth, &texHeight, &texChannels, STBI_rgb_alpha);
            if (!pixels) {
                throw std::runtime_error("failed to load texture image!");
            }
            TextureID id = loadTextureMemory(path,texWidth,texHeight,texChannels,pixels);
            stbi_image_free(pixels);
            return id;
        }

        TextureID loadTextureMemory(string name,int texWidth, int texHeight, int texChannels,void* data) {
            TextureResources texture;
            texture.image = createTextureImage(name,texWidth,texHeight,texChannels,data);
            texture.view = createTextureImageView(texture.image);
            texture.sampler = createTextureSampler(texture.image);
            texture.info.name = name;
            texture.info.width = texWidth;
            texture.info.height = texHeight;
            texture.imguiDesciptor = ImGui_ImplVulkan_AddTexture(texture.sampler,texture.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            textures.push_back(texture);
            updateDescriptorSet();
            
            return textures.size() - 1;
        }

        TextureInfo getTextureInfo(TextureID id) {
            return textures[id].info;
        }

        void setTextureName(TextureID id,string name) {
            textures[id].info.name = name;
        }

        ImTextureID getImGuiTextureID(TextureID id) {
            return (ImTextureID)textures[id].imguiDesciptor;
        }

        void waitIdle() {
            vkDeviceWaitIdle(device);
        }

        string getTransferString() {
            string s;
            int i = -1;
            for (auto& t : bufferTransfers)
            {
                if(t.stagingBuffer.buffer == VK_NULL_HANDLE) {
                    s += "_";
                    continue;
                }
                if(vkGetFenceStatus(device,t.fence) == VK_SUCCESS) {
                    s += "O";
                } else {
                    s += ">";
                }
            }
            return s;
        }

        

        template<typename MaterialData>
        Material createMaterial(VkPipeline pipeline,VkPipeline shadowPipeline,MaterialData material) {

            VkDeviceSize bufferSize = sizeof(MaterialData);

            auto& transfer = getNextTransfer();

            

            transfer.stagingBuffer = createBuffer(bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,0,VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,"material transfer");
            
            auto& stagingBuffer = transfer.stagingBuffer;
            //copy the memory into it
            if(vmaCopyMemoryToAllocation(allocator,&material,stagingBuffer.allocation,0,bufferSize) != VK_SUCCESS) {
                throw std::runtime_error("failed to copy material buffer");
            }

            // create the vertex buffer
            Buffer buffer = createManagedBuffer(bufferSize, VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT_KHR,0,"material");
            VkBufferDeviceAddressInfoKHR addressInfo{};
            addressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
            addressInfo.buffer = buffer.buffer;

            // copy the data over
            copyBuffer(transfer, buffer, bufferSize);
            
            
            auto bda = vkGetBufferDeviceAddressKHR(device, &addressInfo);

            return Material(pipeline,shadowPipeline,bda);
        }

        template<typename MaterialData,typename Vertex>
        Material createMaterial(string shaderName,MaterialData materialData,PipelineOptions options = {}) {

            options.shadowPass = false;
            VkPipeline pipeline = createManagedPipeline<Vertex>(vertCodePath(shaderName),fragCodePath(shaderName),options);
            options.shadowPass = true;
            //options.cullMode = VK_CULL_MODE_FRONT_BIT;

            string shadowFragmentPath = fragCodePath(shaderName + "_shadow");
            if(options.shadowFragmentShader == "" && FileHelper::exists(shadowFragmentPath)) {
                options.shadowFragmentShader = shadowFragmentPath;
            }
            VkPipeline shadowPipeline = createManagedPipeline<Vertex>(vertCodePath(shaderName),options.shadowFragmentShader,options);

            return createMaterial(pipeline,shadowPipeline,materialData);
        }

        Buffer createStagingBuffer(VkDeviceSize size,string name) {
            return createBuffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,0,VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,name);
        }

        template<typename T>
        Buffer createArrayBuffer(std::vector<T>& data) {
            VkDeviceSize bufferSize = sizeof(T) * data.size();
            auto& transfer = getNextTransfer();

            transfer.stagingBuffer = createStagingBuffer(bufferSize,"generic transfer");

            if(vmaCopyMemoryToAllocation(allocator,data.data(),transfer.stagingBuffer.allocation,0,bufferSize) != VK_SUCCESS) {
                throw std::runtime_error("failed to copy buffer");
            }

            // create the vertex buffer
            Buffer buffer = createManagedBuffer(bufferSize, VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,0,0,"generic");
            
            copyBuffer(transfer, buffer, bufferSize);

            return buffer;

        }

        template<typename Vertex>
        MeshBuffer createMeshBuffers(std::vector<Vertex>& vertices,std::vector<uint16_t>& indices) {

            ZoneScoped;
            
            VkDeviceSize vertexBufferSize = sizeof(vertices[0]) * vertices.size();
            VkDeviceSize indexBufferSize = sizeof(indices[0]) * indices.size();
            VkDeviceSize bufferSize = vertexBufferSize + indexBufferSize;

            auto& transfer = getNextTransfer();

            // create the staging buffer
            transfer.stagingBuffer = createBuffer(bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,0,VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,"mesh transfer");
            auto& stagingBuffer = transfer.stagingBuffer;

            //std::cout << "copying memory" << std::endl;
            //copy the memory into it
            if(vmaCopyMemoryToAllocation(allocator,vertices.data(),stagingBuffer.allocation,0,vertexBufferSize) != VK_SUCCESS) {
                throw std::runtime_error("failed to copy vertex buffer");
            }
            if(vmaCopyMemoryToAllocation(allocator,indices.data(),stagingBuffer.allocation,vertexBufferSize,indexBufferSize) != VK_SUCCESS) {
                throw std::runtime_error("failed to copy index buffer");
            }

            // create the vertex buffer
            Buffer buffer = createManagedBuffer(bufferSize, VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,0,0,"mesh");
            

            // copy the data over
            copyBuffer(transfer, buffer, bufferSize);

            // std::cout << "mesh upload: " << bufferSize << " bytes" << std::endl;

            MeshBuffer meshBuffer(buffer);
            meshBuffer.indexOffset = sizeof(vertices[0]) * vertices.size();
            meshBuffer.indexCount = static_cast<uint32_t>(indices.size());

            return meshBuffer;
        }

         template<typename T>
        void updateArrayBuffer(Buffer& buffer,std::vector<T>& data) {

            if(buffer.buffer != VK_NULL_HANDLE) {
                destroyBuffer(buffer);
            }
            buffer = createArrayBuffer(data);

        }

        template<typename Vertex>
        void updateMeshBuffer(MeshBuffer& meshBuffer,std::vector<Vertex>& vertices,std::vector<uint16_t>& indices) {

            if(meshBuffer.buffer != VK_NULL_HANDLE) {
                destroyBuffer(meshBuffer);
            }
            meshBuffer = createMeshBuffers(vertices,indices);

        }

        template<typename Vertex>
        VkPipeline createManagedPipeline(string vertCodePath,string fragCodePath,PipelineOptions pipelineOptions = PipelineOptions()) {
            auto vertShaderCode = FileHelper::readBinary(vertCodePath);
            std::vector<char> fragShaderCode;
            if(fragCodePath != "") { //allow pipeline to not have a fragment shader
                fragShaderCode = FileHelper::readBinary(fragCodePath);
            }
            return createManagedPipelineFromMemory<Vertex>(vertShaderCode,fragShaderCode,pipelineOptions);
        }

        template<typename Vertex>
        VkPipeline createManagedPipelineFromMemory(std::vector<char> vertShaderCode,std::vector<char> fragShaderCode,PipelineOptions pipelineOptions = PipelineOptions()) {

            std::vector<VkPipelineShaderStageCreateInfo> shaderStages;
            
            // vertex shader
            VkShaderModule vertShaderModule = createShaderModule(vertShaderCode);

            VkPipelineShaderStageCreateInfo vertShaderStageInfo{};
            vertShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            vertShaderStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
            vertShaderStageInfo.module = vertShaderModule;
            vertShaderStageInfo.pName = "main";

            shaderStages.push_back(vertShaderStageInfo);

            std::optional<VkShaderModule> fragShaderModule = {};
            // fragment shader
            VkPipelineShaderStageCreateInfo fragShaderStageInfo{};
            if(fragShaderCode.size() > 0) {

                fragShaderModule = createShaderModule(fragShaderCode);

                fragShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
                fragShaderStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
                fragShaderStageInfo.module = fragShaderModule.value();
                fragShaderStageInfo.pName = "main";
                shaderStages.push_back(fragShaderStageInfo);
            }

            VkPipelineDepthStencilStateCreateInfo depthStencil{};
            depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
            depthStencil.depthTestEnable = pipelineOptions.depthTestEnabled;
            depthStencil.depthWriteEnable = VK_TRUE;
            depthStencil.depthCompareOp = pipelineOptions.depthCompareOp;
            depthStencil.depthBoundsTestEnable = VK_FALSE;
            depthStencil.minDepthBounds = 0.0f; // Optional
            depthStencil.maxDepthBounds = 1.0f; // Optional
            depthStencil.stencilTestEnable = VK_FALSE;
            depthStencil.front = {}; // Optional
            depthStencil.back = {}; // Optional

            std::vector<VkDynamicState> dynamicStates = {
                VK_DYNAMIC_STATE_VIEWPORT,
                VK_DYNAMIC_STATE_SCISSOR
            };

            VkPipelineDynamicStateCreateInfo dynamicState{};
            dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
            dynamicState.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size());
            dynamicState.pDynamicStates = dynamicStates.data();

            auto bindingDescription = Vertex::getBindingDescription();
            auto attributeDescriptions = Vertex::getAttributeDescriptions();

            VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
            vertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
            vertexInputInfo.vertexBindingDescriptionCount = 1;
            vertexInputInfo.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size()); //Yummy;
            vertexInputInfo.pVertexBindingDescriptions = &bindingDescription;
            vertexInputInfo.pVertexAttributeDescriptions = attributeDescriptions.data(); // Optional

            VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
            inputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
            inputAssembly.topology = pipelineOptions.topology;
            inputAssembly.primitiveRestartEnable = VK_FALSE;

            VkViewport viewport{};
            viewport.x = 0.0f;
            viewport.y = 0.0f;
            if(pipelineOptions.shadowPass) {
                viewport.width = (float) shadowMapSize;
                viewport.height = (float) shadowMapSize;
            } else {
                viewport.width = (float) swapChainExtent.width;
                viewport.height = (float) swapChainExtent.height;
            }
            viewport.minDepth = 0.0f;
            viewport.maxDepth = 1.0f;

            VkRect2D scissor{};
            scissor.offset = {0, 0};
            scissor.extent = swapChainExtent;

            VkPipelineViewportStateCreateInfo viewportState{};
            viewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
            viewportState.viewportCount = 1;
            viewportState.pViewports = &viewport;
            viewportState.scissorCount = 1;
            viewportState.pScissors = &scissor;


            VkPipelineRasterizationStateCreateInfo rasterizer{};
            rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
            rasterizer.depthClampEnable = VK_FALSE;
            rasterizer.polygonMode = pipelineOptions.polygonMode;
            rasterizer.lineWidth = 1.0f;
            rasterizer.cullMode = pipelineOptions.cullMode;
            rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
            rasterizer.depthBiasEnable = VK_FALSE;
            rasterizer.depthBiasConstantFactor = 0.0f;  // Optional
            rasterizer.depthBiasClamp = 0.0f;           // Optional
            rasterizer.depthBiasSlopeFactor = 0.0f;     // Optional

            VkPipelineMultisampleStateCreateInfo multisampling{};
            multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
            multisampling.sampleShadingEnable = VK_FALSE;
            multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
            multisampling.minSampleShading = 1.0f; // Optional
            multisampling.pSampleMask = nullptr; // Optional
            multisampling.alphaToCoverageEnable = VK_FALSE; // Optional
            multisampling.alphaToOneEnable = VK_FALSE; // Optional

            VkPipelineColorBlendAttachmentState colorBlendAttachment{};
            colorBlendAttachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
            colorBlendAttachment.blendEnable = pipelineOptions.blend;
            colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA; // Optional
            colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA; // Optional
            colorBlendAttachment.colorBlendOp = pipelineOptions.blendOp; // Optional
            colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; // Optional
            colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO; // Optional
            colorBlendAttachment.alphaBlendOp = pipelineOptions.blendOp; // Optional

            VkPipelineColorBlendStateCreateInfo colorBlending{};
            colorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
            colorBlending.logicOpEnable = VK_FALSE;
            colorBlending.logicOp = VK_LOGIC_OP_COPY; // Optional
            colorBlending.attachmentCount = 1;
            colorBlending.pAttachments = &colorBlendAttachment;
            colorBlending.blendConstants[0] = 0.0f; // Optional
            colorBlending.blendConstants[1] = 0.0f; // Optional
            colorBlending.blendConstants[2] = 0.0f; // Optional
            colorBlending.blendConstants[3] = 0.0f; // Optional


            rasterizer.rasterizerDiscardEnable = VK_FALSE;


            VkGraphicsPipelineCreateInfo pipelineInfo{};
            pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
            pipelineInfo.stageCount = shaderStages.size();
            pipelineInfo.pStages = shaderStages.data();

            pipelineInfo.pVertexInputState = &vertexInputInfo;
            pipelineInfo.pInputAssemblyState = &inputAssembly;
            pipelineInfo.pViewportState = &viewportState;
            pipelineInfo.pRasterizationState = &rasterizer;
            pipelineInfo.pMultisampleState = &multisampling;
            pipelineInfo.pDepthStencilState = &depthStencil; // Optional
            pipelineInfo.pColorBlendState = &colorBlending;
            pipelineInfo.pDynamicState = &dynamicState;

            pipelineInfo.layout = pipelineLayout;

            if(pipelineOptions.shadowPass) {
                pipelineInfo.renderPass = shadowRenderPass;
            } else {
                pipelineInfo.renderPass = renderPass;
            }
            pipelineInfo.subpass = 0;

            pipelineInfo.basePipelineHandle = VK_NULL_HANDLE; // Optional
            pipelineInfo.basePipelineIndex = -1; // Optional

            VkPipeline pipeline;

            if (vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline) != VK_SUCCESS) {
                throw std::runtime_error("failed to create graphics pipeline!");
            }

            if(fragShaderModule) {
                vkDestroyShaderModule(device, fragShaderModule.value(), nullptr);
            }
            vkDestroyShaderModule(device, vertShaderModule, nullptr);
            
            managedPipelines.push_back(pipeline);

            return pipeline;
        }

        static string vertCodePath(string name) {
            return "shaders/compiled/" + name + "_vert.spv";
        }

        static string fragCodePath(string name) {
            return "shaders/compiled/" + name + "_frag.spv";
        }

        static string compCodePath(string name) {
            return "shaders/compiled/" + name + "_comp.spv";
        }

        
    private:
        struct QueueFamilies {
            std::optional<uint32_t> graphicsFamily;
            std::optional<uint32_t> presentFamily;
            std::optional<uint32_t> transferFamily;
            std::optional<uint32_t> computeFamily;
            bool isComplete() {
                return graphicsFamily.has_value() && presentFamily.has_value() && transferFamily.has_value() && computeFamily.has_value();
            }
        };

        struct SwapChainSupportDetails {
            VkSurfaceCapabilitiesKHR capabilities;
            std::vector<VkSurfaceFormatKHR> formats;
            std::vector<VkPresentModeKHR> presentModes;
        };

       

        struct RenderObject {
            MeshBuffer meshBuffer;
            glm::mat4 matrix;
            Material material;
            RenderingSettings settings;
            Buffer matrixBuffer;
            int instanceCount = 1;
            char extraData[48];

            RenderObject(MeshBuffer meshBuffer,glm::mat4 matrix,Material material,RenderingSettings settings = RenderingSettings()) : meshBuffer(meshBuffer), matrix(matrix), material(material), settings(settings) {

            }
            RenderObject(MeshBuffer meshBuffer,Buffer indexBuffer,int instanceCount,Material material,RenderingSettings settings = RenderingSettings()) : meshBuffer(meshBuffer), matrixBuffer(indexBuffer),instanceCount(instanceCount), material(material), settings(settings) {

            }
        };

        const std::vector<const char*> validationLayers = {
            "VK_LAYER_KHRONOS_validation",
        };

        std::vector<const char*> deviceExtensions = {
            VK_KHR_SWAPCHAIN_EXTENSION_NAME,
            VK_EXT_DESCRIPTOR_INDEXING_EXTENSION_NAME,
            VK_KHR_MAINTENANCE_3_EXTENSION_NAME,
            VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME,
            VK_KHR_DEVICE_GROUP_EXTENSION_NAME,
            VK_EXT_SCALAR_BLOCK_LAYOUT_EXTENSION_NAME,
            
        };

        struct TextureResources {

            Image image;
            VkSampler sampler;
            VkImageView view;
            TextureInfo info;

            VkDescriptorSet imguiDesciptor;
                
        };

        struct BufferTransfer {
            Buffer stagingBuffer;
            VkFence fence;
            VkCommandBuffer commandBuffer;
        };

        VmaAllocator allocator;

        uint32_t imageIndex;
        
        VkInstance vkInstance;
        VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
        VkDevice device;
        VkQueue graphicsQueue;
        VkQueue presentQueue;
        VkQueue transferQueue;
        std::mutex queueMtx;
        VkSurfaceKHR vkSurface;
        VkSwapchainKHR swapChain;
        std::vector<VkImage> swapChainImages;
        VkFormat swapChainImageFormat;
        VkExtent2D swapChainExtent;
        std::vector<VkImageView> swapChainImageViews;
        VkRenderPass renderPass;
        std::vector<VkFramebuffer> frameBuffers;
        VkCommandPool commandPool;

        VkSemaphore acquireSemaphores[FRAMES_IN_FLIGHT];
        std::vector<VkSemaphore> submitSemaphores;
        VkFence inFlightFences[FRAMES_IN_FLIGHT];
        VkCommandBuffer commandBuffers[FRAMES_IN_FLIGHT];
        unsigned int frameIndex = 0;
        unsigned int testIndex = 0;

        bool hasSwapChain = false;

        bool imGuiEnabled = false;

        VkPipelineLayout pipelineLayout;
        
        VkDescriptorSetLayout descriptorSetLayout;
        VkDescriptorPool descriptorPool;
        VkDescriptorSet descriptorSet;

        std::vector<TextureResources> textures;
        std::array<Buffer,FRAMES_IN_FLIGHT> defaultMatrixBuffers;
         std::array<VkDeviceAddress,FRAMES_IN_FLIGHT> defaultMatrixBufferAddresses;
        std::array<Buffer,FRAMES_IN_FLIGHT*2> uniformBuffers;

        Image depthImage;
        VkImageView depthImageView;

        VkFramebuffer shadowFramebuffer;
        VkRenderPass shadowRenderPass;

        Image shadowImage;
        VkImageView shadowImageView;
        VkSampler shadowSampler;

        Image renderTargetImages[RENDER_TARGET_COUNT];
        VkImageLayout renderTargetImageLayouts[RENDER_TARGET_COUNT];
        VkImageView renderTargetImageViews[RENDER_TARGET_COUNT];

        vec2 screenSize = {};

        std::vector<std::optional<Buffer>> managedBuffers;
        int totalAllocatedBuffersCount = 0; //for the unique ids

        std::vector<VkPipeline> managedPipelines;

        std::vector<RenderObject> renderObjects;

        BufferTransfer bufferTransfers[TRANSFER_COUNT];
        size_t nextTransferIndex = 0;

        VkDebugUtilsMessengerEXT debugMessenger;

        VkPipeline postProcessing;

        VkDescriptorPool imguiPool;

        //TracyVkCtx tracyCtx;

        void createVkInstance(string name) {

            if(volkInitialize() != VK_SUCCESS) {
                throw std::runtime_error("failed to initalize volk");
            }

            if (enableValidationLayers && !checkValidationLayerSupport()) {
                throw std::runtime_error("validation layers requested, but not available!");
            }

            //set up app info
            VkApplicationInfo appInfo{};
            appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
            appInfo.pApplicationName = name.c_str();
            appInfo.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
            appInfo.pEngineName = "No Engine";
            appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
            appInfo.apiVersion = apiVersion;

            //set up create info
            VkInstanceCreateInfo createInfo{};
            createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
            createInfo.pApplicationInfo = &appInfo;

            std::vector<VkValidationFeatureEnableEXT>  validation_feature_enables = {VK_VALIDATION_FEATURE_ENABLE_DEBUG_PRINTF_EXT};

            VkValidationFeaturesEXT validation_features{};
            validation_features.sType = VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT;
            validation_features.enabledValidationFeatureCount = 1;
            validation_features.pEnabledValidationFeatures    = validation_feature_enables.data();
            validation_features.pNext = nullptr;

            if(enableValidationLayers) {
                createInfo.pNext = &validation_features;
            }

            // connect to glfw
            uint32_t glfwExtensionCount = 0;
            const char** glfwExtensions;

            glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

            std::vector<const char*> requiredExtensions;

            for(uint32_t i = 0; i < glfwExtensionCount; i++) {
                requiredExtensions.emplace_back(glfwExtensions[i]);
            }

            #ifdef __APPLE__
                requiredExtensions.emplace_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
            #endif
            requiredExtensions.emplace_back(VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME);
            requiredExtensions.emplace_back(VK_KHR_DEVICE_GROUP_CREATION_EXTENSION_NAME);

            // if validation layers
            if(enableValidationLayers) {
                requiredExtensions.emplace_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
            }

            #ifdef __APPLE__
                createInfo.flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
            #endif

            createInfo.enabledExtensionCount = (uint32_t) requiredExtensions.size();
            createInfo.ppEnabledExtensionNames = requiredExtensions.data();

            //validation layers
            if (enableValidationLayers) {
                createInfo.enabledLayerCount = static_cast<uint32_t>(validationLayers.size());
                createInfo.ppEnabledLayerNames = validationLayers.data();
            } else {
                createInfo.enabledLayerCount = 0;
            }

            VkResult result = vkCreateInstance(&createInfo, nullptr, &vkInstance);
            if(result != VK_SUCCESS) {
                std::cout << result << std::endl;
                throw std::runtime_error("failed to create vulkan instance");
            }

            volkLoadInstance(vkInstance);

            
            //vkSetDebugUtilsObjectNameEXT = (PFN_vkSetDebugUtilsObjectNameEXT)(vkGetInstanceProcAddr(vkInstance,"vkSetDebugUtilsObjectNameEXT"));
        }

        // from vulkan-tutorial https://vulkan-tutorial.com/Drawing_a_triangle/Setup/Validation_layers
        void setupDebugMessenger() {
            if (!enableValidationLayers) return;

            VkDebugUtilsMessengerCreateInfoEXT createInfo{};
            createInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
            createInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
            createInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
            createInfo.pfnUserCallback = debugCallback;
            createInfo.pUserData = nullptr; // Optional

            if (vkCreateDebugUtilsMessengerEXT(vkInstance,&createInfo,nullptr,&debugMessenger) != VK_SUCCESS) {
                throw std::runtime_error("failed to set up debug messenger!");
            }


        }

        static void debugAllocate(VmaAllocator allocator, uint32_t memoryType, VkDeviceMemory memory, VkDeviceSize size, void *pUserData) {
            //std::cout << "allocated  of size " << size << std::endl;
        }

        static void debugFree(VmaAllocator allocator, uint32_t memoryType, VkDeviceMemory memory, VkDeviceSize size, void *pUserData) {
            //std::cout << "freed  of size " << size << std::endl;
        }

        void setupAllocator() {

            VmaVulkanFunctions vulkanFunctions = {};

            VmaDeviceMemoryCallbacks callback{};
            // callback.pfnAllocate = &Vulkan::debugAllocate;
            // callback.pfnFree = &Vulkan::debugFree;
            
            VmaAllocatorCreateInfo allocatorCreateInfo = {};
            allocatorCreateInfo.flags = VMA_ALLOCATOR_CREATE_EXT_MEMORY_BUDGET_BIT | VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;
            allocatorCreateInfo.vulkanApiVersion = VK_API_VERSION_1_0;
            allocatorCreateInfo.physicalDevice = physicalDevice;
            allocatorCreateInfo.device = device;
            allocatorCreateInfo.instance = vkInstance;
            allocatorCreateInfo.pVulkanFunctions = &vulkanFunctions;
            allocatorCreateInfo.pDeviceMemoryCallbacks = &callback;
            
            
            
            if(vmaImportVulkanFunctionsFromVolk(&allocatorCreateInfo,&vulkanFunctions) != VK_SUCCESS) {
                throw std::runtime_error("failed to find functions from volk");
            }

            if(vmaCreateAllocator(&allocatorCreateInfo, &allocator) != VK_SUCCESS) {
                throw std::runtime_error("failed to find create allocator");
            }

        }

        void pickPhysicalDevice() {
            uint32_t deviceCount = 0;
            vkEnumeratePhysicalDevices(vkInstance, &deviceCount, nullptr);
            if (deviceCount == 0) {
                throw std::runtime_error("failed to find GPUs with Vulkan support!");
            }
            std::cout << "device count: " << deviceCount << std::endl;
            std::vector<VkPhysicalDevice> devices(deviceCount);
            vkEnumeratePhysicalDevices(vkInstance, &deviceCount, devices.data());
            
            for (const auto& device : devices) {

                if (isDeviceSuitable(device)) {
                    physicalDevice = device;
                    break;
                }
            }

            if (physicalDevice == VK_NULL_HANDLE) {
                throw std::runtime_error("failed to find a suitable GPU!");
            }

        }

        QueueFamilies findQueueFamilies(VkPhysicalDevice device ) {

            uint32_t queueFamilyCount = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, nullptr);

            std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
            vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCount, queueFamilies.data());

            
            
            QueueFamilies result;
            int i = 0;
            for (const auto& queueFamily : queueFamilies) {
                if ((queueFamily.queueFlags & VK_QUEUE_GRAPHICS_BIT) && (queueFamily.queueFlags & VK_QUEUE_COMPUTE_BIT)) { // combined queue family for now
                    result.graphicsFamily = i;
                }

                if (queueFamily.queueFlags & VK_QUEUE_TRANSFER_BIT) {
                    result.transferFamily = i;
                }

                if (queueFamily.queueFlags & VK_QUEUE_COMPUTE_BIT) {
                    result.computeFamily = i;
                }
                

                VkBool32 presentSupport = false;
                vkGetPhysicalDeviceSurfaceSupportKHR(device, i, vkSurface, &presentSupport);

                if (presentSupport) {
                    result.presentFamily = i;
                }

                if (result.isComplete()) {
                    break; //early exit
                }

                i++;
            }
            return result;
        }

        SwapChainSupportDetails querySwapChainSupport(VkPhysicalDevice device) {
            SwapChainSupportDetails details;

            vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, vkSurface, &details.capabilities);

            uint32_t formatCount;
            vkGetPhysicalDeviceSurfaceFormatsKHR(device, vkSurface, &formatCount, nullptr);

            if (formatCount != 0) {
                details.formats.resize(formatCount);
                vkGetPhysicalDeviceSurfaceFormatsKHR(device, vkSurface, &formatCount, details.formats.data());
            }

            uint32_t presentModeCount;
            vkGetPhysicalDeviceSurfacePresentModesKHR(device, vkSurface, &presentModeCount, nullptr);

            if (presentModeCount != 0) {
                details.presentModes.resize(presentModeCount);
                vkGetPhysicalDeviceSurfacePresentModesKHR(device, vkSurface, &presentModeCount, details.presentModes.data());
            }

            return details;
        }

        VkSurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<VkSurfaceFormatKHR>& availableFormats) {

            for (const auto& availableFormat : availableFormats) {
                if (availableFormat.format == VK_FORMAT_B8G8R8A8_SRGB && availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                    return availableFormat;
                }
            }

            return availableFormats[0];
        }

        VkFormat choosePostProcessImageFormat(const std::vector<VkFormat>& availableFormats) {

            

            for (const auto& availableFormat : availableFormats) {
                VkFormatProperties props;
                vkGetPhysicalDeviceFormatProperties ( physicalDevice, availableFormat, &props );
                if (props.optimalTilingFeatures & VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT)
                {
                    return availableFormat;
                }
            }
            throw std::runtime_error("No Post Processing format found!");
        }

        VkPresentModeKHR chooseSwapPresentMode(const std::vector<VkPresentModeKHR>& availablePresentModes) {
            for (VkPresentModeKHR mode : availablePresentModes)
            {
                if(mode == VK_PRESENT_MODE_MAILBOX_KHR) {
                    return mode;
                }
            }
            
            return VK_PRESENT_MODE_FIFO_KHR;
        }

        VkExtent2D chooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities) {
            //honestly ive lost the plot here
            if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max()) {
                return capabilities.currentExtent;
            } else {

                auto size = window->getFrameBufferSize();


                VkExtent2D actualExtent = {
                    static_cast<uint32_t>(size.x),
                    static_cast<uint32_t>(size.y)
                };

                actualExtent.width = std::clamp(actualExtent.width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
                actualExtent.height = std::clamp(actualExtent.height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height);

                return actualExtent;
            }
        }

        void createSwapChain() {
            SwapChainSupportDetails swapChainSupport = querySwapChainSupport(physicalDevice);

            VkSurfaceFormatKHR surfaceFormat = chooseSwapSurfaceFormat(swapChainSupport.formats);
            VkPresentModeKHR presentMode = chooseSwapPresentMode(swapChainSupport.presentModes);
            VkExtent2D extent = chooseSwapExtent(swapChainSupport.capabilities);

            uint32_t imageCount = swapChainSupport.capabilities.minImageCount + 1; //we want one more than the min for performance
            if (swapChainSupport.capabilities.maxImageCount > 0 && imageCount > swapChainSupport.capabilities.maxImageCount) { //lets not go over
                imageCount = swapChainSupport.capabilities.maxImageCount; //0 is a special case, it means theres no maxiumum
            }
            submitSemaphores.resize(imageCount);

            VkSwapchainCreateInfoKHR createInfo{};
            createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
            createInfo.surface = vkSurface;
            createInfo.minImageCount = imageCount;
            createInfo.imageFormat = surfaceFormat.format;
            createInfo.imageColorSpace = surfaceFormat.colorSpace;
            createInfo.imageExtent = extent;
            createInfo.imageArrayLayers = 1;
            createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT; // for blitting to after post processing
            if(hasSwapChain) {
                createInfo.oldSwapchain = swapChain;
            } else {
                createInfo.oldSwapchain = VK_NULL_HANDLE;
            }

            QueueFamilies families = findQueueFamilies(physicalDevice);
            uint32_t queueFamilyIndices[] = {families.graphicsFamily.value(), families.presentFamily.value()};

            if (families.graphicsFamily != families.presentFamily) {
                createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
                createInfo.queueFamilyIndexCount = 2;
                createInfo.pQueueFamilyIndices = queueFamilyIndices;
            } else {
                createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
                createInfo.queueFamilyIndexCount = 0; // Optional
                createInfo.pQueueFamilyIndices = nullptr; // Optional
            }

            createInfo.preTransform = swapChainSupport.capabilities.currentTransform; //no transformation
            createInfo.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR; //no transperancy in the window itself

            createInfo.presentMode = presentMode;
            createInfo.clipped = VK_TRUE; //we dont care about pixels covered by other windows

            if (vkCreateSwapchainKHR(device, &createInfo, nullptr, &swapChain) != VK_SUCCESS) {
                throw std::runtime_error("failed to create swap chain!");
            }
            if(hasSwapChain) vkDestroySwapchainKHR(device,createInfo.oldSwapchain,nullptr);
            hasSwapChain = true;

            vkGetSwapchainImagesKHR(device, swapChain, &imageCount, nullptr);
            swapChainImages.resize(imageCount);
            vkGetSwapchainImagesKHR(device, swapChain, &imageCount, swapChainImages.data());

            for (size_t i = 0; i < imageCount; i++)
            {
                setObjectName(swapChainImages[i],VK_OBJECT_TYPE_IMAGE,"swapchain_" + std::to_string(i));
            }
            

            swapChainImageFormat = surfaceFormat.format;
            swapChainExtent = extent;

        }

        void createImageViews() {
            swapChainImageViews.resize(swapChainImages.size());
            for (size_t i = 0; i < swapChainImages.size(); i++) {
                swapChainImageViews[i] = createImageView(swapChainImages[i], swapChainImageFormat,VK_IMAGE_ASPECT_COLOR_BIT);
            }
        }

        void updateDefaultMatrixBuffer(uint32_t currentFrame) {
            std::vector<glm::mat4> data;
            data.resize(renderObjects.size());
            for (size_t i = 0; i < renderObjects.size(); i++)
            {
                data[i] = renderObjects[i].matrix;
            }
            void* dataPtr = data.data();
            memcpy(defaultMatrixBuffers[currentFrame].allocationInfo.pMappedData, data.data(), sizeof(glm::mat4) * data.size()); //matrix buffer is always mapped
        }

        void updateUniformBuffer(uint32_t currentFrame,const Camera& camera) {
            
            vec3 normalizedLightDirection = glm::normalize(mainLight.direction);

            SceneDataBufferObject ubo{};

            ubo.view = camera.getViewMatrix();

            ubo.proj = camera.getProjectionMatrix();
            ubo.proj[1][1] *= -1; //flip the y because theres discrepancy
            
            ubo.viewDir = camera.rotation * vec3(0,0,1);
            ubo.screenSize = screenSize;

            ubo.mainLightColor = mainLight.color.asVec3();
            ubo.mainLightDirection = normalizedLightDirection;
            ubo.ambientLightColor = ambientLight.asVec3();
            

            screenSize = window->getFrameBufferSize();
            
            ubo.screen = glm::ortho(0.0f,screenSize.x,0.0f,screenSize.y);

            #if __APPLE__
                vmaCopyMemoryToAllocation(allocator, &ubo, uniformBuffers[currentFrame].allocation,0,sizeof(ubo));
            #else
                memcpy(uniformBuffers[currentFrame].allocationInfo.pMappedData, &ubo, sizeof(ubo)); //uniform buffer is always mapped
            #endif

            // the shadow pass has its own UBO
            SceneDataBufferObject shadowUBO{};
            
            vec3 shadowBoundsPos = camera.position;
            quat shadowBoundsRot = glm::quatLookAt(normalizedLightDirection,vec3(0.0f,1.0f,0.0f));

            // round to nearest texel
            // shadowBoundsPos = glm::inverse(shadowBoundsRot) * shadowBoundsPos;
            // float roundFactor = (shadowMapSize/(shadowDist*2));
            // shadowBoundsPos.x = glm::floor(shadowBoundsPos.x * roundFactor) / roundFactor;
            // shadowBoundsPos.y = glm::floor(shadowBoundsPos.y * roundFactor) / roundFactor;
            // shadowBoundsPos = shadowBoundsRot * shadowBoundsPos;


            glm::mat4 view = glm::mat4(1.0f);
            view = glm::toMat4(glm::inverse(shadowBoundsRot)) * view;
            view = glm::translate(view,-shadowBoundsPos);

            shadowUBO.view = view;

            shadowUBO.proj = glm::orthoRH_ZO(-shadowDist,shadowDist,shadowDist,-shadowDist,-shadowDist,shadowDist);
            shadowUBO.viewDir = normalizedLightDirection;

            shadowUBO.mainLightColor = vec3(7.0f,9.0f,3.0f);

            #if __APPLE__
                vmaCopyMemoryToAllocation(allocator, &shadowUBO, uniformBuffers[currentFrame+FRAMES_IN_FLIGHT].allocation,0,sizeof(shadowUBO));
            #else
                memcpy(uniformBuffers[currentFrame+FRAMES_IN_FLIGHT].allocationInfo.pMappedData, &shadowUBO, sizeof(shadowUBO));
            #endif

        }

        void recordShadowRenderPass(VkCommandBuffer commandBuffer,const Camera& camera) {
            // Shadow Pass
            VkRenderPassBeginInfo renderPassInfo{};
            renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            renderPassInfo.renderPass = shadowRenderPass;
            renderPassInfo.framebuffer = shadowFramebuffer;
            
            renderPassInfo.renderArea.offset = {0, 0};
            renderPassInfo.renderArea.extent = {shadowMapSize,shadowMapSize};
            
            std::array<VkClearValue, 1> clearValues{};
            clearValues[0].depthStencil = {1.0f, 0};
            
            renderPassInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
            renderPassInfo.pClearValues = clearValues.data();
            
            vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);
            //TracyVkZone(tracyCtx,commandBuffers[frameIndex],"DrawFrame");

            VkViewport viewport{};
            viewport.x = 0.0f;
            viewport.y = 0.0f;
            viewport.width = static_cast<float>(shadowMapSize);
            viewport.height = static_cast<float>(shadowMapSize);
            viewport.minDepth = 0.0f;
            viewport.maxDepth = 1.0f;
            vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

            VkRect2D scissor{};
            scissor.offset = {0, 0};
            scissor.extent = {shadowMapSize,shadowMapSize};
            vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

            RenderPassContext context(RenderPassType::Shadow);

            int i = 0;
            for (auto& renderObject : renderObjects)
            {
                recordRenderObject(commandBuffer,camera,renderObject,i,context);
                i++;
            }

            vkCmdEndRenderPass(commandBuffer);

        }

        void createDefaultMatrixBuffer(VkDeviceSize size) {
            for (size_t i = 0; i < FRAMES_IN_FLIGHT; i++)
            {
                
                defaultMatrixBuffers[i] = createManagedBuffer(size,VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,0,VMA_ALLOCATION_CREATE_MAPPED_BIT | VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,"matrix" + std::to_string(i));
                
                VkBufferDeviceAddressInfoKHR addressInfo{};
                addressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
                addressInfo.buffer = defaultMatrixBuffers[i].buffer;

                defaultMatrixBufferAddresses[i] = vkGetBufferDeviceAddressKHR(device, &addressInfo);
            }
            
        }

        enum class RenderPassType {
            Main,
            Shadow
        };

        struct RenderPassContext {
            RenderPassType type = {};
            VkPipeline currentPipeline = VK_NULL_HANDLE;
            VkBuffer currentMeshBuffer = VK_NULL_HANDLE;
            Frustum frustum = {};
            RenderPassContext(RenderPassType type) : type(type) {

            }
        };

        bool testFrustumPoint(vec3 position,const Camera& camera) {
            vec4 viewPosition = camera.getProjectionMatrix() * camera.getViewMatrix() * glm::vec4(position, 1.0f);
            viewPosition /= viewPosition.w;
            if(viewPosition.x < -1.0f || viewPosition.x > 1.0f || viewPosition.y < -1.0f || viewPosition.y > 1.0f || viewPosition.z < -1.0f || viewPosition.z > 1.0f) {
                // object is outside of the view frustum, skip rendering
                return false;
            }
            return true;
        }

        bool AABBisOnOrForwardPlane(vec3 min,vec3 max,Ray plane) {
            vec3 center = (min + max) * 0.5f;
            vec3 extents = (max - center);

            float r = extents.x * std::abs(plane.direction.x) + extents.y * std::abs(plane.direction.y) + extents.z * std::abs(plane.direction.z);

            float planeDistance = glm::dot(plane.direction, plane.origin);

            float distance = glm::dot(plane.direction, center) - planeDistance;
            if(distance < -r) {
                return false;
            }
            return true;
        }

        bool frustumCull(vec3 min,vec3 max,Frustum frustum) {

            // if(AABBisOnOrForwardPlane(min,max,frustum.topFace)) {
            //     return false;
            // }

            if(AABBisOnOrForwardPlane(min,max,frustum.nearFace) && AABBisOnOrForwardPlane(min,max,frustum.farFace) && AABBisOnOrForwardPlane(min,max,frustum.leftFace) && AABBisOnOrForwardPlane(min,max,frustum.rightFace) && AABBisOnOrForwardPlane(min,max,frustum.topFace) && AABBisOnOrForwardPlane(min,max,frustum.bottomFace)) {
                return false;
            }
            return true;
        }

        void recordRenderObject(VkCommandBuffer commandBuffer,const Camera& camera,RenderObject& renderObject,int index,RenderPassContext& context) {
            if(context.type == RenderPassType::Main && !renderObject.settings.mainPass) return;
            if(context.type == RenderPassType::Shadow && !renderObject.settings.shadowPass) return;

            if(!renderObject.material.isValid()) {
                return;
            }

            totalDrawCalls++;

            MeshBuffer& meshBuffer = renderObject.meshBuffer;
            if(context.currentMeshBuffer != meshBuffer.buffer) {
                
                VkBuffer vertexBuffers[] = {meshBuffer.buffer};
                VkDeviceSize offsets[] = {0};
                vkCmdBindVertexBuffers(commandBuffer,0,1,vertexBuffers,offsets);
                vkCmdBindIndexBuffer(commandBuffer, meshBuffer.buffer, meshBuffer.indexOffset, VK_INDEX_TYPE_UINT16);
                context.currentMeshBuffer = meshBuffer.buffer;
            }

            auto requiredPipeline = context.type == RenderPassType::Shadow ? renderObject.material.shadowPipeline : renderObject.material.pipeline;

            if(requiredPipeline != context.currentPipeline) {
                vkCmdBindPipeline(commandBuffer,VK_PIPELINE_BIND_POINT_GRAPHICS,requiredPipeline);
                context.currentPipeline = requiredPipeline;
            }

            MeshPushConstant pushConstant;
            pushConstant.frameIndex = frameIndex;
            if(context.type == RenderPassType::Shadow) {
                pushConstant.frameIndex += FRAMES_IN_FLIGHT;
            }
            pushConstant.materialData = renderObject.material.data;
            if(renderObject.matrixBuffer.buffer == VK_NULL_HANDLE) {
                pushConstant.matrixBuffer = defaultMatrixBufferAddresses[frameIndex]+(index*sizeof(glm::mat4));
            } else {
                VkBufferDeviceAddressInfo info = {};
                info.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
                info.buffer = renderObject.matrixBuffer.buffer;
                pushConstant.matrixBuffer = vkGetBufferDeviceAddress(device,&info);
            }

            if(renderObject.settings.frustumCulling) {
                vec3 min = renderObject.settings.boundsMin;
                vec3 max = renderObject.settings.boundsMax;
                if(frustumCull(min, max, context.frustum)) {
                    return;
                }
            }

            renderedDrawCalls++;


            // if(renderObject.settings.faceCamera) {
            //     pushConstant.matrix *= glm::toMat4(camera.rotation);
            // }
            std::copy(std::begin(renderObject.extraData),std::end(renderObject.extraData),std::begin(pushConstant.extraData));
            //std::cout << sizeof(MeshPushConstant) << std::endl;
            vkCmdPushConstants(commandBuffer,pipelineLayout,VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(MeshPushConstant),&pushConstant);

            if(context.currentMeshBuffer == VK_NULL_HANDLE) {
                std::cout << "drawing null mesh" << std::endl;
            }
            
            
            vkCmdDrawIndexed(commandBuffer, meshBuffer.indexCount, renderObject.instanceCount, 0, 0, 0);
        }


        void recordMainRenderPass(VkCommandBuffer commandBuffer,const Camera& camera,int renderTargetIndex) {
            VkRenderPassBeginInfo renderPassInfo{};
            renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
            renderPassInfo.renderPass = renderPass;
            renderPassInfo.framebuffer = frameBuffers[renderTargetIndex];
            renderTargetImageLayouts[renderTargetIndex] = VK_IMAGE_LAYOUT_GENERAL;

            renderPassInfo.renderArea.offset = {0, 0};
            renderPassInfo.renderArea.extent = swapChainExtent;

            std::array<VkClearValue, 2> clearValues{};
            clearValues[0].color = {{0.0f, 0.0f, 0.01f, 1.0f}};
            clearValues[1].depthStencil = {1.0f, 0};

            renderPassInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
            renderPassInfo.pClearValues = clearValues.data();

            vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

            VkViewport viewport{};
            viewport.x = 0.0f;
            viewport.y = 0.0f;
            viewport.width = static_cast<float>(swapChainExtent.width);
            viewport.height = static_cast<float>(swapChainExtent.height);
            viewport.minDepth = 0.0f;
            viewport.maxDepth = 1.0f;
            vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

            VkRect2D scissor{};
            scissor.offset = {0, 0};
            scissor.extent = swapChainExtent;
            vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
            // vkCmdSetLineWidth(commandBuffer,5.0f); sadly doesn't exist on mac so theres no point adding support now lol

            RenderPassContext context(RenderPassType::Main);

            context.frustum = camera.getFrustum();

            int i = 0;
            for (auto& renderObject : renderObjects)
            {

                recordRenderObject(commandBuffer,camera,renderObject,i,context);
                i++;
            }

            if(imGuiEnabled) ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), commandBuffer);

            vkCmdEndRenderPass(commandBuffer);
        }

        void recordBlitToSwapchain(VkCommandBuffer commandBuffer,int renderTargetIndex,int swapchainImageIndex) {

            // copy result into swapchain image

            VkImageSubresourceLayers subLayer{};

            subLayer.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            subLayer.baseArrayLayer = 0;
            subLayer.layerCount = 1;
            subLayer.mipLevel = 0;

            VkImageBlit blit{};
            blit.srcOffsets[0] = {0,0};
            blit.srcOffsets[1] = {static_cast<int32_t>(swapChainExtent.width),static_cast<int32_t>(swapChainExtent.height),1};
            blit.dstOffsets[0] = {0,0};
            blit.dstOffsets[1] = {static_cast<int32_t>(swapChainExtent.width),static_cast<int32_t>(swapChainExtent.height),1};
            blit.srcSubresource = subLayer;
            blit.dstSubresource = subLayer;
            

            vkCmdBlitImage(commandBuffer,renderTargetImages[renderTargetIndex].image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,swapChainImages[swapchainImageIndex],VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&blit,VK_FILTER_NEAREST);
        }

        void recordBeginCommandBufferLabel(VkCommandBuffer commandBuffer,string name) {
            if(enableValidationLayers) {
                VkDebugUtilsLabelEXT label{VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT};
                label.pLabelName = name.c_str();
                vkCmdBeginDebugUtilsLabelEXT(commandBuffer,&label);
            }
        }

        void recordEndCommandBufferLabel(VkCommandBuffer commandBuffer) {
            if(enableValidationLayers) {
                vkCmdEndDebugUtilsLabelEXT(commandBuffer);
            }
        }

        void recreateSwapChain() {
            // handle minimization
            do {
                screenSize = window->getFrameBufferSize();
                glfwWaitEvents();
            } while  (screenSize.x == 0 || screenSize.y == 0);
            
            vkDeviceWaitIdle(device);

            cleanupSwapChain();
            
            createSwapChain();
            createImageViews();
            createDepthResources();
            
            // redo pp images
            cleanupRenderTargetImages();
            createRenderTargetImages();
            updateRenderTargetDescriptors();

            // needs to be after post
            createFrameBuffers();
        }



        bool isDeviceSuitable(VkPhysicalDevice device) {

            VkPhysicalDeviceProperties deviceProperties;
            vkGetPhysicalDeviceProperties(device, &deviceProperties);

            auto workGroupSizes = deviceProperties.limits.maxComputeWorkGroupSize;
            std::cout << std::format("work group max {},{},{}",workGroupSizes[0],workGroupSizes[1],workGroupSizes[2]) << std::endl;

            // VkPhysicalDeviceFeatures deviceFeatures;
            // vkGetPhysicalDeviceFeatures(device, &deviceFeatures);

            

            auto families = findQueueFamilies(device);

            bool extensionsSupported = checkDeviceExtensionSupport(device);

            bool swapChainAdequate = false;
            if (extensionsSupported) {
                SwapChainSupportDetails swapChainSupport = querySwapChainSupport(device);
                swapChainAdequate = !swapChainSupport.formats.empty() && !swapChainSupport.presentModes.empty();
            }

            VkPhysicalDeviceFeatures supportedFeatures;
            vkGetPhysicalDeviceFeatures(device, &supportedFeatures);
            

            std::cout << "device support families:" << families.isComplete() << " extensions: " << extensionsSupported << " swapchain: " << swapChainAdequate << " samplerAniso:" << supportedFeatures.samplerAnisotropy << std::endl;

            return families.isComplete() && extensionsSupported && swapChainAdequate && supportedFeatures.samplerAnisotropy;
        }

        bool checkDeviceExtensionSupport(VkPhysicalDevice device) {
            uint32_t extensionCount;
            vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, nullptr);

            std::vector<VkExtensionProperties> availableExtensions(extensionCount);
            vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCount, availableExtensions.data());

            std::set<std::string> requiredExtensions(deviceExtensions.begin(), deviceExtensions.end());

            for (const auto& extension : availableExtensions) {
                requiredExtensions.erase(extension.extensionName);
            }

            for(const auto& extension : requiredExtensions) {
                std::cout << "extension not available: " << extension << std::endl;
            }

            return requiredExtensions.empty();
        }

        bool checkValidationLayerSupport() {
            uint32_t layerCount;
            vkEnumerateInstanceLayerProperties(&layerCount, nullptr);

            std::vector<VkLayerProperties> availableLayers(layerCount);
            vkEnumerateInstanceLayerProperties(&layerCount, availableLayers.data());

            for (const char* layerName : validationLayers) {
                bool layerFound = false;

                for (const auto& layerProperties : availableLayers) {
                    if (strcmp(layerName, layerProperties.layerName) == 0) {
                        layerFound = true;
                        break;
                    }
                }

                if (!layerFound) {
                    std::cout << "validation layer missing: " << layerName << std::endl;
                    return false;
                }
            }

            return true;
        }

        void createSurface() {

            window->createSurface(vkInstance,&vkSurface);

            

        }

        void createLogicalDevice() {
            QueueFamilies families = findQueueFamilies(physicalDevice);

            std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
            std::set<uint32_t> uniqueQueueFamilies = {families.graphicsFamily.value(), families.presentFamily.value(),families.transferFamily.value()};

            float queuePriority = 1.0f; //create all the queues we need for each family
            for (uint32_t queueFamily : uniqueQueueFamilies) {
                VkDeviceQueueCreateInfo queueCreateInfo{};
                queueCreateInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
                queueCreateInfo.queueFamilyIndex = queueFamily;
                queueCreateInfo.queueCount = 1;
                queueCreateInfo.pQueuePriorities = &queuePriority;
                queueCreateInfos.push_back(queueCreateInfo);
            }
            
                        
            VkPhysicalDeviceVulkan13Features deviceFeatures13{};
            deviceFeatures13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
            deviceFeatures13.synchronization2 = VK_TRUE;

            VkPhysicalDeviceBlendOperationAdvancedFeaturesEXT blendOperationFeatures{};
            blendOperationFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BLEND_OPERATION_ADVANCED_FEATURES_EXT;
            blendOperationFeatures.pNext = &deviceFeatures13;

            VkPhysicalDeviceFeatures2 deviceFeatures2{};
            deviceFeatures2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
            deviceFeatures2.features.samplerAnisotropy = VK_TRUE;
            deviceFeatures2.features.fillModeNonSolid = VK_TRUE;
            deviceFeatures2.pNext = &blendOperationFeatures;

            VkPhysicalDeviceVulkan12Features deviceFeatures{};
            deviceFeatures.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;

            deviceFeatures.pNext = &deviceFeatures2;

            deviceFeatures.scalarBlockLayout = VK_TRUE;
            

            deviceFeatures.descriptorIndexing = VK_TRUE;
            deviceFeatures.runtimeDescriptorArray = VK_TRUE;
            deviceFeatures.descriptorBindingPartiallyBound = VK_TRUE;
            deviceFeatures.shaderStorageBufferArrayNonUniformIndexing = VK_TRUE;
            deviceFeatures.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
            deviceFeatures.shaderStorageImageArrayNonUniformIndexing = VK_TRUE;

            deviceFeatures.descriptorBindingStorageBufferUpdateAfterBind = VK_TRUE;
            deviceFeatures.descriptorBindingSampledImageUpdateAfterBind = VK_TRUE;
            deviceFeatures.descriptorBindingStorageImageUpdateAfterBind = VK_TRUE;
            deviceFeatures.descriptorBindingUniformBufferUpdateAfterBind = VK_TRUE;
            deviceFeatures.shaderUniformBufferArrayNonUniformIndexing = VK_TRUE;
            deviceFeatures.bufferDeviceAddress = true;
            //deviceFeatures.pNext = &descriptorIndexingFeatures;
            VkDeviceCreateInfo createInfo{};
            createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO; 
            createInfo.queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size());
            createInfo.pQueueCreateInfos = queueCreateInfos.data();
            createInfo.pNext = &deviceFeatures;

            #ifdef __APPLE__
                deviceExtensions.push_back("VK_KHR_portability_subset"); //I think this is for moltenVK
            #endif

            createInfo.enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size());
            createInfo.ppEnabledExtensionNames = deviceExtensions.data();

            createInfo.enabledLayerCount = 0;

            uint32_t count = 0;
            auto enumerateExtensionResult = vkEnumerateDeviceExtensionProperties(physicalDevice,nullptr, &count, nullptr);
            if (enumerateExtensionResult != VK_SUCCESS) {
                throw std::runtime_error("failed to get supported extensions count! " + enumerateExtensionResult);
            }

            std::vector<VkExtensionProperties> supportedExtensions(count);
            enumerateExtensionResult = vkEnumerateDeviceExtensionProperties(physicalDevice,nullptr, &count, supportedExtensions.data());
            if (enumerateExtensionResult != VK_SUCCESS) {
                throw std::runtime_error("failed to get supported extensions! " + enumerateExtensionResult);
            }

            for (auto instanceExtension : deviceExtensions)
            {
                bool supported = false;
                for (auto supportedExtension : supportedExtensions)
                {
                    if(supportedExtension.extensionName == (string)instanceExtension) { // convert to string to make sure the compare works
                        supported = true; // the extension is found
                        break;
                    }
                }
                if(!supported) {
                    //the extension was not found
                    throw std::runtime_error("missing extension: " + (string)instanceExtension);
                }
                
            }
            

            auto deviceResult = vkCreateDevice(physicalDevice, &createInfo, nullptr, &device);
            if (deviceResult != VK_SUCCESS) {
                 throw std::runtime_error("failed to create logical device! " + deviceResult);
            }

            volkLoadDevice(device);

            vkGetDeviceQueue(device, families.graphicsFamily.value(), 0, &graphicsQueue);
            vkGetDeviceQueue(device, families.presentFamily.value(), 0, &presentQueue);
            vkGetDeviceQueue(device, families.transferFamily.value(), 0, &transferQueue);

        }

        void createRenderPass() {
            VkAttachmentDescription colorAttachment{};
            colorAttachment.format = VK_FORMAT_R32G32B32A32_SFLOAT;
            colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
            colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;

            colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;

            colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            colorAttachment.finalLayout = VK_IMAGE_LAYOUT_GENERAL;  

            VkAttachmentReference colorAttachmentRef{};
            colorAttachmentRef.attachment = 0;
            colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

            VkAttachmentDescription depthAttachment{};
            depthAttachment.format = findDepthFormat();
            depthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
            depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

            VkAttachmentReference depthAttachmentRef{};
            depthAttachmentRef.attachment = 1;
            depthAttachmentRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

            VkSubpassDescription subpass{};
            subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
            subpass.colorAttachmentCount = 1;
            subpass.pColorAttachments = &colorAttachmentRef;
            subpass.pDepthStencilAttachment = &depthAttachmentRef;

            VkSubpassDependency dependency{}; //honestly, i have no idea what this does
            dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
            dependency.dstSubpass = 0;
            dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
            dependency.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
            dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

            std::array<VkAttachmentDescription, 2> attachments = {colorAttachment, depthAttachment};
            VkRenderPassCreateInfo renderPassInfo{};
            renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
            renderPassInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
            renderPassInfo.pAttachments = attachments.data();
            renderPassInfo.subpassCount = 1;
            renderPassInfo.pSubpasses = &subpass;
            renderPassInfo.dependencyCount = 1;
            renderPassInfo.pDependencies = &dependency;


            if (vkCreateRenderPass(device, &renderPassInfo, nullptr, &renderPass) != VK_SUCCESS) {
                throw std::runtime_error("failed to create render pass!");
            }

        }

        void createGraphicsPipelineLayout() {


            VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
            pipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
            pipelineLayoutInfo.setLayoutCount = 1;
            pipelineLayoutInfo.pSetLayouts = &descriptorSetLayout;
            
            VkPushConstantRange push_constant;
            //this push constant range starts at the beginning
            push_constant.offset = 0;
            //minimum required size
            push_constant.size = 128;
            //this push constant range is accessible everywhere
            push_constant.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_VERTEX_BIT;

            pipelineLayoutInfo.pushConstantRangeCount = 1;
            pipelineLayoutInfo.pPushConstantRanges = &push_constant;

            if (vkCreatePipelineLayout(device, &pipelineLayoutInfo, nullptr, &pipelineLayout) != VK_SUCCESS) {
                throw std::runtime_error("failed to create pipeline layout!");
            }
            
        }


        VkShaderModule createShaderModule(const std::vector<char>& code) {
            VkShaderModuleCreateInfo createInfo{};
            createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
            createInfo.codeSize = code.size();
            createInfo.pCode = reinterpret_cast<const uint32_t*>(code.data());

            VkShaderModule shaderModule;
            if (vkCreateShaderModule(device, &createInfo, nullptr, &shaderModule) != VK_SUCCESS) {
                throw std::runtime_error("failed to create shader module!");
            }
            

            return shaderModule;

        }

        void createFrameBuffers() {
            frameBuffers.resize(RENDER_TARGET_COUNT);

            for (size_t i = 0; i < RENDER_TARGET_COUNT; i++) {
                VkImageView attachments[] = {
                    renderTargetImageViews[i],
                    depthImageView
                };
                

                VkFramebufferCreateInfo framebufferInfo{};
                framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
                framebufferInfo.renderPass = renderPass;
                framebufferInfo.attachmentCount = 2;
                framebufferInfo.pAttachments = attachments;
                framebufferInfo.width = swapChainExtent.width;
                framebufferInfo.height = swapChainExtent.height;
                framebufferInfo.layers = 1;

                if (vkCreateFramebuffer(device, &framebufferInfo, nullptr, &frameBuffers[i]) != VK_SUCCESS) {
                    throw std::runtime_error("failed to create framebuffer!");
                }
            }
        }

        void createCommandPool() {

            QueueFamilies queueFamilies = findQueueFamilies(physicalDevice);

            VkCommandPoolCreateInfo poolInfo{};
            poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
            poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
            poolInfo.queueFamilyIndex = queueFamilies.graphicsFamily.value();

            if (vkCreateCommandPool(device, &poolInfo, nullptr, &commandPool) != VK_SUCCESS) {
                throw std::runtime_error("failed to create command pool!");
            }

        }

        void createFrameCommandBuffers() {
            VkCommandBufferAllocateInfo allocInfo{};
            allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
            allocInfo.commandPool = commandPool;
            allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
            allocInfo.commandBufferCount = 1;
            for (size_t i = 0; i < FRAMES_IN_FLIGHT; i++)
            {
                if (vkAllocateCommandBuffers(device, &allocInfo, &commandBuffers[i]) != VK_SUCCESS) {
                    throw std::runtime_error("failed to allocate command buffers!");
                }
            }
        }

        void createSyncObjects() {

            VkSemaphoreCreateInfo semaphoreInfo{};
            semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;

            VkFenceCreateInfo fenceInfo{};
            fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
            fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT; //so the first frame doesn't wait

            for (size_t i = 0; i < swapChainImages.size(); i++)
            {
                if(vkCreateSemaphore(device, &semaphoreInfo, nullptr, &submitSemaphores[i]) != VK_SUCCESS) {
                    throw std::runtime_error("failed to create image sync objects!");
                }
            }
            
            for (size_t i = 0; i < FRAMES_IN_FLIGHT; i++)
            {
                if (vkCreateSemaphore(device, &semaphoreInfo, nullptr, &acquireSemaphores[i]) != VK_SUCCESS ||
                    vkCreateFence(device, &fenceInfo, nullptr, &inFlightFences[i]) != VK_SUCCESS) {
                    throw std::runtime_error("failed to create frame sync objects!");
                }
            }

        }

        VkFence createFence(bool signaled = false) {
            VkFenceCreateInfo fenceInfo{};
            fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
            if(signaled) fenceInfo.flags = VK_FENCE_CREATE_SIGNALED_BIT;

            VkFence fence;
            if(vkCreateFence(device, &fenceInfo, nullptr, &fence) != VK_SUCCESS) {
                throw std::runtime_error("couldn't create fence");
            }
            return fence;
        }

        void destroyBuffer(Buffer buffer) {
            if(buffer.allocationIndex != -1) {
                managedBuffers[buffer.allocationIndex] = std::nullopt;
            }
            vmaDestroyBuffer(allocator, buffer.buffer, buffer.allocation);
        }

        void destroyImage(Image image) {
            vkDestroyImage(device,image.image,nullptr);
            vkFreeMemory(device,image.memory,nullptr);
        }

        void destroyTextureResources(TextureResources resources) {
            destroyImage(resources.image);
            vkDestroyImageView(device,resources.view,nullptr);
            vkDestroySampler(device,resources.sampler,nullptr);
        }

        void cleanupSwapChain() {
            for (auto framebuffer : frameBuffers) {
                vkDestroyFramebuffer(device, framebuffer, nullptr);
            }
            for (auto imageView : swapChainImageViews) {
                vkDestroyImageView(device, imageView, nullptr);
            }
            vkDestroyImageView(device, depthImageView, nullptr);
            destroyImage(depthImage);
        }

        uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties) {
            VkPhysicalDeviceMemoryProperties memProperties;
            vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProperties);

            for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++) {
                if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties) {
                    return i;
                }
            }

            throw std::runtime_error("failed to find suitable memory type!");

        }

        Buffer createBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties, VkMemoryAllocateFlags memoryAllocateFlags = 0,VmaAllocationCreateFlags allocationFlags = 0,string name = "buffer") {

            Buffer buffer;

            VkBufferCreateInfo bufferInfo{};
            bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
            bufferInfo.size = size;
            bufferInfo.usage = usage;
            bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
            
            VmaAllocationCreateInfo allocInfo = {};
            allocInfo.usage = VMA_MEMORY_USAGE_AUTO;
            allocInfo.flags = allocationFlags;
            
            if (vmaCreateBuffer(allocator, &bufferInfo, &allocInfo, &buffer.buffer, &buffer.allocation, &buffer.allocationInfo)) {
                throw std::runtime_error("failed to create buffer!");
            }
            vmaSetAllocationName(allocator, buffer.allocation, name.c_str());

            return buffer;

        }
        
        VkBufferMemoryBarrier createBufferBarrier(Buffer buffer) {
            VkBufferMemoryBarrier barrier{};
            barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
            barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
            barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            barrier.dstQueueFamilyIndex = 0;
            barrier.dstQueueFamilyIndex = 0;
            barrier.buffer = buffer.buffer;
            barrier.offset = 0;
            barrier.size = VK_WHOLE_SIZE;
            return barrier;
        }

        Buffer createManagedBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags properties,VkMemoryAllocateFlags memoryAllocateFlags = 0,VmaAllocationCreateFlags allocationFlags = 0,string name = "managed buffer") {
            Buffer buffer = createBuffer(size,usage,properties,memoryAllocateFlags,allocationFlags,name);
            buffer.allocationIndex = totalAllocatedBuffersCount;
            totalAllocatedBuffersCount++;
            managedBuffers.push_back(std::optional(buffer));
            return buffer;
        }


        BufferTransfer& getNextTransfer() {
            auto& transfer = bufferTransfers[nextTransferIndex];
            Clock clock;
            vkWaitForFences(device,1,&transfer.fence,VK_TRUE,UINT64_MAX);
            auto time = clock.getTime();
            if(time > 0.1) {
                std::cout << "transfer buffer overload: " << (int)(time*1000) << "ms" << std::endl;
            }

            vkResetFences(device,1,&transfer.fence);
            if(transfer.stagingBuffer.buffer != VK_NULL_HANDLE) {
                destroyBuffer(transfer.stagingBuffer);
                transfer.stagingBuffer.buffer = VK_NULL_HANDLE;
            }
            nextTransferIndex++;
            if(nextTransferIndex == TRANSFER_COUNT) {
                nextTransferIndex = 0;
            }
            
            return transfer;
        }

        void copyBuffer(BufferTransfer& transfer, Buffer dstBuffer, VkDeviceSize size) {
            //grab a new command buffer

            beginCommands(transfer.commandBuffer);

            {
            // TracyVkZone(tracyCtx,transfer.commandBuffer,"Copy Buffer");
            // TracyPlotConfig("Buffer Size",tracy::PlotFormatType::Memory,true,true,0);
            // TracyPlot("Buffer Size", (int64_t)size);

            VkBufferCopy copyRegion{};
            copyRegion.srcOffset = 0; // Optional
            copyRegion.dstOffset = 0; // Optional
            copyRegion.size = size;
            vkCmdCopyBuffer(transfer.commandBuffer, transfer.stagingBuffer.buffer, dstBuffer.buffer, 1, &copyRegion);

            VkDependencyInfo dependencyInfo  {};
            dependencyInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
                
            VkMemoryBarrier2 memoryBarrier = {};
            memoryBarrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
            memoryBarrier.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
            memoryBarrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
            memoryBarrier.dstStageMask = VK_PIPELINE_STAGE_2_VERTEX_ATTRIBUTE_INPUT_BIT | VK_PIPELINE_STAGE_2_INDEX_INPUT_BIT | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT;
            memoryBarrier.dstAccessMask = VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_2_INDEX_READ_BIT | VK_ACCESS_2_SHADER_READ_BIT;

            std::array<VkMemoryBarrier2,1> array = {memoryBarrier};

            dependencyInfo.memoryBarrierCount = array.size();
            dependencyInfo.pMemoryBarriers = array.data();

            vkCmdPipelineBarrier2(transfer.commandBuffer,&dependencyInfo);

            //TracyVkCollect(tracyCtx,transfer.commandBuffer);
            }
            
            submitCommands(transfer.commandBuffer,transfer.fence);
        }
        #define SHADOW_IMAGE_COUNT 4

        void createDescriptorSetLayout() {

            VkDescriptorSetLayoutBinding uboLayoutBinding{};
            uboLayoutBinding.binding = 0;
            uboLayoutBinding.descriptorCount = DESCRIPTOR_COUNT;
            uboLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            uboLayoutBinding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT; //where its being used
            uboLayoutBinding.pImmutableSamplers = nullptr; // Optional

            VkDescriptorSetLayoutBinding samplerLayoutBinding{};
            samplerLayoutBinding.binding = 1;
            samplerLayoutBinding.descriptorCount = DESCRIPTOR_COUNT;
            samplerLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            samplerLayoutBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT; //this is gonna be used in the fragment shader
            samplerLayoutBinding.pImmutableSamplers = nullptr; // Optional

            VkDescriptorSetLayoutBinding shadowSamplerLayoutBinding{};
            shadowSamplerLayoutBinding.binding = 2;
            shadowSamplerLayoutBinding.descriptorCount = SHADOW_IMAGE_COUNT;
            shadowSamplerLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            shadowSamplerLayoutBinding.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT; //this is gonna be used in the fragment shader
            shadowSamplerLayoutBinding.pImmutableSamplers = nullptr; // Optional

            VkDescriptorSetLayoutBinding renderTargetLayoutBinding{};
            renderTargetLayoutBinding.binding = 3;
            renderTargetLayoutBinding.descriptorCount = RENDER_TARGET_COUNT;
            renderTargetLayoutBinding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
            renderTargetLayoutBinding.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
            renderTargetLayoutBinding.pImmutableSamplers = nullptr;

            // layoutBindings[1].binding = 1;
            // layoutBindings[1].descriptorCount = 1;
            // layoutBindings[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
            // layoutBindings[1].pImmutableSamplers = nullptr;
            // layoutBindings[1].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

            VkDescriptorSetLayoutBindingFlagsCreateInfo descriptorBindingFlagsCreateInfo{}; //for bindless
            descriptorBindingFlagsCreateInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO;
            std::vector<VkDescriptorBindingFlags> bindingFlags = {
                VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT,
                VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT,
                VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT,
                VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT,
            };
            descriptorBindingFlagsCreateInfo.bindingCount =  static_cast<uint32_t>(bindingFlags.size());
            descriptorBindingFlagsCreateInfo.pBindingFlags = bindingFlags.data();

            std::array<VkDescriptorSetLayoutBinding, 4> bindings = {uboLayoutBinding, samplerLayoutBinding,shadowSamplerLayoutBinding,renderTargetLayoutBinding};
            VkDescriptorSetLayoutCreateInfo layoutInfo{};
            layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
            layoutInfo.bindingCount = static_cast<uint32_t>(bindings.size());
            layoutInfo.pBindings = bindings.data();
            layoutInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
            layoutInfo.pNext = &descriptorBindingFlagsCreateInfo;

            if (vkCreateDescriptorSetLayout(device, &layoutInfo, nullptr, &descriptorSetLayout) != VK_SUCCESS) {
                throw std::runtime_error("failed to create descriptor set layout!");
            }

        }

        void createDescriptorPool() {

            std::array<VkDescriptorPoolSize, 4> poolSizes{};
            poolSizes[0].type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            poolSizes[0].descriptorCount = static_cast<uint32_t>(DESCRIPTOR_COUNT);
            poolSizes[1].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            poolSizes[1].descriptorCount = static_cast<uint32_t>(DESCRIPTOR_COUNT);
            poolSizes[2].type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            poolSizes[2].descriptorCount = static_cast<uint32_t>(SHADOW_IMAGE_COUNT);
            poolSizes[3].type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
            poolSizes[3].descriptorCount = static_cast<uint32_t>(10);

            VkDescriptorPoolCreateInfo poolInfo{};
            poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
            poolInfo.poolSizeCount = static_cast<uint32_t>(poolSizes.size());
            poolInfo.pPoolSizes = poolSizes.data();
            poolInfo.maxSets = static_cast<uint32_t>(2);
            poolInfo.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT; //allows for having huge layouts for bindless

            if (vkCreateDescriptorPool(device, &poolInfo, nullptr, &descriptorPool) != VK_SUCCESS) {
                throw std::runtime_error("failed to create descriptor pool!");
            }

            setObjectName(descriptorPool,VK_OBJECT_TYPE_DESCRIPTOR_POOL,"main_desc_pool");

        }

        void createDescriptorSets() {

            std::vector<VkDescriptorSetLayout> layouts(FRAMES_IN_FLIGHT, descriptorSetLayout); //initialize an array of layouts thats this one layout
            VkDescriptorSetAllocateInfo allocInfo{};
            allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
            allocInfo.descriptorPool = descriptorPool;
            allocInfo.descriptorSetCount = 1;
            allocInfo.pSetLayouts = layouts.data();

            if (vkAllocateDescriptorSets(device, &allocInfo, &descriptorSet) != VK_SUCCESS) {
                throw std::runtime_error("failed to allocate descriptor sets!");
            }
            updateDescriptorSet();
            setObjectName(descriptorSet,VK_OBJECT_TYPE_DESCRIPTOR_SET,"main_desc_set");
        }

        void updateDescriptorSet() {

            std::vector<VkWriteDescriptorSet> descriptorWrites{};

            std::vector<VkDescriptorBufferInfo> bufferInfo = std::vector<VkDescriptorBufferInfo>(uniformBuffers.size());

            for (size_t i = 0; i < uniformBuffers.size(); i++)
            {

                bufferInfo[i] = VkDescriptorBufferInfo{};
                bufferInfo[i].buffer = uniformBuffers[i].buffer;
                bufferInfo[i].offset = 0;
                bufferInfo[i].range = sizeof(SceneDataBufferObject);

                VkWriteDescriptorSet cameraObjectWrite{};
                cameraObjectWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                cameraObjectWrite.dstSet = descriptorSet;
                cameraObjectWrite.dstBinding = 0;
                cameraObjectWrite.dstArrayElement = static_cast<uint32_t>(i);
                cameraObjectWrite.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
                cameraObjectWrite.descriptorCount = 1;
                cameraObjectWrite.pBufferInfo = &bufferInfo[i];

                descriptorWrites.push_back(cameraObjectWrite);

            }

            std::vector<VkDescriptorImageInfo> descriptorImageInfos;
            descriptorImageInfos.resize(textures.size());

            for (size_t i = 0; i < textures.size(); i++)
            {
            
                descriptorImageInfos[i] = VkDescriptorImageInfo{};
                descriptorImageInfos[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                descriptorImageInfos[i].imageView = textures[i].view;
                descriptorImageInfos[i].sampler = textures[i].sampler;

                VkWriteDescriptorSet textureWrite{};
                textureWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                textureWrite.dstSet = descriptorSet;
                textureWrite.dstBinding = 1;
                textureWrite.dstArrayElement = static_cast<uint32_t>(i);
                textureWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                textureWrite.descriptorCount = 1;
                textureWrite.pImageInfo = &descriptorImageInfos[i];

                descriptorWrites.push_back(textureWrite);
            }

            std::vector<VkDescriptorImageInfo> descriptorShadowImageInfos;

            descriptorShadowImageInfos.resize(1);

            // just one shadow
            descriptorShadowImageInfos[0] = VkDescriptorImageInfo{};
            descriptorShadowImageInfos[0].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            descriptorShadowImageInfos[0].imageView = shadowImageView;
            descriptorShadowImageInfos[0].sampler = shadowSampler;

            VkWriteDescriptorSet shadowWrite{};
            shadowWrite.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            shadowWrite.dstSet = descriptorSet;
            shadowWrite.dstBinding = 2;
            shadowWrite.dstArrayElement = 0;
            shadowWrite.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            shadowWrite.descriptorCount = 1;
            shadowWrite.pImageInfo = &descriptorShadowImageInfos[0];

            descriptorWrites.push_back(shadowWrite);

            
            vkUpdateDescriptorSets(device, static_cast<uint32_t>(descriptorWrites.size()), descriptorWrites.data(), 0, nullptr);
        }

        void createUniformBuffers() {
            VkDeviceSize bufferSize = sizeof(SceneDataBufferObject);

            for (size_t i = 0; i < FRAMES_IN_FLIGHT; i++) {
                uniformBuffers[i] = createBuffer(bufferSize, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,0,VMA_ALLOCATION_CREATE_MAPPED_BIT | VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,"uniform" + std::to_string(i));
            }
            // shadow projections
            for (size_t i = 0; i < FRAMES_IN_FLIGHT; i++) {
                uniformBuffers[i+FRAMES_IN_FLIGHT] = createBuffer(bufferSize, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,0,VMA_ALLOCATION_CREATE_MAPPED_BIT | VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,"shadow" + std::to_string(i));
            }
        }

        template<typename T>
        void setObjectName(T object,VkObjectType type,string name) {
            if(enableValidationLayers) {
                VkDebugUtilsObjectNameInfoEXT nameInfo{VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT};
                nameInfo.objectHandle = (uint64_t)object;
                nameInfo.objectType = type;
                nameInfo.pObjectName = name.c_str();
                vkSetDebugUtilsObjectNameEXT(device,&nameInfo);
            }
        }

        Image createImage(string name,uint32_t width, uint32_t height, VkFormat format, VkImageTiling tiling, VkImageUsageFlags usage, VkMemoryPropertyFlags properties) {
            VkImageCreateInfo imageInfo{};
            imageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
            imageInfo.imageType = VK_IMAGE_TYPE_2D;
            imageInfo.extent.width = width;
            imageInfo.extent.height = height;
            imageInfo.extent.depth = 1;
            imageInfo.mipLevels = 1;
            imageInfo.arrayLayers = 1;
            imageInfo.format = format;
            imageInfo.tiling = tiling;
            imageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            imageInfo.usage = usage;
            imageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
            imageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

            Image image;

            if (vkCreateImage(device, &imageInfo, nullptr, &image.image) != VK_SUCCESS) {
                throw std::runtime_error("failed to create image!");
            }
            setObjectName(image.image,VK_OBJECT_TYPE_IMAGE,name);

            VkMemoryRequirements memRequirements;
            vkGetImageMemoryRequirements(device, image.image, &memRequirements);

            VkMemoryAllocateInfo allocInfo{};
            allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
            allocInfo.allocationSize = memRequirements.size;
            allocInfo.memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties);

            if (vkAllocateMemory(device, &allocInfo, nullptr, &image.memory) != VK_SUCCESS) {
                throw std::runtime_error("failed to allocate image memory!");
            }

            vkBindImageMemory(device, image.image, image.memory, 0);

            return image;
        }

        Image createTextureImage(string name,int texWidth, int texHeight, int texChannels,void* pixelData) {

            //image library stuff
            VkDeviceSize imageSize = texWidth * texHeight * 4;

            if (!pixelData) {
                throw std::runtime_error("failed to load texture image!");
            }
            
            // create the staging buffer
            
            Buffer stagingBuffer = createBuffer(imageSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,0,VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT,"texture staging");
            

            if(vmaCopyMemoryToAllocation(allocator,pixelData,stagingBuffer.allocation,0,imageSize) != VK_SUCCESS) {
                throw std::runtime_error("failed to copy image buffer");
            }

            Image image = createImage(name,texWidth, texHeight, VK_FORMAT_R8G8B8A8_SRGB, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
            
            //copy the pixel data into the image
            transitionImageLayoutSingleTimeOld(image, VK_FORMAT_R8G8B8A8_SRGB, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            copyBufferToImage(stagingBuffer.buffer, image, static_cast<uint32_t>(texWidth), static_cast<uint32_t>(texHeight));

            //transition it back into a format(?) usage by the shader
            transitionImageLayoutSingleTimeOld(image, VK_FORMAT_R8G8B8A8_SRGB, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

            destroyBuffer(stagingBuffer);

            return image;
        }

        VkImageView createImageView(Image image, VkFormat format, VkImageAspectFlags aspectFlags) {
            return createImageView(image.image,format,aspectFlags);
        }

        VkImageView createImageView(VkImage image, VkFormat format, VkImageAspectFlags aspectFlags) {
            VkImageViewCreateInfo viewInfo{};
            viewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
            viewInfo.image = image;
            viewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
            viewInfo.format = format;
            viewInfo.subresourceRange.aspectMask = aspectFlags;
            viewInfo.subresourceRange.baseMipLevel = 0;
            viewInfo.subresourceRange.levelCount = 1;
            viewInfo.subresourceRange.baseArrayLayer = 0;
            viewInfo.subresourceRange.layerCount = 1;

            VkImageView imageView;
            if (vkCreateImageView(device, &viewInfo, nullptr, &imageView) != VK_SUCCESS) {
                throw std::runtime_error("failed to create image view!");
            }

            return imageView;
        }

        VkImageView createTextureImageView(Image image) {
            return createImageView(image, VK_FORMAT_R8G8B8A8_SRGB,VK_IMAGE_ASPECT_COLOR_BIT);
        }

        VkSampler createTextureSampler(Image image,VkFilter filter = VK_FILTER_NEAREST,VkSamplerAddressMode samplerAddressMode = VK_SAMPLER_ADDRESS_MODE_REPEAT,VkBorderColor borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK) {
            VkSamplerCreateInfo samplerInfo{};
            samplerInfo.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
            samplerInfo.magFilter = filter;
            samplerInfo.minFilter = filter;
            samplerInfo.addressModeU = samplerAddressMode;
            samplerInfo.addressModeV = samplerAddressMode;
            samplerInfo.addressModeW = samplerAddressMode;
            samplerInfo.anisotropyEnable = VK_TRUE;

            VkPhysicalDeviceProperties properties{};
            vkGetPhysicalDeviceProperties(physicalDevice, &properties);

            samplerInfo.maxAnisotropy = properties.limits.maxSamplerAnisotropy; //we have to query the device for this info 
            samplerInfo.borderColor = borderColor;
            samplerInfo.unnormalizedCoordinates = VK_FALSE; //if true, it would use pixel coordiantes 
            samplerInfo.compareEnable = VK_FALSE;
            samplerInfo.compareOp = VK_COMPARE_OP_ALWAYS;

            samplerInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
            samplerInfo.mipLodBias = 0.0f;
            samplerInfo.minLod = 0.0f;
            samplerInfo.maxLod = 0.0f;

            VkSampler sampler;

            if (vkCreateSampler(device, &samplerInfo, nullptr, &sampler) != VK_SUCCESS) {
                throw std::runtime_error("failed to create texture sampler!");
            }

            return sampler;


        }

        void createBufferTransfers() {
            for(auto& transfer : bufferTransfers) {
                transfer.commandBuffer = createCommandBuffer();
                transfer.fence = createFence(true); //signalled means its ready to go
                transfer.stagingBuffer.buffer = VK_NULL_HANDLE;
            }
        }

        void transitionImageLayoutSingleTimeOld(Image image, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout) {
            VkCommandBuffer commandBuffer = beginSingleTimeCommands();
            transitionImageLayoutOld(commandBuffer,image,format,oldLayout,newLayout);
            submitCommandsWaitAndFree(commandBuffer);
        }

        void transitionImageLayoutOld(VkCommandBuffer commandBuffer,Image image, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout) {
            transitionImageLayoutOld(commandBuffer,image.image,format,oldLayout,newLayout);
        }

        void transitionImageLayoutOld(VkCommandBuffer commandBuffer,VkImage image, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout) {

            VkImageMemoryBarrier barrier{};
            barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
            barrier.oldLayout = oldLayout;
            barrier.newLayout = newLayout;

            barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;

            barrier.image = image;
            barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            barrier.subresourceRange.baseMipLevel = 0;
            barrier.subresourceRange.levelCount = 1;
            barrier.subresourceRange.baseArrayLayer = 0;
            barrier.subresourceRange.layerCount = 1;

            VkPipelineStageFlags sourceStage;
            VkPipelineStageFlags destinationStage;

            if (newLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
                barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;

                if (hasStencilComponent(format)) {
                    barrier.subresourceRange.aspectMask |= VK_IMAGE_ASPECT_STENCIL_BIT;
                }
            } else {
                barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            }

            if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
                barrier.srcAccessMask = 0;
                barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

                sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
                destinationStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
            } else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL && newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
                barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
                barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

                sourceStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
                destinationStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
            } else if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED && newLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
                barrier.srcAccessMask = 0;
                barrier.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

                sourceStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
                destinationStage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
            } else {
                throw std::invalid_argument("unsupported layout transition!");
            }

            vkCmdPipelineBarrier(
                commandBuffer,
                sourceStage, destinationStage,
                0,
                0, nullptr,
                0, nullptr,
                1, &barrier
            );
        }

        void recordImageBarrier(VkCommandBuffer commandBuffer,VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout,VkPipelineStageFlags2 srcStage,VkPipelineStageFlags2 dstStage,VkAccessFlags2 srcAccessMask,VkAccessFlags2 dstAccessMask) {
            VkDependencyInfo dependencyInfo  {};
            dependencyInfo.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
                
            VkImageMemoryBarrier2 memoryBarrier = {};
            memoryBarrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
            memoryBarrier.srcStageMask = srcStage;
            memoryBarrier.srcAccessMask = srcAccessMask;
            memoryBarrier.dstStageMask = dstStage;
            memoryBarrier.dstAccessMask = dstAccessMask;
            memoryBarrier.image = image;
            memoryBarrier.oldLayout = oldLayout;
            memoryBarrier.newLayout = newLayout;
            memoryBarrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            memoryBarrier.subresourceRange.baseMipLevel = 0;
            memoryBarrier.subresourceRange.levelCount = 1;
            memoryBarrier.subresourceRange.baseArrayLayer = 0;
            memoryBarrier.subresourceRange.layerCount = 1;
            memoryBarrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            memoryBarrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;

            std::array<VkImageMemoryBarrier2,1> array = {memoryBarrier};

            dependencyInfo.imageMemoryBarrierCount = array.size();
            dependencyInfo.pImageMemoryBarriers = array.data();
            
            vkCmdPipelineBarrier2(commandBuffer,&dependencyInfo);

        }

        void copyBufferToImage(VkBuffer buffer, Image image, uint32_t width, uint32_t height) {
            VkCommandBuffer commandBuffer = beginSingleTimeCommands();

            VkBufferImageCopy region{};
            region.bufferOffset = 0;
            region.bufferRowLength = 0;
            region.bufferImageHeight = 0;

            region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            region.imageSubresource.mipLevel = 0;
            region.imageSubresource.baseArrayLayer = 0;
            region.imageSubresource.layerCount = 1;

            region.imageOffset = {0, 0, 0};
            region.imageExtent = {
                width,
                height,
                1
            };

            vkCmdCopyBufferToImage(
                commandBuffer,
                buffer,
                image.image,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                1,
                &region
            );

            submitCommandsWaitAndFree(commandBuffer);
        }

        void createDepthResources() {
            VkFormat depthFormat = findDepthFormat();
            depthImage = createImage("depth_image",swapChainExtent.width, swapChainExtent.height, depthFormat, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
            depthImageView = createImageView(depthImage, depthFormat,VK_IMAGE_ASPECT_DEPTH_BIT);

            transitionImageLayoutSingleTimeOld(depthImage, depthFormat, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
            
        }

        void createShadowResources() {

            VkFormat depthFormat = findDepthFormat();
            shadowImage = createImage("shadow_map",shadowMapSize, shadowMapSize, depthFormat, VK_IMAGE_TILING_OPTIMAL, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
            shadowImageView = createImageView(shadowImage, depthFormat,VK_IMAGE_ASPECT_DEPTH_BIT);

            shadowSampler = createTextureSampler(shadowImage,VK_FILTER_NEAREST,VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER,VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE);

            VkAttachmentDescription depthAttachment{};
            depthAttachment.format = findDepthFormat();
            depthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
            depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;


            VkAttachmentReference depthAttachmentRef{};
            depthAttachmentRef.attachment = 0;
            depthAttachmentRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

            VkSubpassDescription subpass{};
            subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
            subpass.colorAttachmentCount = 0;
            subpass.pColorAttachments = 0;
            subpass.pDepthStencilAttachment = &depthAttachmentRef;

            VkSubpassDependency dependency{}; //honestly, i have no idea what this does
            dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
            dependency.dstSubpass = 0;
            dependency.srcStageMask =  VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
            dependency.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
            dependency.dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

            std::array<VkAttachmentDescription, 1> attachments = {depthAttachment};
            VkRenderPassCreateInfo renderPassInfo{};
            renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
            renderPassInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
            renderPassInfo.pAttachments = attachments.data();
            renderPassInfo.subpassCount = 1;
            renderPassInfo.pSubpasses = &subpass;
            renderPassInfo.dependencyCount = 1;
            renderPassInfo.pDependencies = &dependency;


            if (vkCreateRenderPass(device, &renderPassInfo, nullptr, &shadowRenderPass) != VK_SUCCESS) {
                throw std::runtime_error("failed to create shadow render pass!");
            }

            VkFramebufferCreateInfo framebufferInfo{};
            framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
            framebufferInfo.renderPass = shadowRenderPass;
            framebufferInfo.attachmentCount = 1;
            framebufferInfo.pAttachments = &shadowImageView;
            framebufferInfo.width = shadowMapSize;
            framebufferInfo.height = shadowMapSize;
            framebufferInfo.layers = 1;

            if (vkCreateFramebuffer(device, &framebufferInfo, nullptr, &shadowFramebuffer) != VK_SUCCESS) {
                throw std::runtime_error("failed to create framebuffer!");
            }
        }

        void createRenderTargetImages() {


            for (size_t i = 0; i < RENDER_TARGET_COUNT; i++)
            {
                renderTargetImages[i] = createImage("render_target_" + std::to_string(i),swapChainExtent.width,swapChainExtent.height,VK_FORMAT_R32G32B32A32_SFLOAT,VK_IMAGE_TILING_OPTIMAL,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
                renderTargetImageViews[i] = createImageView(renderTargetImages[i].image,VK_FORMAT_R32G32B32A32_SFLOAT,VK_IMAGE_ASPECT_COLOR_BIT);
                renderTargetImageLayouts[i] = VK_IMAGE_LAYOUT_UNDEFINED;
            }

            
            
            
        }

        void cleanupRenderTargetImages() {
            for (size_t i = 0; i < RENDER_TARGET_COUNT; i++)
            {
                destroyImage(renderTargetImages[i]);
                vkDestroyImageView(device,renderTargetImageViews[i],nullptr);
            }
        }

        VkPipeline createManagedComputePipeline(string shaderPath) {
            
            

            // create managed compute pipeline
            auto computeShaderCode = FileHelper::readBinary(shaderPath);

            VkShaderModule computeShaderModule = createShaderModule(computeShaderCode);

            VkPipelineShaderStageCreateInfo computeShaderStageInfo{};
            computeShaderStageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
            computeShaderStageInfo.stage = VK_SHADER_STAGE_COMPUTE_BIT;
            computeShaderStageInfo.module = computeShaderModule;
            computeShaderStageInfo.pName = "main";

            VkComputePipelineCreateInfo pipelineInfo{};
            pipelineInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
            pipelineInfo.layout = pipelineLayout;
            pipelineInfo.stage = computeShaderStageInfo;
            
            VkPipeline pipeline;

            if (vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline) != VK_SUCCESS) {
                throw std::runtime_error("failed to create post-processing pipeline!");
            }

            managedPipelines.push_back(pipeline);

            vkDestroyShaderModule(device,computeShaderModule,nullptr);

            return pipeline;

        }

        void updateRenderTargetDescriptors() {
            std::vector<VkWriteDescriptorSet> descriptorWrites{};
            std::vector<VkDescriptorImageInfo> inputImageInfos;

            inputImageInfos.resize(RENDER_TARGET_COUNT);
            
            for (size_t i = 0; i < RENDER_TARGET_COUNT; i++)
            {
                
                inputImageInfos[i].imageLayout = VK_IMAGE_LAYOUT_GENERAL;
                inputImageInfos[i].imageView = renderTargetImageViews[i];

                VkWriteDescriptorSet textureWriteInput{};
                textureWriteInput.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                textureWriteInput.dstSet = descriptorSet;
                textureWriteInput.dstBinding = 3;
                textureWriteInput.dstArrayElement = i;
                textureWriteInput.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
                textureWriteInput.descriptorCount = 1;
                textureWriteInput.pImageInfo = &inputImageInfos[i];

                descriptorWrites.push_back(textureWriteInput);
            }
        
            
            vkUpdateDescriptorSets(device, static_cast<uint32_t>(descriptorWrites.size()), descriptorWrites.data(), 0, nullptr);
        }

        VkFormat findSupportedFormat(const std::vector<VkFormat>& candidates, VkImageTiling tiling, VkFormatFeatureFlags features) {

            for (VkFormat format : candidates) {
                VkFormatProperties props;
                vkGetPhysicalDeviceFormatProperties(physicalDevice, format, &props);

                if (tiling == VK_IMAGE_TILING_LINEAR && (props.linearTilingFeatures & features) == features) {
                    return format;
                } else if (tiling == VK_IMAGE_TILING_OPTIMAL && (props.optimalTilingFeatures & features) == features) {
                    return format;
                }
            }

            throw std::runtime_error("failed to find supported format!");

        }

        bool hasStencilComponent(VkFormat format) {
            return format == VK_FORMAT_D32_SFLOAT_S8_UINT || format == VK_FORMAT_D24_UNORM_S8_UINT;
        }

        VkFormat findDepthFormat() {
            return findSupportedFormat(
                {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT},
                VK_IMAGE_TILING_OPTIMAL,
                VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT
            );
        }

        VkCommandBuffer createCommandBuffer() {
            VkCommandBufferAllocateInfo allocInfo{};
            allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
            allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
            allocInfo.commandPool = commandPool;
            allocInfo.commandBufferCount = 1;

            VkCommandBuffer commandBuffer;
            vkAllocateCommandBuffers(device, &allocInfo, &commandBuffer);

            return commandBuffer;
        }


        VkCommandBuffer beginSingleTimeCommands() {
            VkCommandBufferAllocateInfo allocInfo{};
            allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
            allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
            allocInfo.commandPool = commandPool;
            allocInfo.commandBufferCount = 1;

            VkCommandBuffer commandBuffer;
            vkAllocateCommandBuffers(device, &allocInfo, &commandBuffer);

            VkCommandBufferBeginInfo beginInfo{};
            beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

            if(vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
                throw std::runtime_error("command buffer begin failed");
            }

            return commandBuffer;
        }

        void beginCommands(VkCommandBuffer commandBuffer) {
            VkCommandBufferBeginInfo beginInfo{};
            beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            if(vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
                throw std::runtime_error("command buffer begin failed");
            }
        }

        void submitCommandsWaitAndFree(VkCommandBuffer commandBuffer) {
            
            submitCommands(commandBuffer);
            vkQueueWaitIdle(transferQueue);

            vkFreeCommandBuffers(device, commandPool, 1, &commandBuffer);
        }

        void submitCommands(VkCommandBuffer commandBuffer,VkFence fence = VK_NULL_HANDLE) {
            vkEndCommandBuffer(commandBuffer);
            
            VkSubmitInfo submitInfo{};
            submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
            submitInfo.commandBufferCount = 1;
            submitInfo.pCommandBuffers = &commandBuffer;

            vkQueueSubmit(graphicsQueue, 1, &submitInfo, fence);
        }

        // from vulkan-tutorial
        static VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(
            VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
            VkDebugUtilsMessageTypeFlagsEXT messageType,
            const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
            void* pUserData) {

            std::cerr << "validation layer: " << pCallbackData->pMessage << std::endl;

            return VK_FALSE;
        }


        void initImgui() {
            //1: create descriptor pool for IMGUI
            // the size of the pool is very oversize, but it's copied from imgui demo itself.
            VkDescriptorPoolSize pool_sizes[] =
            {
                { VK_DESCRIPTOR_TYPE_SAMPLER, 1000 },
                { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1000 },
                { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1000 },
                { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1000 },
                { VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 1000 },
                { VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, 1000 },
                { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1000 },
                { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1000 },
                { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1000 },
                { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1000 },
                { VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1000 }
            };

            VkDescriptorPoolCreateInfo pool_info = {};
            pool_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
            pool_info.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
            pool_info.maxSets = 1000;
            pool_info.poolSizeCount = std::size(pool_sizes);
            pool_info.pPoolSizes = pool_sizes;

            if(vkCreateDescriptorPool(device, &pool_info, nullptr, &imguiPool) != VK_SUCCESS) {
                throw std::runtime_error("Failed to create descriptor pool for imgui");
            }

            setObjectName(imguiPool,VK_OBJECT_TYPE_DESCRIPTOR_POOL,"imgui_desc_pool");


            // 2: initialize imgui library

            //this initializes the core structures of imgui
            ImGui::CreateContext();

            //this initializes imgui for the window
            window->initImguiForVulkan();

            //this initializes imgui for Vulkan
            ImGui_ImplVulkan_InitInfo init_info = {};
            init_info.ApiVersion = apiVersion; //standardize this
            init_info.Instance = vkInstance;
            init_info.PhysicalDevice = physicalDevice;
            init_info.Device = device;
            init_info.Queue = graphicsQueue;
            init_info.DescriptorPool = imguiPool;
            init_info.RenderPass = renderPass;
            init_info.Subpass = 0;
            init_info.MinImageCount = 3;
            init_info.ImageCount = 3;
            init_info.MSAASamples = VK_SAMPLE_COUNT_1_BIT;

            ImGui_ImplVulkan_Init(&init_info);

            //execute a gpu command to upload imgui font textures
            // auto cmd = beginSingleTimeCommands();

            // ImGui_ImplVulkan_CreateFontsTexture(cmd);
            
            // submitCommandsWaitAndFree(cmd);

            // //clear font textures from cpu data
            // ImGui_ImplVulkan_DestroyFontUploadObjects();


        }

        
        

};