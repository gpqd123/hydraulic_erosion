
#include "vk_engine.h"

#include "vk_images.h"
#include "vk_descriptors.h"

#include <SDL.h>
#include <SDL_vulkan.h>

#include <vk_initializers.h>
#include <vk_types.h>

#include "VkBootstrap.h"

#include "imgui_impl_sdl2.h"
#include "imgui_impl_vulkan.h"

#include <glm/gtx/transform.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <stdexcept>

#define VMA_IMPLEMENTATION
#include "vk_mem_alloc.h"

#if defined(NDEBUG)
constexpr bool bUseValidationLayers = false;
#else
constexpr bool bUseValidationLayers = true;
#endif

namespace {

std::filesystem::path executableResourcePath(const std::filesystem::path& relativePath)
{
    std::filesystem::path executableDirectory;
    if (char* basePath = SDL_GetBasePath()) {
        executableDirectory = basePath;
        SDL_free(basePath);
    } else {
        executableDirectory = std::filesystem::current_path();
    }

    const std::array candidates {
        executableDirectory / relativePath,
        std::filesystem::current_path() / relativePath,
        std::filesystem::current_path() / ".." / ".." / relativePath,
    };
    for (const auto& candidate : candidates) {
        if (std::filesystem::exists(candidate)) return std::filesystem::weakly_canonical(candidate);
    }
    return executableDirectory / relativePath;
}

}

void VulkanEngine::init()
{
    if (SDL_Init(SDL_INIT_VIDEO) != 0) throw std::runtime_error(SDL_GetError());

    SDL_WindowFlags window_flags = (SDL_WindowFlags)(SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE);

    window = SDL_CreateWindow("Hydraulic Erosion Simulator", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, windowExtent.width,
        windowExtent.height, window_flags);
    if (!window) throw std::runtime_error(SDL_GetError());

    initVulkan();

    initSwapchain();

    initCommands();

    initSyncStructures();

    initDescriptors();

    initPipelines();

    initTerrain();

    initImGui();


    initialized = true;

    mainCamera.velocity = glm::vec3(0.f);
    mainCamera.orbitTarget = glm::vec3(0.f, 7.f, 0.f);
    mainCamera.orbitDistance = 92.f;
    mainCamera.pitch = 0.30f;
    mainCamera.yaw = 3.14f;
    mainCamera.setOrbitEnabled(true);
    mainCamera.update();
    mainCamera.setOrbitEnabled(false);
}

void VulkanEngine::cleanup()
{
    if (device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(device);

        for (AllocatedBuffer& buffer : terrainVertexBuffers) {
            if (buffer.buffer != VK_NULL_HANDLE) destroyBuffer(buffer);
            buffer = {};
        }
        for (AllocatedBuffer& buffer : waterParticleVertexBuffers) {
            if (buffer.buffer != VK_NULL_HANDLE) destroyBuffer(buffer);
            buffer = {};
        }
        if (terrainMesh.indexBuffer.buffer != VK_NULL_HANDLE) {
            destroyBuffer(terrainMesh.indexBuffer);
            terrainMesh = {};
        }
        if (waterParticleMesh.indexBuffer.buffer != VK_NULL_HANDLE) {
            destroyBuffer(waterParticleMesh.indexBuffer);
            waterParticleMesh = {};
        }
        for (auto& frame : frames) {
            frame.deletionQueue.flush();
        }

        mainDeletionQueue.flush();

        if (swapchain != VK_NULL_HANDLE) destroySwapchain();

        if (allocator != VK_NULL_HANDLE) {
            vmaDestroyAllocator(allocator);
            allocator = VK_NULL_HANDLE;
        }

        vkDestroyDevice(device, nullptr);
        device = VK_NULL_HANDLE;
    }

    if (instance != VK_NULL_HANDLE) {
        if (surface != VK_NULL_HANDLE) vkDestroySurfaceKHR(instance, surface, nullptr);
        if (debugMessenger != VK_NULL_HANDLE) vkb::destroy_debug_utils_messenger(instance, debugMessenger);
        vkDestroyInstance(instance, nullptr);
        instance = VK_NULL_HANDLE;
    }

    if (window) {
        SDL_DestroyWindow(window);
        window = nullptr;
    }
    SDL_Quit();
    initialized = false;
}

void VulkanEngine::initBackgroundPipeline()
{
	VkPipelineLayoutCreateInfo computeLayout{};
	computeLayout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
	computeLayout.pNext = nullptr;
	computeLayout.pSetLayouts = &drawImageDescriptorLayout;
	computeLayout.setLayoutCount = 1;

	VkPushConstantRange pushConstant{};
	pushConstant.offset = 0;
	pushConstant.size = sizeof(BackgroundPushConstants);
	pushConstant.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;

	computeLayout.pPushConstantRanges = &pushConstant;
	computeLayout.pushConstantRangeCount = 1;

	VK_CHECK(vkCreatePipelineLayout(device, &computeLayout, nullptr, &backgroundPipelineLayout));

	VkShaderModule shader{VK_NULL_HANDLE};
	try {
		const std::filesystem::path shaderPath = executableResourcePath("shaders/background.comp.spv");
		if (!vkutil::load_shader_module(shaderPath.string().c_str(), device, &shader))
			throw std::runtime_error("Failed to load background.comp.spv");

		VkPipelineShaderStageCreateInfo stageinfo{};
		stageinfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		stageinfo.pNext = nullptr;
		stageinfo.stage = VK_SHADER_STAGE_COMPUTE_BIT;
		stageinfo.module = shader;
		stageinfo.pName = "main";

		VkComputePipelineCreateInfo computePipelineCreateInfo{};
		computePipelineCreateInfo.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
		computePipelineCreateInfo.pNext = nullptr;
		computePipelineCreateInfo.layout = backgroundPipelineLayout;
		computePipelineCreateInfo.stage = stageinfo;

		VK_CHECK(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1,
			&computePipelineCreateInfo, nullptr, &backgroundPipeline));
		vkDestroyShaderModule(device, shader, nullptr);
		shader = VK_NULL_HANDLE;
		mainDeletionQueue.push([&]() {
			vkDestroyPipeline(device, backgroundPipeline, nullptr);
			vkDestroyPipelineLayout(device, backgroundPipelineLayout, nullptr);
			});
	} catch (...) {
		if (shader != VK_NULL_HANDLE) vkDestroyShaderModule(device, shader, nullptr);
		if (backgroundPipeline != VK_NULL_HANDLE)
			vkDestroyPipeline(device, backgroundPipeline, nullptr);
		if (backgroundPipelineLayout != VK_NULL_HANDLE)
			vkDestroyPipelineLayout(device, backgroundPipelineLayout, nullptr);
		backgroundPipeline = VK_NULL_HANDLE;
		backgroundPipelineLayout = VK_NULL_HANDLE;
		throw;
	}
}


void VulkanEngine::drawMain(VkCommandBuffer cmd)
{
	vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, backgroundPipeline);


	vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, backgroundPipelineLayout, 0, 1, &drawImageDescriptor, 0, nullptr);

	vkCmdPushConstants(cmd, backgroundPipelineLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0,
		sizeof(BackgroundPushConstants), &backgroundConstants);

	vkCmdDispatch(cmd, std::ceil(drawExtent.width / 16.0), std::ceil(drawExtent.height / 16.0), 1);

	VkImageMemoryBarrier2 backgroundBarrier {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
	backgroundBarrier.srcStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
	backgroundBarrier.srcAccessMask = VK_ACCESS_2_SHADER_WRITE_BIT;
	backgroundBarrier.dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
	backgroundBarrier.dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
	backgroundBarrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
	backgroundBarrier.newLayout = VK_IMAGE_LAYOUT_GENERAL;
	backgroundBarrier.image = drawImage.image;
	backgroundBarrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
	backgroundBarrier.subresourceRange.baseMipLevel = 0;
	backgroundBarrier.subresourceRange.levelCount = 1;
	backgroundBarrier.subresourceRange.baseArrayLayer = 0;
	backgroundBarrier.subresourceRange.layerCount = 1;
	VkDependencyInfo backgroundDependency {.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
	backgroundDependency.imageMemoryBarrierCount = 1;
	backgroundDependency.pImageMemoryBarriers = &backgroundBarrier;
	vkCmdPipelineBarrier2(cmd, &backgroundDependency);

	VkRenderingAttachmentInfo colorAttachment = vkinit::attachment_info(drawImage.imageView, nullptr, VK_IMAGE_LAYOUT_GENERAL);
	VkRenderingAttachmentInfo depthAttachment = vkinit::depth_attachment_info(depthImage.imageView, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);

	VkRenderingInfo renderInfo = vkinit::rendering_info(drawExtent, &colorAttachment, &depthAttachment);

	vkCmdBeginRendering(cmd, &renderInfo);
	auto start = std::chrono::steady_clock::now();
	drawGeometry(cmd);

	auto end = std::chrono::steady_clock::now();
	auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

	stats.commandRecordingTimeMs = elapsed.count() / 1000.f;

	vkCmdEndRendering(cmd);
}

void VulkanEngine::drawImGui(VkCommandBuffer cmd, VkImageView targetImageView)
{
	VkRenderingAttachmentInfo colorAttachment = vkinit::attachment_info(targetImageView, nullptr, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
	VkRenderingInfo renderInfo = vkinit::rendering_info(swapchainExtent, &colorAttachment, nullptr);

	vkCmdBeginRendering(cmd, &renderInfo);

	ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmd);

	vkCmdEndRendering(cmd);
}

void VulkanEngine::draw(float simulationDeltaSeconds)
{

	VK_CHECK(vkWaitForFences(device, 1, &currentFrame().renderFence, true, 1000000000));

	currentFrame().deletionQueue.flush();
    currentFrame().descriptors.clear_pools(device);

	uint32_t swapchainImageIndex;

	VkResult e = vkAcquireNextImageKHR(device, swapchain, 1000000000, currentFrame().swapchainSemaphore, nullptr, &swapchainImageIndex);
	if (e == VK_ERROR_OUT_OF_DATE_KHR) {
        resizeRequested = true;
		return ;
	}
	if (e != VK_SUCCESS && e != VK_SUBOPTIMAL_KHR) VK_CHECK(e);
	if (e == VK_SUBOPTIMAL_KHR) resizeRequested = true;

	updateScene(simulationDeltaSeconds);
	drawExtent.height = std::min(swapchainExtent.height, drawImage.imageExtent.height) * 1.f;
	drawExtent.width = std::min(swapchainExtent.width, drawImage.imageExtent.width) *  1.f;

	VK_CHECK(vkResetFences(device, 1, &currentFrame().renderFence));


	VK_CHECK(vkResetCommandBuffer(currentFrame().commandBuffer, 0));


	VkCommandBuffer cmd = currentFrame().commandBuffer;


	VkCommandBufferBeginInfo cmdBeginInfo = vkinit::command_buffer_begin_info(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);

	VK_CHECK(vkBeginCommandBuffer(cmd, &cmdBeginInfo));



	vkutil::transition_image(cmd, drawImage.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);
    vkutil::transition_image(cmd, depthImage.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);

	drawMain(cmd);


	vkutil::transition_image(cmd, drawImage.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
	vkutil::transition_image(cmd, swapchainImages[swapchainImageIndex], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

	vkutil::copy_image_to_image(cmd, drawImage.image, swapchainImages[swapchainImageIndex], drawExtent,swapchainExtent);


	vkutil::transition_image(cmd, swapchainImages[swapchainImageIndex], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);


	drawImGui(cmd, swapchainImageViews[swapchainImageIndex]);


	vkutil::transition_image(cmd, swapchainImages[swapchainImageIndex], VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);


	VK_CHECK(vkEndCommandBuffer(cmd));





	VkCommandBufferSubmitInfo cmdinfo = vkinit::command_buffer_submit_info(cmd);

	VkSemaphoreSubmitInfo waitInfo = vkinit::semaphore_submit_info(
		VK_PIPELINE_STAGE_2_TRANSFER_BIT | VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
		currentFrame().swapchainSemaphore);
	if (swapchainImageIndex >= renderFinishedSemaphores.size())
		throw std::runtime_error("Acquired swapchain image has no presentation semaphore");
	VkSemaphore renderFinishedSemaphore = renderFinishedSemaphores[swapchainImageIndex];
	VkSemaphoreSubmitInfo signalInfo = vkinit::semaphore_submit_info(
		VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, renderFinishedSemaphore);

	VkSubmitInfo2 submit = vkinit::submit_info(&cmdinfo, &signalInfo, &waitInfo);



	VK_CHECK(vkQueueSubmit2(graphicsQueue, 1, &submit, currentFrame().renderFence));





	VkPresentInfoKHR presentInfo = vkinit::present_info();

	presentInfo.pSwapchains = &swapchain;
	presentInfo.swapchainCount = 1;

	presentInfo.pWaitSemaphores = &renderFinishedSemaphore;
	presentInfo.waitSemaphoreCount = 1;

	presentInfo.pImageIndices = &swapchainImageIndex;

	VkResult presentResult = vkQueuePresentKHR(graphicsQueue, &presentInfo);
	if (presentResult == VK_ERROR_OUT_OF_DATE_KHR || presentResult == VK_SUBOPTIMAL_KHR) {
        resizeRequested = true;
	} else if (presentResult != VK_SUCCESS) VK_CHECK(presentResult);

	frameNumber++;
}

void VulkanEngine::drawGeometry(VkCommandBuffer cmd)
{
    AllocatedBuffer gpuSceneDataBuffer = createBuffer(sizeof(GPUSceneData),
        VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, VMA_MEMORY_USAGE_CPU_TO_GPU);
    currentFrame().deletionQueue.push([=,this](){
        destroyBuffer(gpuSceneDataBuffer);
    });

    auto* sceneUniformData = static_cast<GPUSceneData*>(gpuSceneDataBuffer.info.pMappedData);
    *sceneUniformData = sceneData;

    VkDescriptorSet globalDescriptor = currentFrame().descriptors.allocate(device, sceneDescriptorLayout);

	DescriptorWriter writer;
	writer.write_buffer(0, gpuSceneDataBuffer.buffer, sizeof(GPUSceneData), 0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
	writer.update_set(device, globalDescriptor);

    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, simulationPipeline.pipeline);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, simulationPipeline.layout,
        0, 1, &globalDescriptor, 0, nullptr);

    VkViewport viewport {0.0f, 0.0f, static_cast<float>(drawExtent.width),
        static_cast<float>(drawExtent.height), 0.0f, 1.0f};
    vkCmdSetViewport(cmd, 0, 1, &viewport);
    VkRect2D scissor {{0, 0}, drawExtent};
    vkCmdSetScissor(cmd, 0, 1, &scissor);

    stats.drawCallCount = 0;
    stats.triangleCount = 0;
    VkBuffer lastIndexBuffer = VK_NULL_HANDLE;
    for (const RenderObject& object : drawCommands) {
        const RenderObject& r = object;
        if (r.indexBuffer != lastIndexBuffer) {
            lastIndexBuffer = r.indexBuffer;
            vkCmdBindIndexBuffer(cmd, r.indexBuffer, 0, VK_INDEX_TYPE_UINT32);
        }
        GPUDrawPushConstants pushConstants {r.transform, r.vertexBufferAddress};
        vkCmdPushConstants(cmd, simulationPipeline.layout, VK_SHADER_STAGE_VERTEX_BIT,
            0, sizeof(GPUDrawPushConstants), &pushConstants);

        stats.drawCallCount++;
        stats.triangleCount += r.indexCount / 3;
        vkCmdDrawIndexed(cmd, r.indexCount, 1, r.firstIndex, 0, 0);
    }
    drawCommands.clear();
}

void VulkanEngine::run()
{
    SDL_Event e;
    bool bQuit = false;
    auto previousFrameStart = std::chrono::steady_clock::now();
    uint64_t smokeFrameLimit = 0;
    if (const char* value = std::getenv("HYDRAULIC_EROSION_SMOKE_FRAMES")) {
        char* end = nullptr;
        const unsigned long long parsed = std::strtoull(value, &end, 10);
        if (end != value && *end == '\0') smokeFrameLimit = parsed;
    }


    while (!bQuit) {
        const auto start = std::chrono::steady_clock::now();
        const float simulationDeltaSeconds = std::chrono::duration<float>(start - previousFrameStart).count();
        previousFrameStart = start;


        while (SDL_PollEvent(&e) != 0) {

            if (e.type == SDL_QUIT)
                bQuit = true;

            if (e.type == SDL_WINDOWEVENT) {

				if (e.window.event == SDL_WINDOWEVENT_RESIZED) {
                    resizeRequested = true;
				}
				if (e.window.event == SDL_WINDOWEVENT_MINIMIZED) {
					freezeRendering = true;
				}
				if (e.window.event == SDL_WINDOWEVENT_RESTORED) {
					freezeRendering = false;
				}
            }

			if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_RIGHT) {
				cameraCaptured = !cameraCaptured;
				mainCamera.setOrbitEnabled(cameraCaptured);
				SDL_SetRelativeMouseMode(cameraCaptured ? SDL_TRUE : SDL_FALSE);
				SDL_ShowCursor(cameraCaptured ? SDL_DISABLE : SDL_ENABLE);
			}
			if (cameraCaptured) {
				mainCamera.processSDLEvent(e);

				if (e.type != SDL_MOUSEMOTION && e.type != SDL_MOUSEWHEEL)
					ImGui_ImplSDL2_ProcessEvent(&e);
			} else {
				ImGui_ImplSDL2_ProcessEvent(&e);
			}
        }

        if (freezeRendering) {
            SDL_Delay(16);
            continue;
        }

		if (resizeRequested) {
			resizeSwapchain();
		}


        ImGui_ImplVulkan_NewFrame();
        ImGui_ImplSDL2_NewFrame();

        ImGui::NewFrame();

        ImGui::Begin("Stats");

		ImGui::Text("Frame time %.2f ms", stats.frameTimeMs);
		ImGui::Text("Simulation CPU time %.3f ms", stats.simulationTimeMs);
		ImGui::Text("Command recording time %.3f ms", stats.commandRecordingTimeMs);
		ImGui::Text("Triangles %i", stats.triangleCount);
		ImGui::Text("Draw calls %i", stats.drawCallCount);
		if (realtimeErosion) {
			drawSimulationUi();
		}
		ImGui::Separator();
		ImGui::TextUnformatted(cameraCaptured
			? "Camera: orbit (RMB to release, wheel to zoom)"
			: "UI: pointer active (RMB for orbit camera)");
        ImGui::End();

		ImGui::Render();
        draw(simulationDeltaSeconds);

        const auto end = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

        stats.frameTimeMs = elapsed.count() / 1000.f;
        if (smokeFrameLimit > 0 && static_cast<uint64_t>(frameNumber) >= smokeFrameLimit)
            bQuit = true;
    }
}

void VulkanEngine::drawSimulationUi()
{
	const auto& drops = realtimeErosion->droplets();
	const double massError = terrain.totalHeight() + realtimeErosion->carriedSediment()
		+ realtimeErosion->totalOutflow() - initialTerrainMass;
	ImGui::Text("active drops %zu/%u", drops.size(), realtimeErosion->maxDroplets());
	ImGui::Text("eroded %.3f  deposited %.3f  mass error %.5f",
		realtimeErosion->totalEroded(), realtimeErosion->totalDeposited(), massError);
	ImGui::Text("solver: serial CPU droplet reference");
	ImGui::Text("terrain: %s", terrainSource.c_str());
	ImGui::Text("seed: %u", simulationSeed);

	if (ImGui::CollapsingHeader("Documented visual presets")) {
		auto applyPreset = [&](ErosionParameters parameters, float spawnRate, int particleLimit) {
			erosionParameters = parameters;
			waterSpawnRate = spawnRate;
			waterParticleLimit = std::clamp(particleLimit, 1, static_cast<int>(maxWaterParticles));
			realtimeErosion->setErosionParameters(erosionParameters);
			realtimeErosion->setSpawnRate(waterSpawnRate);
			realtimeErosion->setMaxDroplets(static_cast<uint32_t>(waterParticleLimit));
		};
		if (ImGui::Button("Gentle"))
			applyPreset({3.0f, 0.20f, 0.15f, 0.020f, 1.25f}, 10.0f, 128);
		ImGui::SameLine();
		if (ImGui::Button("Balanced"))
			applyPreset({6.0f, 0.55f, 0.08f, 0.010f, 0.75f}, 20.0f, 256);
		ImGui::SameLine();
		if (ImGui::Button("Aggressive"))
			applyPreset({10.0f, 0.75f, 0.05f, 0.008f, 1.75f}, 80.0f, 512);
		ImGui::TextWrapped("Presets are illustrative authoring controls, not calibrated physical materials.");
	}

	if (ImGui::CollapsingHeader("Simulation speed", ImGuiTreeNodeFlags_DefaultOpen)) {
		ImGui::Text("Current physics speed: %.2fx", simulationTimeScale);
		ImGui::SliderFloat("Time multiplier", &simulationTimeScale, 0.25f, 8.0f, "%.2fx");
		if (ImGui::Button("1x")) simulationTimeScale = 1.0f;
		ImGui::SameLine();
		if (ImGui::Button("2x")) simulationTimeScale = 2.0f;
		ImGui::SameLine();
		if (ImGui::Button("4x")) simulationTimeScale = 4.0f;
		ImGui::SameLine();
		if (ImGui::Button("8x")) simulationTimeScale = 8.0f;
		ImGui::SameLine();
		if (ImGui::Button(simulationPaused ? "Resume" : "Pause"))
			simulationPaused = !simulationPaused;
	}

	if (ImGui::CollapsingHeader("Rain", ImGuiTreeNodeFlags_DefaultOpen)) {
		if (ImGui::SliderFloat("Drops per second", &waterSpawnRate, 0.0f, 200.0f, "%.1f"))
			realtimeErosion->setSpawnRate(waterSpawnRate);
		if (ImGui::SliderInt("Maximum active drops", &waterParticleLimit, 1, static_cast<int>(maxWaterParticles)))
			realtimeErosion->setMaxDroplets(static_cast<uint32_t>(waterParticleLimit));
		ImGui::InputScalar("Random seed", ImGuiDataType_U32, &simulationSeed);
		if (ImGui::Button("Reset reproducibly")) {
			terrain = initialTerrain;
			realtimeErosion = std::make_unique<RealtimeErosionSimulator>(
				erosionParameters, maxWaterParticles, waterSpawnRate, simulationSeed);
			realtimeErosion->setMaxDroplets(static_cast<uint32_t>(waterParticleLimit));
			markDynamicBuffersDirty();
		}
	}

	bool erosionChanged = false;
	if (ImGui::CollapsingHeader("Erosion physics")) {
		erosionChanged |= ImGui::SliderFloat("Sediment capacity", &erosionParameters.capacityFactor, 0.1f, 12.0f);
		erosionChanged |= ImGui::SliderFloat("Erosion rate", &erosionParameters.erosionRate, 0.0f, 1.0f);
		erosionChanged |= ImGui::SliderFloat("Deposition rate", &erosionParameters.depositionRate, 0.0f, 1.0f);
		erosionChanged |= ImGui::SliderFloat("Evaporation rate", &erosionParameters.evaporationRate, 0.0f, 0.1f, "%.4f");
		erosionChanged |= ImGui::SliderFloat("Erosion radius", &erosionParameters.erosionRadius, 0.5f, 4.0f);
	}
	if (erosionChanged) realtimeErosion->setErosionParameters(erosionParameters);

}

void VulkanEngine::updateScene(float simulationDeltaSeconds)
{
	drawCommands.clear();
	mainCamera.update();
	const auto simulationStart = std::chrono::steady_clock::now();
	updateRealtimeErosion(simulationDeltaSeconds);
	const auto simulationEnd = std::chrono::steady_clock::now();
	stats.simulationTimeMs = std::chrono::duration<float, std::milli>(simulationEnd - simulationStart).count();

	glm::mat4 view = mainCamera.getViewMatrix();

	glm::mat4 projection = glm::perspective(glm::radians(70.f), (float)windowExtent.width / (float)windowExtent.height, 10000.f, 0.1f);
	projection[1][1] *= -1;
	sceneData.viewproj = projection * view;

	const size_t frameIndex = static_cast<size_t>(frameNumber % FrameOverlap);
	auto queueMesh = [&](const GPUMeshBuffers& mesh, VkDeviceAddress vertexAddress, uint32_t indexCount) {
		if (indexCount == 0) return;
		drawCommands.push_back(RenderObject {
			.indexCount = indexCount,
			.firstIndex = 0,
			.indexBuffer = mesh.indexBuffer.buffer,
			.transform = glm::mat4(1.0f),
			.vertexBufferAddress = vertexAddress,
		});
	};
	queueMesh(terrainMesh, terrainVertexAddresses[frameIndex], terrainIndexCount);
	queueMesh(waterParticleMesh, waterParticleVertexAddresses[frameIndex], waterParticleIndexCount);
}

AllocatedBuffer VulkanEngine::createBuffer(size_t allocSize, VkBufferUsageFlags usage, VmaMemoryUsage memoryUsage)
{

    VkBufferCreateInfo bufferInfo = {};
    bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bufferInfo.pNext = nullptr;
    bufferInfo.size = allocSize;

    bufferInfo.usage = usage;

    VmaAllocationCreateInfo vmaallocInfo = {};
    vmaallocInfo.usage = memoryUsage;
    vmaallocInfo.flags = VMA_ALLOCATION_CREATE_MAPPED_BIT;
    AllocatedBuffer newBuffer;


    VK_CHECK(vmaCreateBuffer(allocator, &bufferInfo, &vmaallocInfo, &newBuffer.buffer, &newBuffer.allocation,
        &newBuffer.info));

    return newBuffer;
}

AllocatedImage VulkanEngine::createImage(VkExtent3D size, VkFormat format, VkImageUsageFlags usage, bool mipmapped)
{
    AllocatedImage newImage;
    newImage.imageFormat = format;
    newImage.imageExtent = size;

    VkImageCreateInfo img_info = vkinit::image_create_info(format, usage, size);
    if (mipmapped) {
		img_info.mipLevels = static_cast<uint32_t>(std::floor(std::log2(std::max(size.width, size.height)))) + 1;
    }


    VmaAllocationCreateInfo allocinfo = {};
    allocinfo.usage = VMA_MEMORY_USAGE_GPU_ONLY;
    allocinfo.requiredFlags = VkMemoryPropertyFlags(VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);


    VK_CHECK(vmaCreateImage(allocator, &img_info, &allocinfo, &newImage.image, &newImage.allocation, nullptr));



    VkImageAspectFlags aspectFlag = VK_IMAGE_ASPECT_COLOR_BIT;
    if (format == VK_FORMAT_D32_SFLOAT) {
        aspectFlag = VK_IMAGE_ASPECT_DEPTH_BIT;
    }


    VkImageViewCreateInfo view_info = vkinit::imageview_create_info(format, newImage.image, aspectFlag);
    view_info.subresourceRange.levelCount = img_info.mipLevels;

    VK_CHECK(vkCreateImageView(device, &view_info, nullptr, &newImage.imageView));

    return newImage;
}

GPUMeshBuffers VulkanEngine::uploadMesh(std::span<uint32_t> indices, std::span<Vertex> vertices)
{
    const size_t vertexBufferSize = vertices.size() * sizeof(Vertex);
    const size_t indexBufferSize = indices.size() * sizeof(uint32_t);

    GPUMeshBuffers newSurface;

    newSurface.vertexBuffer = createBuffer(vertexBufferSize, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
        VMA_MEMORY_USAGE_GPU_ONLY);


    VkBufferDeviceAddressInfo deviceAdressInfo{.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,.buffer = newSurface.vertexBuffer.buffer};
    newSurface.vertexBufferAddress = vkGetBufferDeviceAddress(device, &deviceAdressInfo);

    newSurface.indexBuffer = createBuffer(indexBufferSize, VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VMA_MEMORY_USAGE_GPU_ONLY);

    AllocatedBuffer staging = createBuffer(vertexBufferSize + indexBufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VMA_MEMORY_USAGE_CPU_ONLY);

    void* data = staging.info.pMappedData;


    memcpy(data, vertices.data(), vertexBufferSize);

    memcpy((char*)data + vertexBufferSize, indices.data(), indexBufferSize);

    immediateSubmit([&](VkCommandBuffer cmd) {
        VkBufferCopy vertexCopy { 0 };
        vertexCopy.dstOffset = 0;
        vertexCopy.srcOffset = 0;
        vertexCopy.size = vertexBufferSize;

        vkCmdCopyBuffer(cmd, staging.buffer, newSurface.vertexBuffer.buffer, 1, &vertexCopy);

        VkBufferCopy indexCopy { 0 };
        indexCopy.dstOffset = 0;
        indexCopy.srcOffset = vertexBufferSize;
        indexCopy.size = indexBufferSize;

        vkCmdCopyBuffer(cmd, staging.buffer, newSurface.indexBuffer.buffer, 1, &indexCopy);
    });

    destroyBuffer(staging);

    return newSurface;
}

FrameData& VulkanEngine::currentFrame()
{
    return frames[frameNumber % FrameOverlap];
}

void VulkanEngine::immediateSubmit(std::function<void(VkCommandBuffer cmd)>&& function)
{
    VK_CHECK(vkResetFences(device, 1, &immediateFence));
    VK_CHECK(vkResetCommandBuffer(immediateCommandBuffer, 0));

    VkCommandBuffer cmd = immediateCommandBuffer;


    VkCommandBufferBeginInfo cmdBeginInfo = vkinit::command_buffer_begin_info(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);

    VK_CHECK(vkBeginCommandBuffer(cmd, &cmdBeginInfo));

    function(cmd);

    VK_CHECK(vkEndCommandBuffer(cmd));

    VkCommandBufferSubmitInfo cmdinfo = vkinit::command_buffer_submit_info(cmd);
    VkSubmitInfo2 submit = vkinit::submit_info(&cmdinfo, nullptr, nullptr);



    VK_CHECK(vkQueueSubmit2(graphicsQueue, 1, &submit, immediateFence));

    VK_CHECK(vkWaitForFences(device, 1, &immediateFence, true, 9999999999));
}

void VulkanEngine::destroyImage(const AllocatedImage& img)
{
    vkDestroyImageView(device, img.imageView, nullptr);
    vmaDestroyImage(allocator, img.image, img.allocation);
}

void VulkanEngine::destroyBuffer(const AllocatedBuffer& buffer)
{
    vmaDestroyBuffer(allocator, buffer.buffer, buffer.allocation);
}

void VulkanEngine::initVulkan()
{
    vkb::InstanceBuilder builder;


    auto inst_ret = builder.set_app_name("Hydraulic Erosion Simulator")
                        .request_validation_layers(bUseValidationLayers)
                        .use_default_debug_messenger()
                        .require_api_version(1, 3, 0)
                        .build();

    if (!inst_ret) throw std::runtime_error(std::string("Vulkan instance creation failed: ") + inst_ret.error().message());
    vkb::Instance vkb_inst = inst_ret.value();


    instance = vkb_inst.instance;
    debugMessenger = vkb_inst.debug_messenger;

    if (SDL_Vulkan_CreateSurface(window, instance, &surface) != SDL_TRUE)
        throw std::runtime_error("Vulkan surface creation failed: " + std::string(SDL_GetError()));

    VkPhysicalDeviceVulkan13Features features13 {};
	features13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
	features13.dynamicRendering = true;
	features13.synchronization2 = true;

   VkPhysicalDeviceVulkan12Features features12 {};
   features12.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;
   features12.bufferDeviceAddress = true;

    vkb::PhysicalDeviceSelector selector { vkb_inst };
    auto physicalDeviceResult = selector.set_minimum_version(1, 3)
        .set_required_features_13(features13)
        .set_required_features_12(features12)
        .set_surface(surface)
        .select();
    if (!physicalDeviceResult)
        throw std::runtime_error(std::string("No suitable Vulkan 1.3 device: ") + physicalDeviceResult.error().message());
    vkb::PhysicalDevice selectedDevice = physicalDeviceResult.value();

    vkb::DeviceBuilder deviceBuilder { selectedDevice };

    auto deviceResult = deviceBuilder.build();
    if (!deviceResult) throw std::runtime_error(std::string("Vulkan device creation failed: ") + deviceResult.error().message());
    vkb::Device vkbDevice = deviceResult.value();


    device = vkbDevice.device;
    physicalDevice = selectedDevice.physical_device;


    auto graphicsQueueResult = vkbDevice.get_queue(vkb::QueueType::graphics);
    auto graphicsQueueFamilyResult = vkbDevice.get_queue_index(vkb::QueueType::graphics);
    if (!graphicsQueueResult || !graphicsQueueFamilyResult)
        throw std::runtime_error("Selected Vulkan device has no usable graphics/compute queue");
    graphicsQueue = graphicsQueueResult.value();
    graphicsQueueFamily = graphicsQueueFamilyResult.value();

    uint32_t queueFamilyCount = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &queueFamilyCount, nullptr);
    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCount);
    vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &queueFamilyCount, queueFamilies.data());
    if (graphicsQueueFamily >= queueFamilies.size()
        || (queueFamilies[graphicsQueueFamily].queueFlags & VK_QUEUE_COMPUTE_BIT) == 0)
        throw std::runtime_error("Selected graphics queue does not support compute workloads");


    VmaAllocatorCreateInfo allocatorInfo = {};
    allocatorInfo.physicalDevice = physicalDevice;
    allocatorInfo.device = device;
    allocatorInfo.instance = instance;
    allocatorInfo.flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;
    VK_CHECK(vmaCreateAllocator(&allocatorInfo, &allocator));
}

void VulkanEngine::initSwapchain()
{
    createSwapchain(windowExtent.width, windowExtent.height);


	VkExtent3D drawImageExtent = {
		windowExtent.width,
		windowExtent.height,
		1
	};


	drawImage.imageFormat = VK_FORMAT_R16G16B16A16_SFLOAT;
    drawImage.imageExtent = drawImageExtent;

	VkImageUsageFlags drawImageUsages{};
	drawImageUsages |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
	drawImageUsages |= VK_IMAGE_USAGE_STORAGE_BIT;
	drawImageUsages |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;

	VkImageCreateInfo rimg_info = vkinit::image_create_info(drawImage.imageFormat, drawImageUsages, drawImageExtent);


	VmaAllocationCreateInfo rimg_allocinfo = {};
	rimg_allocinfo.usage = VMA_MEMORY_USAGE_GPU_ONLY;
	rimg_allocinfo.requiredFlags = VkMemoryPropertyFlags(VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);


	VK_CHECK(vmaCreateImage(allocator, &rimg_info, &rimg_allocinfo, &drawImage.image, &drawImage.allocation, nullptr));


	VkImageViewCreateInfo rview_info = vkinit::imageview_create_info(drawImage.imageFormat, drawImage.image, VK_IMAGE_ASPECT_COLOR_BIT);

	VK_CHECK(vkCreateImageView(device, &rview_info, nullptr, &drawImage.imageView));



	depthImage.imageFormat = VK_FORMAT_D32_SFLOAT;
    depthImage.imageExtent = drawImageExtent;
	VkImageUsageFlags depthImageUsages{};
	depthImageUsages |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;

	VkImageCreateInfo dimg_info = vkinit::image_create_info(depthImage.imageFormat, depthImageUsages, drawImageExtent);


	VK_CHECK(vmaCreateImage(allocator, &dimg_info, &rimg_allocinfo, &depthImage.image, &depthImage.allocation, nullptr));


	VkImageViewCreateInfo dview_info = vkinit::imageview_create_info(depthImage.imageFormat, depthImage.image, VK_IMAGE_ASPECT_DEPTH_BIT);

	VK_CHECK(vkCreateImageView(device, &dview_info, nullptr, &depthImage.imageView));



	mainDeletionQueue.push([=]() {
		vkDestroyImageView(device, drawImage.imageView, nullptr);
		vmaDestroyImage(allocator, drawImage.image, drawImage.allocation);

		vkDestroyImageView(device, depthImage.imageView, nullptr);
		vmaDestroyImage(allocator, depthImage.image, depthImage.allocation);
	});
}


void VulkanEngine::createSwapchain(uint32_t width, uint32_t height)
{
	vkb::SwapchainBuilder swapchainBuilder{ physicalDevice,device,surface };

	swapchainImageFormat = VK_FORMAT_B8G8R8A8_UNORM;

	auto swapchainResult = swapchainBuilder

		.set_desired_format(VkSurfaceFormatKHR{ .format = swapchainImageFormat, .colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR })

		.set_desired_present_mode(VK_PRESENT_MODE_FIFO_KHR)
		.set_desired_extent(width, height)
		.add_image_usage_flags(VK_IMAGE_USAGE_TRANSFER_DST_BIT)
		.build();
	if (!swapchainResult)
		throw std::runtime_error(std::string("Swapchain creation failed: ") + swapchainResult.error().message());
	vkb::Swapchain vkbSwapchain = swapchainResult.value();

	swapchainExtent = vkbSwapchain.extent;

	swapchain = vkbSwapchain.swapchain;
	auto imagesResult = vkbSwapchain.get_images();
	auto imageViewsResult = vkbSwapchain.get_image_views();
	if (!imagesResult || !imageViewsResult)
		throw std::runtime_error("Swapchain image enumeration failed");
	swapchainImages = imagesResult.value();
	swapchainImageViews = imageViewsResult.value();

	VkSemaphoreCreateInfo semaphoreCreateInfo = vkinit::semaphore_create_info();
	renderFinishedSemaphores.assign(swapchainImages.size(), VK_NULL_HANDLE);
	for (VkSemaphore& semaphore : renderFinishedSemaphores)
		VK_CHECK(vkCreateSemaphore(device, &semaphoreCreateInfo, nullptr, &semaphore));
}
void VulkanEngine::destroySwapchain()
{
	for (VkSemaphore semaphore : renderFinishedSemaphores)
		if (semaphore != VK_NULL_HANDLE) vkDestroySemaphore(device, semaphore, nullptr);
	renderFinishedSemaphores.clear();
	for (VkImageView imageView : swapchainImageViews)
		if (imageView != VK_NULL_HANDLE) vkDestroyImageView(device, imageView, nullptr);
	swapchainImageViews.clear();
	swapchainImages.clear();
	if (swapchain != VK_NULL_HANDLE) vkDestroySwapchainKHR(device, swapchain, nullptr);
	swapchain = VK_NULL_HANDLE;
}

void VulkanEngine::resizeSwapchain()
{
	vkDeviceWaitIdle(device);

	destroySwapchain();

	int w, h;
	SDL_GetWindowSize(window, &w, &h);
	if (w <= 0 || h <= 0) {
		freezeRendering = true;
		return;
	}
	windowExtent.width = w;
	windowExtent.height = h;

	createSwapchain(windowExtent.width, windowExtent.height);
	if (ImGui::GetCurrentContext())
		ImGui_ImplVulkan_SetMinImageCount(std::max(2u, static_cast<uint32_t>(swapchainImages.size())));

	resizeRequested = false;
}

void VulkanEngine::initCommands()
{


    VkCommandPoolCreateInfo commandPoolInfo = vkinit::command_pool_create_info(graphicsQueueFamily, VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT);

    for (int i = 0; i < FrameOverlap; i++) {

        VK_CHECK(vkCreateCommandPool(device, &commandPoolInfo, nullptr, &frames[i].commandPool));


        VkCommandBufferAllocateInfo cmdAllocInfo = vkinit::command_buffer_allocate_info(frames[i].commandPool, 1);

        VK_CHECK(vkAllocateCommandBuffers(device, &cmdAllocInfo, &frames[i].commandBuffer));

        mainDeletionQueue.push([=]() { vkDestroyCommandPool(device, frames[i].commandPool, nullptr); });
    }

    VK_CHECK(vkCreateCommandPool(device, &commandPoolInfo, nullptr, &immediateCommandPool));


    VkCommandBufferAllocateInfo cmdAllocInfo = vkinit::command_buffer_allocate_info(immediateCommandPool, 1);

    VK_CHECK(vkAllocateCommandBuffers(device, &cmdAllocInfo, &immediateCommandBuffer));

    mainDeletionQueue.push([=]() { vkDestroyCommandPool(device, immediateCommandPool, nullptr); });
}

void VulkanEngine::initSyncStructures()
{





    VkFenceCreateInfo fenceCreateInfo = vkinit::fence_create_info(VK_FENCE_CREATE_SIGNALED_BIT);
    VK_CHECK(vkCreateFence(device, &fenceCreateInfo, nullptr, &immediateFence));

    mainDeletionQueue.push([=]() { vkDestroyFence(device, immediateFence, nullptr); });

    for (int i = 0; i < FrameOverlap; i++) {

        VK_CHECK(vkCreateFence(device, &fenceCreateInfo, nullptr, &frames[i].renderFence));

        VkSemaphoreCreateInfo semaphoreCreateInfo = vkinit::semaphore_create_info();

        VK_CHECK(vkCreateSemaphore(device, &semaphoreCreateInfo, nullptr, &frames[i].swapchainSemaphore));

        mainDeletionQueue.push([=]() {
            vkDestroyFence(device, frames[i].renderFence, nullptr);
            vkDestroySemaphore(device, frames[i].swapchainSemaphore, nullptr);
        });
    }
}

void VulkanEngine::initTerrain()
{
    const std::filesystem::path heightmapPath = executableResourcePath("assets/heightmap.pgm");
    try {
        if (std::filesystem::exists(heightmapPath)) {
            terrain = HeightField::loadPgm(heightmapPath, 20.0f);
            terrainSource = heightmapPath.string();
        } else {
            terrain = HeightField::procedural(128, 128, 2026);
            terrainSource = "procedural(seed=2026, 128x128)";
        }
    } catch (const std::exception& error) {
        fmt::println("Heightmap load failed ({}); using procedural terrain", error.what());
        terrain = HeightField::procedural(128, 128, 2026);
        terrainSource = "procedural fallback(seed=2026, 128x128)";
    }



    initialTerrain = terrain;
    initialTerrainMass = terrain.totalHeight();

    std::vector<Vertex> vertices(static_cast<size_t>(terrain.width()) * terrain.height());
    terrainvis::buildTerrainVertices(terrain, visualSettings, vertices);
    std::vector<uint32_t> indices;
    indices.reserve(static_cast<size_t>(terrain.width() - 1) * (terrain.height() - 1) * 6);
    for (uint32_t y = 0; y + 1 < terrain.height(); ++y) for (uint32_t x = 0; x + 1 < terrain.width(); ++x) {
        const uint32_t a = y * terrain.width() + x;
        const uint32_t b = a + 1;
        const uint32_t c = a + terrain.width();
        const uint32_t d = c + 1;
        indices.insert(indices.end(), { a, c, b, b, c, d });
    }
    terrainIndexCount = static_cast<uint32_t>(indices.size());
    terrainMesh = uploadMesh(indices, vertices);


    destroyBuffer(terrainMesh.vertexBuffer);
    terrainMesh.vertexBuffer = {};
    terrainMesh.vertexBufferAddress = 0;
    for (size_t frameIndex = 0; frameIndex < FrameOverlap; ++frameIndex) {
        terrainVertexBuffers[frameIndex] = createBuffer(vertices.size() * sizeof(Vertex),
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
            VMA_MEMORY_USAGE_CPU_TO_GPU);
        terrainVertexData[frameIndex] = terrainVertexBuffers[frameIndex].info.pMappedData;
        memcpy(terrainVertexData[frameIndex], vertices.data(), vertices.size() * sizeof(Vertex));
        vmaFlushAllocation(allocator, terrainVertexBuffers[frameIndex].allocation, 0, VK_WHOLE_SIZE);
        VkBufferDeviceAddressInfo terrainAddress {.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
            .buffer = terrainVertexBuffers[frameIndex].buffer};
        terrainVertexAddresses[frameIndex] = vkGetBufferDeviceAddress(device, &terrainAddress);
        terrainFrameDirty[frameIndex] = false;
    }


    std::vector<Vertex> particleVertices(static_cast<size_t>(maxWaterParticles) * 6);
    std::vector<uint32_t> particleIndices;
    particleIndices.reserve(static_cast<size_t>(maxWaterParticles) * 24);
    for (uint32_t i = 0; i < maxWaterParticles; ++i) {
        const uint32_t b = i * 6;
        particleIndices.insert(particleIndices.end(), {
            b, b + 2, b + 4,  b, b + 4, b + 3,
            b, b + 3, b + 5,  b, b + 5, b + 2,
            b + 1, b + 4, b + 2,  b + 1, b + 3, b + 4,
            b + 1, b + 5, b + 3,  b + 1, b + 2, b + 5});
    }
    waterParticleMesh = uploadMesh(particleIndices, particleVertices);
    destroyBuffer(waterParticleMesh.vertexBuffer);
    waterParticleMesh.vertexBuffer = {};
    waterParticleMesh.vertexBufferAddress = 0;
    for (size_t frameIndex = 0; frameIndex < FrameOverlap; ++frameIndex) {
        waterParticleVertexBuffers[frameIndex] = createBuffer(particleVertices.size() * sizeof(Vertex),
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
            VMA_MEMORY_USAGE_CPU_TO_GPU);
        waterParticleVertexData[frameIndex] = waterParticleVertexBuffers[frameIndex].info.pMappedData;
        memcpy(waterParticleVertexData[frameIndex], particleVertices.data(), particleVertices.size() * sizeof(Vertex));
        vmaFlushAllocation(allocator, waterParticleVertexBuffers[frameIndex].allocation, 0, VK_WHOLE_SIZE);
        VkBufferDeviceAddressInfo waterAddress {.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
            .buffer = waterParticleVertexBuffers[frameIndex].buffer};
        waterParticleVertexAddresses[frameIndex] = vkGetBufferDeviceAddress(device, &waterAddress);
        waterParticleFrameDirty[frameIndex] = false;
    }

    realtimeErosion = std::make_unique<RealtimeErosionSimulator>(erosionParameters, maxWaterParticles, waterSpawnRate, simulationSeed);
    realtimeErosion->setMaxDroplets(static_cast<uint32_t>(waterParticleLimit));
    fmt::println("Realtime terrain ready: no precomputed erosion; droplets will spawn at {} per second", waterSpawnRate);
}

void VulkanEngine::updateRealtimeErosion(float deltaSeconds)
{
    if (!realtimeErosion) return;
    bool simulationAdvanced = false;
    if (!simulationPaused) {
        float remainingSimulationTime = std::clamp(deltaSeconds, 0.0f, 0.1f)
            * std::clamp(simulationTimeScale, 0.25f, 8.0f);
        while (remainingSimulationTime > 1e-6f) {
            const float step = std::min(remainingSimulationTime, 0.1f);
            realtimeErosion->update(terrain, step);
            remainingSimulationTime -= step;
            simulationAdvanced = true;
        }
    }
    if (simulationAdvanced) markDynamicBuffersDirty();
    updateTerrainVertices();
    updateWaterParticleVertices();
}

void VulkanEngine::updateTerrainVertices()
{
    const size_t frameIndex = static_cast<size_t>(frameNumber % FrameOverlap);
    if (!terrainFrameDirty[frameIndex] || !terrainVertexData[frameIndex]) return;
    std::span<Vertex> vertices(static_cast<Vertex*>(terrainVertexData[frameIndex]), terrain.values().size());
    terrainvis::buildTerrainVertices(terrain, visualSettings, vertices);
    vmaFlushAllocation(allocator, terrainVertexBuffers[frameIndex].allocation, 0, VK_WHOLE_SIZE);
    terrainFrameDirty[frameIndex] = false;
}

void VulkanEngine::updateWaterParticleVertices()
{
    const size_t frameIndex = static_cast<size_t>(frameNumber % FrameOverlap);
    if (!waterParticleFrameDirty[frameIndex] || !waterParticleVertexData[frameIndex] || !realtimeErosion) return;
    const auto& drops = realtimeErosion->droplets();
    std::span<Vertex> vertices(static_cast<Vertex*>(waterParticleVertexData[frameIndex]), static_cast<size_t>(maxWaterParticles) * 6);
    const uint32_t count = terrainvis::buildDropletVertices(terrain, drops, visualSettings, vertices);
    waterParticleIndexCount = count * 24;
    const VkDeviceSize activeBytes = std::max<VkDeviceSize>(1, static_cast<VkDeviceSize>(count) * 6 * sizeof(Vertex));
    vmaFlushAllocation(allocator, waterParticleVertexBuffers[frameIndex].allocation, 0, activeBytes);
    waterParticleFrameDirty[frameIndex] = false;
}

void VulkanEngine::markDynamicBuffersDirty()
{
    terrainFrameDirty.fill(true);
    waterParticleFrameDirty.fill(true);
}

void VulkanEngine::initImGui()
{



    VkDescriptorPoolSize pool_sizes[] = { { VK_DESCRIPTOR_TYPE_SAMPLER, 1000 },
        { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1000 },
        { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1000 },
        { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1000 },
        { VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 1000 },
        { VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, 1000 },
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1000 },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1000 },
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1000 },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1000 },
        { VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1000 } };

    VkDescriptorPoolCreateInfo pool_info = {};
    pool_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool_info.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    pool_info.maxSets = 1000;
    pool_info.poolSizeCount = (uint32_t)std::size(pool_sizes);
    pool_info.pPoolSizes = pool_sizes;

    VkDescriptorPool imguiPool;
    VK_CHECK(vkCreateDescriptorPool(device, &pool_info, nullptr, &imguiPool));




	ImGui::CreateContext();


	if (!ImGui_ImplSDL2_InitForVulkan(window))
		throw std::runtime_error("ImGui SDL2 backend initialization failed");


	ImGui_ImplVulkan_InitInfo init_info = {};
	init_info.Instance = instance;
	init_info.PhysicalDevice = physicalDevice;
	init_info.Device = device;
	init_info.Queue = graphicsQueue;
	init_info.DescriptorPool = imguiPool;
	init_info.MinImageCount = std::max(2u, static_cast<uint32_t>(swapchainImages.size()));
	init_info.ImageCount = static_cast<uint32_t>(swapchainImages.size());
	init_info.UseDynamicRendering = true;


	init_info.PipelineRenderingCreateInfo = { .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO };
	init_info.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
	init_info.PipelineRenderingCreateInfo.pColorAttachmentFormats = &swapchainImageFormat;


	init_info.MSAASamples = VK_SAMPLE_COUNT_1_BIT;

	if (!ImGui_ImplVulkan_Init(&init_info))
		throw std::runtime_error("ImGui Vulkan backend initialization failed");

	ImGui_ImplVulkan_CreateFontsTexture();


	mainDeletionQueue.push([=]() {
		ImGui_ImplVulkan_Shutdown();
		ImGui_ImplSDL2_Shutdown();
		ImGui::DestroyContext();
		vkDestroyDescriptorPool(device, imguiPool, nullptr);
		});
}

void VulkanEngine::initPipelines()
{
    initBackgroundPipeline();
    simulationPipeline.build(*this);
    mainDeletionQueue.push([&]() { simulationPipeline.destroy(device); });
}

void VulkanEngine::initDescriptors()
{
    std::vector<DescriptorAllocator::PoolSizeRatio> sizes = {
        { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 3 },
    };

    globalDescriptors.init_pool(device, 10, sizes);
    mainDeletionQueue.push(
        [&]() { vkDestroyDescriptorPool(device, globalDescriptors.pool, nullptr); });

    {
        DescriptorLayoutBuilder builder;
        builder.add_binding(0, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE);
        drawImageDescriptorLayout = builder.build(device, VK_SHADER_STAGE_COMPUTE_BIT);
    }
    {
        DescriptorLayoutBuilder builder;
        builder.add_binding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
        sceneDescriptorLayout = builder.build(device, VK_SHADER_STAGE_VERTEX_BIT);
    }

    mainDeletionQueue.push([&]() {
        vkDestroyDescriptorSetLayout(device, drawImageDescriptorLayout, nullptr);
        vkDestroyDescriptorSetLayout(device, sceneDescriptorLayout, nullptr);
    });

    drawImageDescriptor = globalDescriptors.allocate(device, drawImageDescriptorLayout);
    {
        DescriptorWriter writer;
		writer.write_image(0, drawImage.imageView, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_GENERAL, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE);
        writer.update_set(device, drawImageDescriptor);
    }
	for (int i = 0; i < FrameOverlap; i++) {
		std::vector<DescriptorAllocatorGrowable::PoolSizeRatio> frame_sizes = {
			{ VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 3 },
		};

		frames[i].descriptors = DescriptorAllocatorGrowable{};
		frames[i].descriptors.init(device, 1000, frame_sizes);
		mainDeletionQueue.push([&, i]() {
			frames[i].descriptors.destroy_pools(device);
		});
	}
}

void SimulationPipeline::build(VulkanEngine& engine)
{
	VkShaderModule fragmentShader{VK_NULL_HANDLE};
	VkShaderModule vertexShader{VK_NULL_HANDLE};
	try {
		const std::filesystem::path fragmentPath = executableResourcePath("shaders/terrain.frag.spv");
		if (!vkutil::load_shader_module(fragmentPath.string().c_str(), engine.device, &fragmentShader))
			throw std::runtime_error("Failed to load terrain.frag.spv");
		const std::filesystem::path vertexPath = executableResourcePath("shaders/terrain.vert.spv");
		if (!vkutil::load_shader_module(vertexPath.string().c_str(), engine.device, &vertexShader))
			throw std::runtime_error("Failed to load terrain.vert.spv");

	VkPushConstantRange matrixRange{};
	matrixRange.offset = 0;
	matrixRange.size = sizeof(GPUDrawPushConstants);
	matrixRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT;

	VkPipelineLayoutCreateInfo mesh_layout_info = vkinit::pipeline_layout_create_info();
	mesh_layout_info.setLayoutCount = 1;
	mesh_layout_info.pSetLayouts = &engine.sceneDescriptorLayout;
	mesh_layout_info.pPushConstantRanges = &matrixRange;
	mesh_layout_info.pushConstantRangeCount = 1;

		VK_CHECK(vkCreatePipelineLayout(engine.device, &mesh_layout_info, nullptr, &layout));



	PipelineBuilder pipelineBuilder;

	pipelineBuilder.set_shaders(vertexShader, fragmentShader);

	pipelineBuilder.set_input_topology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST);

	pipelineBuilder.set_polygon_mode(VK_POLYGON_MODE_FILL);

	pipelineBuilder.set_cull_mode(VK_CULL_MODE_NONE, VK_FRONT_FACE_CLOCKWISE);

	pipelineBuilder.set_multisampling_none();

	pipelineBuilder.disable_blending();

	pipelineBuilder.enable_depthtest(true, VK_COMPARE_OP_GREATER_OR_EQUAL);


	pipelineBuilder.set_color_attachment_format(engine.drawImage.imageFormat);
	pipelineBuilder.set_depth_format(engine.depthImage.imageFormat);


	pipelineBuilder._pipelineLayout = layout;


		pipeline = pipelineBuilder.build_pipeline(engine.device);
		vkDestroyShaderModule(engine.device, fragmentShader, nullptr);
		fragmentShader = VK_NULL_HANDLE;
		vkDestroyShaderModule(engine.device, vertexShader, nullptr);
		vertexShader = VK_NULL_HANDLE;
	} catch (...) {
		if (vertexShader != VK_NULL_HANDLE)
			vkDestroyShaderModule(engine.device, vertexShader, nullptr);
		if (fragmentShader != VK_NULL_HANDLE)
			vkDestroyShaderModule(engine.device, fragmentShader, nullptr);
		if (pipeline != VK_NULL_HANDLE) vkDestroyPipeline(engine.device, pipeline, nullptr);
		if (layout != VK_NULL_HANDLE) vkDestroyPipelineLayout(engine.device, layout, nullptr);
		pipeline = VK_NULL_HANDLE;
		layout = VK_NULL_HANDLE;
		throw;
	}
}

void SimulationPipeline::destroy(VkDevice device)
{
	vkDestroyPipeline(device, pipeline, nullptr);
	vkDestroyPipelineLayout(device, layout, nullptr);
	pipeline = VK_NULL_HANDLE;
	layout = VK_NULL_HANDLE;
}
