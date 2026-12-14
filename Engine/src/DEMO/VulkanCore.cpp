#include "DEMO/VulkanCore.h"

#include <iostream>
#include <fstream>

#include "DEMO/Camera.h"
#include "DEMO/Light.h"
#include "DEMO/Texture.h"
#include "DEMO/Mesh.h"
#include "DEMO/Transform.h"
static constexpr std::uint32_t MAX_LIGHTS = 1000;
static constexpr std::uint32_t LDATA_SIZE = sizeof(LightData);
static constexpr std::uint32_t PCONST_SIZE = sizeof(PushData);
static constexpr std::uint32_t CDATA_SIZE = sizeof(CameraData);



void CommandsBuffers::Init(vk::raii::Device& device, std::uint32_t queueIndex)
{
	m_device = &device;
	vk::CommandPoolCreateInfo poolInfo{
		.flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
		.queueFamilyIndex = queueIndex };
	m_pool = vk::raii::CommandPool(device, poolInfo);
}



vk::raii::CommandPool& CommandsBuffers::GetPool()
{
	return m_pool;
}

const vk::raii::CommandPool& CommandsBuffers::GetPool() const
{
	return m_pool;
}

vk::raii::CommandBuffer& CommandsBuffers::Acquire()
{

	for (auto& [_, cb] : m_commandBuffers)
	{
		if (cb.isCpuFree && (cb.isGpuFree.getStatus() == vk::Result::eSuccess))
		{
			cb.isCpuFree = false;
			return cb.commandBuffer;
		}
	}
	auto allocInfo = vk::CommandBufferAllocateInfo{
		.commandPool = *m_pool,
		.level = vk::CommandBufferLevel::ePrimary,
		.commandBufferCount = 1
	};
	auto cb = std::move(vk::raii::CommandBuffers(*m_device, allocInfo).front());
	auto cbPtr = *cb;
	m_commandBuffers[cbPtr] = CommandBufferData{
		.commandBuffer = std::move(cb),
		.isGpuFree = vk::raii::Fence(*m_device, {.flags = vk::FenceCreateFlagBits::eSignaled }),
		.isCpuFree = false
	};
	return m_commandBuffers[cbPtr].commandBuffer;
}

vk::raii::Fence& CommandsBuffers::GetFence(const vk::raii::CommandBuffer& cBuf)
{
	return m_commandBuffers[*cBuf].isGpuFree;
}

void CommandsBuffers::Release(const vk::raii::CommandBuffer& cBuf)
{
	m_commandBuffers[*cBuf].isCpuFree = true;
}

void CommandsBuffers::Clear()
{
	m_commandBuffers.clear();
}

VulkanApp::VulkanApp()
{
	initWindow();
	initVulkan();
	
	


}
VulkanApp::~VulkanApp()
{
	device.waitIdle();
	mesh_loader_t::Clear();
	texture_loader_t::Clear();
	cleanup();
}



std::uint32_t VulkanApp::CreateImage(const std::filesystem::path& texturePath,
	vk::raii::Image& textureImage, vk::raii::DeviceMemory& textureImageMemory, vk::raii::ImageView& textureImageView,
	vk::Format format)
{
	std::int32_t texWidth, texHeight, texChannels;
	stbi_uc* pixels = stbi_load(texturePath.string().c_str(), &texWidth, &texHeight, &texChannels, STBI_rgb_alpha);
	vk::DeviceSize imageSize = texWidth * texHeight * 4;
	std::uint32_t mipLevels = static_cast<uint32_t>(std::floor(std::log2(std::max(texWidth, texHeight)))) + 1;

	if (!pixels)
	{
		throw std::runtime_error("failed to load texture image!");
	}

	auto [stagingBuffer, stagingBufferMemory] = createBuffer(imageSize, vk::BufferUsageFlagBits::eTransferSrc, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);

	void* data = stagingBufferMemory.mapMemory(0, imageSize);
	memcpy(data, pixels, imageSize);
	stagingBufferMemory.unmapMemory();

	stbi_image_free(pixels);

	std::tie(textureImage, textureImageMemory) =
		createImage(texWidth,
		            texHeight,
		            mipLevels,
		            vk::SampleCountFlagBits::e1,
		            format,
		            vk::ImageTiling::eOptimal,
		            vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled,
		            vk::MemoryPropertyFlagBits::eDeviceLocal);

	vk::raii::CommandBuffer& commandBuffer = beginSingleTimeCommands();
	transitionImageLayout(commandBuffer, textureImage, vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal, mipLevels);
	copyBufferToImage(commandBuffer, stagingBuffer, textureImage, static_cast<uint32_t>(texWidth), static_cast<uint32_t>(texHeight));
	generateMipmaps(commandBuffer, textureImage, format, texWidth, texHeight, mipLevels);
	endSingleTimeCommands(commandBuffer);
	textureImageView = createImageView(*textureImage, format, vk::ImageAspectFlagBits::eColor, mipLevels);
	return mipLevels;
}

void VulkanApp::CreateImageDescriptor(vk::raii::DescriptorSet& descriptorSets,
                                                     vk::raii::ImageView& textureImageView,bool post)
{
	vk::DescriptorSetAllocateInfo        allocInfo{
		.descriptorPool = descriptorPool,
		.descriptorSetCount = 1 ,
		.pSetLayouts = &*descriptorSetLayouts[2] };

	descriptorSets.clear();
	descriptorSets = std::move(device.allocateDescriptorSets(allocInfo).front());



	vk::DescriptorImageInfo  imageInfo{ .sampler = post == false ? textureSampler : postProcessSampler, .imageView = textureImageView, .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal };

	std::array<vk::WriteDescriptorSet, 1> descriptorWrites{
		vk::WriteDescriptorSet{
			.dstSet = descriptorSets,
			.dstBinding = 0,
			.dstArrayElement = 0,
			.descriptorCount = 1,
			.descriptorType = vk::DescriptorType::eCombinedImageSampler,
			.pImageInfo = &imageInfo}
	};
	device.updateDescriptorSets(descriptorWrites, {});

}

void VulkanApp::Render(const glm::vec4& cla)
{
	drawFrame();

}

void VulkanApp::EndRender()
{
	m_meshes.clear();
	m_models.clear();
	m_lights.clear();
	m_camera = nullptr;
}

void VulkanApp::Register(Mesh* mesh, const glm::mat4& model)
{
	m_meshes.push_back(mesh);
	m_models.push_back(model);
}

void VulkanApp::Register(Camera* camera)
{
	m_camera = camera;
}

void VulkanApp::Register(const LightData& light)
{
	m_lights.push_back(light);
}

bool VulkanApp::ShouldClose() const
{
	return  glfwWindowShouldClose(window);
}

void VulkanApp::PollEvent()  
{
	glfwPollEvents();
}


void VulkanApp::initWindow()
{
	glfwInit();

	glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
	glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

	window = glfwCreateWindow(WIDTH, HEIGHT, "Vulkan", nullptr, nullptr);
	glfwSetWindowUserPointer(window, this);
	glfwSetFramebufferSizeCallback(window, framebufferResizeCallback);
}

void VulkanApp::framebufferResizeCallback(GLFWwindow* window, int width, int height)
{
	auto app = reinterpret_cast<VulkanApp*>(glfwGetWindowUserPointer(window));
	app->framebufferResized = true;
}

void VulkanApp::initVulkan()
{
	clearMemoryBuffer.resize(MAX_FRAMES_IN_FLIGHT);
	clearMemoryBufferM.resize(MAX_FRAMES_IN_FLIGHT);
	createInstance();
	setupDebugMessenger();
	createSurface();
	pickPhysicalDevice();
	createLogicalDevice();
	createSwapChain();
	createImageViews();
	createDescriptorSetLayout();
	createGraphicsPipeline();
	createCommandPool();
	createColorResources();
	createDepthResources();

	/*createTextureImage();
		createTextureImageView();*/
	createTextureSampler();
	//loadModel();
	//createVertexBuffer();
	//createIndexBuffer();
	createUniformBuffers();
	createDescriptorPool();
	CreateImageDescriptor(hdrDescriptorSet, hdrImageView,true);
	createDescriptorSets();
	createCommandBuffers();
	createSyncObjects();
	albedo = texture_loader_t::Load(FilePathSystem::GetAbsoluteFilePath("Textures/Base/base_color_map.png"), *this, TextureFormat::Srgb);
	emissive = texture_loader_t::Load(FilePathSystem::GetAbsoluteFilePath("Textures/Base/base_emissive_map.png"), *this, TextureFormat::Srgb);
	normal = texture_loader_t::Load(FilePathSystem::GetAbsoluteFilePath("Textures/Base/base_normal_map.png"), *this, TextureFormat::Linear);
	orm = texture_loader_t::Load(FilePathSystem::GetAbsoluteFilePath("Textures/Base/base_OMR_map.png"), *this, TextureFormat::Linear);
}

void VulkanApp::mainLoop()
{
	while (!glfwWindowShouldClose(window))
	{
		glfwPollEvents();
		drawFrame();
	}

	
}

void VulkanApp::cleanupSwapChain()
{
	swapChainImageViews.clear();
	swapChain = nullptr;
}

void VulkanApp::cleanup()
{
	glfwDestroyWindow(window);

	glfwTerminate();
}

void VulkanApp::recreateSwapChain()
{
	int width = 0, height = 0;
	while ((width == 0 || height == 0) && !glfwWindowShouldClose(window))
	{
		glfwGetFramebufferSize(window, &width, &height);
		glfwWaitEvents();
	}
	if (glfwWindowShouldClose(window))
	{
		return;
	}

	device.waitIdle();

	cleanupSwapChain();
	createSwapChain();
	createImageViews();
	createColorResources();
	CreateImageDescriptor(hdrDescriptorSet, hdrImageView,true);
	createDepthResources();
}

void VulkanApp::createInstance()
{
	constexpr vk::ApplicationInfo appInfo{ .pApplicationName = "Hello Triangle",
		.applicationVersion = VK_MAKE_VERSION(1, 0, 0),
		.pEngineName = "No Engine",
		.engineVersion = VK_MAKE_VERSION(1, 0, 0),
		.apiVersion = vk::ApiVersion14 };

	// Get the required layers
	std::vector<char const*> requiredLayers;
	if (enableValidationLayers)
	{
		requiredLayers.assign(validationLayers.begin(), validationLayers.end());
	}

	// Check if the required layers are supported by the Vulkan implementation.
	auto layerProperties = context.enumerateInstanceLayerProperties();
	auto unsupportedLayerIt = std::ranges::find_if(requiredLayers,
	                                               [&layerProperties](auto const& requiredLayer) {
		                                               return std::ranges::none_of(layerProperties,
			                                               [requiredLayer](auto const& layerProperty) { return strcmp(layerProperty.layerName, requiredLayer) == 0; });
	                                               });
	if (unsupportedLayerIt != requiredLayers.end())
	{
		throw std::runtime_error("Required layer not supported: " + std::string(*unsupportedLayerIt));
	}

	// Get the required extensions.
	auto requiredExtensions = getRequiredInstanceExtensions();

	// Check if the required extensions are supported by the Vulkan implementation.
	auto extensionProperties = context.enumerateInstanceExtensionProperties();
	auto unsupportedPropertyIt =
		std::ranges::find_if(requiredExtensions,
		                     [&extensionProperties](auto const& requiredExtension) {
			                     return std::ranges::none_of(extensionProperties,
			                                                 [requiredExtension](auto const& extensionProperty) { return strcmp(extensionProperty.extensionName, requiredExtension) == 0; });
		                     });
	if (unsupportedPropertyIt != requiredExtensions.end())
	{
		throw std::runtime_error("Required extension not supported: " + std::string(*unsupportedPropertyIt));
	}

	vk::InstanceCreateInfo createInfo{ .pApplicationInfo = &appInfo,
		.enabledLayerCount = static_cast<uint32_t>(requiredLayers.size()),
		.ppEnabledLayerNames = requiredLayers.data(),
		.enabledExtensionCount = static_cast<uint32_t>(requiredExtensions.size()),
		.ppEnabledExtensionNames = requiredExtensions.data() };
	instance = vk::raii::Instance(context, createInfo);
}

void VulkanApp::setupDebugMessenger()
{
	if (!enableValidationLayers)
		return;

	vk::DebugUtilsMessageSeverityFlagsEXT severityFlags(vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
		vk::DebugUtilsMessageSeverityFlagBitsEXT::eError);
	vk::DebugUtilsMessageTypeFlagsEXT     messageTypeFlags(
		vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral | vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance | vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation);
	vk::DebugUtilsMessengerCreateInfoEXT debugUtilsMessengerCreateInfoEXT{ .messageSeverity = severityFlags,
		.messageType = messageTypeFlags,
		.pfnUserCallback = &debugCallback };
	debugMessenger = instance.createDebugUtilsMessengerEXT(debugUtilsMessengerCreateInfoEXT);
}

void VulkanApp::createSurface()
{
	VkSurfaceKHR _surface;
	if (glfwCreateWindowSurface(*instance, window, nullptr, &_surface) != 0)
	{
		throw std::runtime_error("failed to create window surface!");
	}
	surface = vk::raii::SurfaceKHR(instance, _surface);
}

bool VulkanApp::isDeviceSuitable(vk::raii::PhysicalDevice const& physicalDevice)
{
	// Check if the physicalDevice supports the Vulkan 1.3 API version
	bool supportsVulkan1_3 = physicalDevice.getProperties().apiVersion >= VK_API_VERSION_1_3;

	// Check if any of the queue families support both graphics and presentation to our surface
	auto     queueFamilies = physicalDevice.getQueueFamilyProperties();
	uint32_t qfpIndex = 0;
	bool     supportsGraphicsAndPresent =
		std::ranges::any_of(queueFamilies,
		                    [&physicalDevice, &surface = this->surface, &qfpIndex](auto const& qfp) {
			                    bool const suitable = (qfp.queueFlags & vk::QueueFlagBits::eGraphics) && physicalDevice.getSurfaceSupportKHR(qfpIndex, *surface);
			                    qfpIndex++;
			                    return suitable;
		                    });

	// Check if all required physicalDevice extensions are available
	auto availableDeviceExtensions = physicalDevice.enumerateDeviceExtensionProperties();
	bool supportsAllRequiredExtensions =
		std::ranges::all_of(requiredDeviceExtension,
		                    [&availableDeviceExtensions](auto const& requiredDeviceExtension) {
			                    return std::ranges::any_of(availableDeviceExtensions,
			                                               [requiredDeviceExtension](auto const& availableDeviceExtension) { return strcmp(availableDeviceExtension.extensionName, requiredDeviceExtension) == 0; });
		                    });

	// Check if the physicalDevice supports the required features
	auto features = physicalDevice.template getFeatures2<vk::PhysicalDeviceFeatures2,
	                                                     vk::PhysicalDeviceVulkan13Features,
	                                                     vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>();
	bool supportsRequiredFeatures = features.template get<vk::PhysicalDeviceFeatures2>().features.samplerAnisotropy &&
		features.template get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering &&
		features.template get<vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>().extendedDynamicState;

	// Return true if the physicalDevice meets all the criteria
	return supportsVulkan1_3 && supportsGraphicsAndPresent && supportsAllRequiredExtensions && supportsRequiredFeatures;
}

void VulkanApp::pickPhysicalDevice()
{
	std::vector<vk::raii::PhysicalDevice> physicalDevices = instance.enumeratePhysicalDevices();
	vk::raii::PhysicalDevice* bestDevice = nullptr;
	int bestScore = std::numeric_limits<int>::lowest();
	for (auto& d : physicalDevices)
	{
		if (!isDeviceSuitable(d))
			continue;
		auto dProperties = d.getProperties();
		auto memProps = d.getMemoryProperties();
		int vRam = 0;
		int score = 0;

		for (uint32_t i = 0; i < memProps.memoryHeapCount; ++i)
		{
			// only local device memory vRam
			if (memProps.memoryHeaps[i].flags & vk::MemoryHeapFlagBits::eDeviceLocal)
				vRam += memProps.memoryHeaps[i].size;
		}
		
		score += dProperties.limits.maxImageDimension2D;
		score += dProperties.limits.maxComputeWorkGroupInvocations;
		score += vRam / (1024ull * 1024ull * 1024ull);
		if (dProperties.deviceType == vk::PhysicalDeviceType::eDiscreteGpu)
			score += 100;

		if (score > bestScore)
		{
			bestScore = score;
			bestDevice = &d;
		}

	}


	if (bestDevice == nullptr)
	{
		throw std::runtime_error("failed to find a suitable GPU!");
	}
	physicalDevice = *bestDevice;
	msaaSamples = getMaxUsableSampleCount();



	//auto devices = instance.enumeratePhysicalDevices();
	//if (devices.empty())
	//	throw std::runtime_error("Unable to fetch physical device");

	//vk::raii::PhysicalDevice* selectedDevice = nullptr;
	//int bestScore = -1;

	//for (auto& d : devices)
	//{
	//	auto dProperties = d.getProperties();
	//	auto memProps = d.getMemoryProperties();
	//	if (dProperties.apiVersion < vk::ApiVersion14)
	//		continue;

	//	uint32_t score = 0;
	//	uint64_t vRam = 0;

	//	// try to find the local device memory heap 
	//	for (uint32_t i = 0; i < memProps.memoryHeapCount; ++i)
	//	{
	//		// only local device memory vRam
	//		if (memProps.memoryHeaps[i].flags & vk::MemoryHeapFlagBits::eDeviceLocal)
	//			vRam += memProps.memoryHeaps[i].size;
	//	}

	//	score += dProperties.limits.maxImageDimension2D;
	//	score += dProperties.limits.maxComputeWorkGroupInvocations;
	//	score += vRam / (1024ull * 1024ull * 1024ull);
	//	auto totoScore = static_cast<int>(score);
	//	if (static_cast<int>(score) > bestScore)
	//	{
	//		selectedDevice = &d;
	//		bestScore = score;
	//	}
	//}

	//if (!selectedDevice || bestScore < 0)
	//	throw std::runtime_error("No suitable phyisical device found");

	//physicalDevice = vk::raii::PhysicalDevice(std::move(*selectedDevice));

}

void VulkanApp::createLogicalDevice()
{
	std::vector<vk::QueueFamilyProperties> queueFamilyProperties = physicalDevice.getQueueFamilyProperties();

	// get the first index into queueFamilyProperties which supports both graphics and present
	for (uint32_t qfpIndex = 0; qfpIndex < queueFamilyProperties.size(); qfpIndex++)
	{
		if ((queueFamilyProperties[qfpIndex].queueFlags & vk::QueueFlagBits::eGraphics) &&
			physicalDevice.getSurfaceSupportKHR(qfpIndex, *surface))
		{
			// found a queue family that supports both graphics and present
			queueIndex = qfpIndex;
			break;
		}
	}
	if (queueIndex == ~0)
	{
		throw std::runtime_error("Could not find a queue for graphics and present -> terminating");
	}

	// query for Vulkan 1.3 features
	vk::StructureChain<vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan13Features, vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT> featureChain = {
		{.features = {.sampleRateShading = vk::True,.samplerAnisotropy = true}},                   // vk::PhysicalDeviceFeatures2
		{.synchronization2 = true, .dynamicRendering = true},        // vk::PhysicalDeviceVulkan13Features
		{.extendedDynamicState = true}                               // vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT
	};

	// create a Device
	float                     queuePriority = 0.5f;
	vk::DeviceQueueCreateInfo deviceQueueCreateInfo{ .queueFamilyIndex = queueIndex, .queueCount = 1, .pQueuePriorities = &queuePriority };
	vk::DeviceCreateInfo      deviceCreateInfo{ .pNext = &featureChain.get<vk::PhysicalDeviceFeatures2>(),
		.queueCreateInfoCount = 1,
		.pQueueCreateInfos = &deviceQueueCreateInfo,
		.enabledExtensionCount = static_cast<uint32_t>(requiredDeviceExtension.size()),
		.ppEnabledExtensionNames = requiredDeviceExtension.data() };

	device = vk::raii::Device(physicalDevice, deviceCreateInfo);
	queue = vk::raii::Queue(device, queueIndex, 0);
}

void VulkanApp::createSwapChain()
{
	vk::SurfaceCapabilitiesKHR surfaceCapabilities = physicalDevice.getSurfaceCapabilitiesKHR(*surface);
	swapChainExtent = chooseSwapExtent(surfaceCapabilities);
	uint32_t minImageCount = chooseSwapMinImageCount(surfaceCapabilities);

	std::vector<vk::SurfaceFormatKHR> availableFormats = physicalDevice.getSurfaceFormatsKHR(*surface);
	swapChainSurfaceFormat = chooseSwapSurfaceFormat(availableFormats);

	std::vector<vk::PresentModeKHR> availablePresentModes = physicalDevice.getSurfacePresentModesKHR(*surface);
	vk::PresentModeKHR              presentMode = chooseSwapPresentMode(availablePresentModes);

	vk::SwapchainCreateInfoKHR swapChainCreateInfo{ .surface = *surface,
		.minImageCount = minImageCount,
		.imageFormat = swapChainSurfaceFormat.format,
		.imageColorSpace = swapChainSurfaceFormat.colorSpace,
		.imageExtent = swapChainExtent,
		.imageArrayLayers = 1,
		.imageUsage = vk::ImageUsageFlagBits::eColorAttachment,
		.imageSharingMode = vk::SharingMode::eExclusive,
		.preTransform = surfaceCapabilities.currentTransform,
		.compositeAlpha = vk::CompositeAlphaFlagBitsKHR::eOpaque,
		.presentMode = presentMode,
		.clipped = true };

	swapChain = vk::raii::SwapchainKHR(device, swapChainCreateInfo);
	swapChainImages = swapChain.getImages();
}

void VulkanApp::createImageViews()
{
	assert(swapChainImageViews.empty());

	swapChainImageViews.reserve(swapChainImages.size());
	for (auto& image : swapChainImages)
	{
		swapChainImageViews.emplace_back(createImageView(image, swapChainSurfaceFormat.format, vk::ImageAspectFlagBits::eColor, 1));
	}
}

void VulkanApp::createDescriptorSetLayout()
{



	vk::DescriptorSetLayoutBinding binding1{
		.binding = 0, .descriptorType = vk::DescriptorType::eUniformBuffer, .descriptorCount = 1, .stageFlags = vk::ShaderStageFlagBits::eVertex };
	vk::DescriptorSetLayoutBinding binding2{
		.binding = 0, .descriptorType = vk::DescriptorType::eStorageBuffer, .descriptorCount = 1, .stageFlags = vk::ShaderStageFlagBits::eFragment };

	vk::DescriptorSetLayoutBinding binding3{ .binding = 0, .descriptorType = vk::DescriptorType::eCombinedImageSampler, .descriptorCount = 1, .stageFlags = vk::ShaderStageFlagBits::eFragment };
	vk::DescriptorSetLayoutBinding binding4{ .binding = 0, .descriptorType = vk::DescriptorType::eCombinedImageSampler, .descriptorCount = 1, .stageFlags = vk::ShaderStageFlagBits::eFragment };
	vk::DescriptorSetLayoutBinding binding5{ .binding = 0, .descriptorType = vk::DescriptorType::eCombinedImageSampler, .descriptorCount = 1, .stageFlags = vk::ShaderStageFlagBits::eFragment };
	vk::DescriptorSetLayoutBinding binding6{ .binding = 0, .descriptorType = vk::DescriptorType::eCombinedImageSampler, .descriptorCount = 1, .stageFlags = vk::ShaderStageFlagBits::eFragment };


	vk::DescriptorSetLayoutCreateInfo layoutInfo1{ .bindingCount = static_cast<uint32_t>(1), .pBindings = &binding1 };
	vk::DescriptorSetLayoutCreateInfo layoutInfo2{ .bindingCount = static_cast<uint32_t>(1), .pBindings = &binding2 };
	vk::DescriptorSetLayoutCreateInfo layoutInfo3{ .bindingCount = static_cast<uint32_t>(1), .pBindings = &binding3 };
	vk::DescriptorSetLayoutCreateInfo layoutInfo4{ .bindingCount = static_cast<uint32_t>(1), .pBindings = &binding4 };
	vk::DescriptorSetLayoutCreateInfo layoutInfo5{ .bindingCount = static_cast<uint32_t>(1), .pBindings = &binding5 };
	vk::DescriptorSetLayoutCreateInfo layoutInfo6{ .bindingCount = static_cast<uint32_t>(1), .pBindings = &binding6 };


	descriptorSetLayouts.push_back(vk::raii::DescriptorSetLayout(device, layoutInfo1));
	descriptorSetLayouts.push_back(vk::raii::DescriptorSetLayout(device, layoutInfo2));
	descriptorSetLayouts.push_back(vk::raii::DescriptorSetLayout(device, layoutInfo3));
	descriptorSetLayouts.push_back(vk::raii::DescriptorSetLayout(device, layoutInfo4));
	descriptorSetLayouts.push_back(vk::raii::DescriptorSetLayout(device, layoutInfo5));
	descriptorSetLayouts.push_back(vk::raii::DescriptorSetLayout(device, layoutInfo6));	

}

void VulkanApp::createGraphicsPipeline()
{
	vk::raii::ShaderModule shaderModule = createShaderModule(readFile(FilePathSystem::GetAbsoluteFilePath(SHADER_PATH).string()));

	vk::PipelineShaderStageCreateInfo vertShaderStageInfo{ .stage = vk::ShaderStageFlagBits::eVertex, .module = shaderModule, .pName = "vertMain" };
	vk::PipelineShaderStageCreateInfo fragShaderStageInfo{ .stage = vk::ShaderStageFlagBits::eFragment, .module = shaderModule, .pName = "fragMain" };
	vk::PipelineShaderStageCreateInfo shaderStages[] = { vertShaderStageInfo, fragShaderStageInfo };

	auto                                     bindingDescription = Vertex::getBindingDescription();
	auto                                     attributeDescriptions = Vertex::getAttributeDescriptions();
	vk::PipelineVertexInputStateCreateInfo   vertexInputInfo{ .vertexBindingDescriptionCount = 1,
		.pVertexBindingDescriptions = &bindingDescription,
		.vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size()),
		.pVertexAttributeDescriptions = attributeDescriptions.data() };
	vk::PipelineInputAssemblyStateCreateInfo inputAssembly{ .topology = vk::PrimitiveTopology::eTriangleList };
	vk::PipelineViewportStateCreateInfo      viewportState{ .viewportCount = 1, .scissorCount = 1 };

	vk::PipelineRasterizationStateCreateInfo rasterizer{ .depthClampEnable = vk::False,
		.rasterizerDiscardEnable = vk::False,
		.polygonMode = vk::PolygonMode::eFill,
		.cullMode = vk::CullModeFlagBits::eBack,
		.frontFace = vk::FrontFace::eCounterClockwise,
		.depthBiasEnable = vk::False,
		.lineWidth = 1.0f };

	vk::PipelineMultisampleStateCreateInfo multisampling{ .rasterizationSamples = msaaSamples,.sampleShadingEnable = vk::True };

	vk::PipelineDepthStencilStateCreateInfo depthStencil{
		.depthTestEnable = vk::True,
		.depthWriteEnable = vk::True,
		.depthCompareOp = vk::CompareOp::eLess,
		.depthBoundsTestEnable = vk::False,
		.stencilTestEnable = vk::False };
	vk::PipelineColorBlendAttachmentState colorBlendAttachment{
		.blendEnable = vk::False,
		.colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA };

	vk::PipelineColorBlendStateCreateInfo colorBlending{
		.logicOpEnable = vk::False, .logicOp = vk::LogicOp::eCopy, .attachmentCount = 1, .pAttachments = &colorBlendAttachment };

	std::vector<vk::DynamicState>      dynamicStates = { vk::DynamicState::eViewport, vk::DynamicState::eScissor };
	vk::PipelineDynamicStateCreateInfo dynamicState{ .dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()), .pDynamicStates = dynamicStates.data() };

	for (const auto& descriptorSetLayout : descriptorSetLayouts)
	{
		realLayouts.push_back(descriptorSetLayout);
	}
	vk::PushConstantRange pushRange{
	.stageFlags = vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment,
	.offset = 0,
	.size = PCONST_SIZE };
	vk::PipelineLayoutCreateInfo pipelineLayoutInfo{ .setLayoutCount = static_cast<uint32_t>(realLayouts.size()), .pSetLayouts = realLayouts.data(), .pushConstantRangeCount = 1, .pPushConstantRanges = &pushRange };
	pipelineLayout = vk::raii::PipelineLayout(device, pipelineLayoutInfo);

	vk::Format depthFormat = findDepthFormat();
	vk::StructureChain<vk::GraphicsPipelineCreateInfo, vk::PipelineRenderingCreateInfo> pipelineCreateInfoChain = {
		{.stageCount = 2,
			.pStages = shaderStages,
			.pVertexInputState = &vertexInputInfo,
			.pInputAssemblyState = &inputAssembly,
			.pViewportState = &viewportState,
			.pRasterizationState = &rasterizer,
			.pMultisampleState = &multisampling,
			.pDepthStencilState = &depthStencil,
			.pColorBlendState = &colorBlending,
			.pDynamicState = &dynamicState,
			.layout = pipelineLayout,
			.renderPass = nullptr},
		{.colorAttachmentCount = 1, .pColorAttachmentFormats = &swapChainSurfaceFormat.format, .depthAttachmentFormat = depthFormat} };

	graphicsPipeline = vk::raii::Pipeline(device, nullptr, pipelineCreateInfoChain.get<vk::GraphicsPipelineCreateInfo>());


	createPostPipeline();
}

void VulkanApp::createCommandPool()
{
	vk::CommandPoolCreateInfo poolInfo{ .flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
		.queueFamilyIndex = queueIndex };
	buffers.Init(device, queueIndex);
}

void VulkanApp::createDepthResources()
{
	vk::Format depthFormat = findDepthFormat();

	std::tie(depthImage, depthImageMemory) = createImage(swapChainExtent.width,
	                                                     swapChainExtent.height,
	                                                     1,
	                                                     msaaSamples,
	                                                     depthFormat,
	                                                     vk::ImageTiling::eOptimal,
	                                                     vk::ImageUsageFlagBits::eDepthStencilAttachment,
	                                                     vk::MemoryPropertyFlagBits::eDeviceLocal);
	depthImageView = createImageView(depthImage, depthFormat, vk::ImageAspectFlagBits::eDepth, 1);
}

void VulkanApp::createColorResources()
{

	std::tie(colorImage, colorImageMemory) = createImage(swapChainExtent.width, swapChainExtent.height, 1,
		msaaSamples, swapChainSurfaceFormat.format, vk::ImageTiling::eOptimal,
		vk::ImageUsageFlagBits::eTransientAttachment | vk::ImageUsageFlagBits::eColorAttachment,
		vk::MemoryPropertyFlagBits::eDeviceLocal);
	colorImageView = createImageView(colorImage, swapChainSurfaceFormat.format, vk::ImageAspectFlagBits::eColor, 1);


	std::tie(hdrImage, hdrImageMemory) = createImage(swapChainExtent.width, swapChainExtent.height, 1,
		vk::SampleCountFlagBits::e1, swapChainSurfaceFormat.format, vk::ImageTiling::eOptimal,
		vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled,
		vk::MemoryPropertyFlagBits::eDeviceLocal);
	hdrImageView = createImageView(hdrImage, swapChainSurfaceFormat.format, vk::ImageAspectFlagBits::eColor, 1);


}

vk::Format VulkanApp::findSupportedFormat(const std::vector<vk::Format>& candidates,
	vk::ImageTiling tiling, vk::FormatFeatureFlags features) const
{
	for (const auto format : candidates)
	{
		vk::FormatProperties props = physicalDevice.getFormatProperties(format);
		if (((tiling == vk::ImageTiling::eLinear) && ((props.linearTilingFeatures & features) == features)) ||
			((tiling == vk::ImageTiling::eOptimal) && ((props.optimalTilingFeatures & features) == features)))
		{
			return format;
		}
	}

	throw std::runtime_error("failed to find supported format!");
}

vk::Format VulkanApp::findDepthFormat() const
{
	return findSupportedFormat({ vk::Format::eD32Sfloat, vk::Format::eD32SfloatS8Uint, vk::Format::eD24UnormS8Uint },
	                           vk::ImageTiling::eOptimal,
	                           vk::FormatFeatureFlagBits::eDepthStencilAttachment);
}

void VulkanApp::generateMipmaps(vk::raii::CommandBuffer& commandBuffer, vk::raii::Image& image,
	vk::Format imageFormat, int32_t texWidth, int32_t texHeight, uint32_t mipLevels)
{
	// Check if image format supports linear blitting
	vk::FormatProperties formatProperties = physicalDevice.getFormatProperties(imageFormat);
	if (!(formatProperties.optimalTilingFeatures & vk::FormatFeatureFlagBits::eSampledImageFilterLinear))
	{
		throw std::runtime_error("texture image format does not support linear blitting!");
	}

	vk::ImageMemoryBarrier barrier = { .srcAccessMask = vk::AccessFlagBits::eTransferWrite,
		.dstAccessMask = vk::AccessFlagBits::eTransferRead,
		.oldLayout = vk::ImageLayout::eTransferDstOptimal,
		.newLayout = vk::ImageLayout::eTransferSrcOptimal,
		.srcQueueFamilyIndex = vk::QueueFamilyIgnored,
		.dstQueueFamilyIndex = vk::QueueFamilyIgnored,
		.image = image,
		.subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eColor, .levelCount = 1, .layerCount = 1} };

	int32_t mipWidth = texWidth;
	int32_t mipHeight = texHeight;

	for (uint32_t i = 1; i < mipLevels; i++)
	{
		barrier.subresourceRange.baseMipLevel = i - 1;
		barrier.oldLayout = vk::ImageLayout::eTransferDstOptimal;
		barrier.newLayout = vk::ImageLayout::eTransferSrcOptimal;
		barrier.srcAccessMask = vk::AccessFlagBits::eTransferWrite;
		barrier.dstAccessMask = vk::AccessFlagBits::eTransferRead;

		commandBuffer.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer, vk::PipelineStageFlagBits::eTransfer, {}, {}, {}, barrier);

		vk::ImageBlit blit = { .srcSubresource = {.aspectMask = vk::ImageAspectFlagBits::eColor, .mipLevel = i - 1, .layerCount = 1},
			.srcOffsets = std::array<vk::Offset3D, 2>({{}, {mipWidth, mipHeight, 1}}),
			.dstSubresource = {.aspectMask = vk::ImageAspectFlagBits::eColor, .mipLevel = i, .layerCount = 1},
			.dstOffsets = std::array<vk::Offset3D, 2>({{}, {1 < mipWidth ? mipWidth / 2 : 1, 1 < mipHeight ? mipHeight / 2 : 1, 1}}) };

		commandBuffer.blitImage(image, vk::ImageLayout::eTransferSrcOptimal, image, vk::ImageLayout::eTransferDstOptimal, blit, vk::Filter::eLinear);

		barrier.oldLayout = vk::ImageLayout::eTransferSrcOptimal;
		barrier.newLayout = vk::ImageLayout::eShaderReadOnlyOptimal;
		barrier.srcAccessMask = vk::AccessFlagBits::eTransferRead;
		barrier.dstAccessMask = vk::AccessFlagBits::eShaderRead;

		commandBuffer.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer, vk::PipelineStageFlagBits::eFragmentShader, {}, {}, {}, barrier);

		if (1 < mipWidth)
		{
			mipWidth /= 2;
		}
		if (1 < mipHeight)
		{
			mipHeight /= 2;
		}
	}

	barrier.subresourceRange.baseMipLevel = mipLevels - 1;
	barrier.oldLayout = vk::ImageLayout::eTransferDstOptimal;
	barrier.newLayout = vk::ImageLayout::eShaderReadOnlyOptimal;
	barrier.srcAccessMask = vk::AccessFlagBits::eTransferWrite;
	barrier.dstAccessMask = vk::AccessFlagBits::eShaderRead;

	commandBuffer.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer, vk::PipelineStageFlagBits::eFragmentShader, {}, {}, {}, barrier);
}

void VulkanApp::createTextureSampler()
{
	vk::PhysicalDeviceProperties properties = physicalDevice.getProperties();
	vk::SamplerCreateInfo        samplerInfo{
		.magFilter = vk::Filter::eLinear,
		.minFilter = vk::Filter::eLinear,
		.mipmapMode = vk::SamplerMipmapMode::eLinear,
		.addressModeU = vk::SamplerAddressMode::eRepeat,
		.addressModeV = vk::SamplerAddressMode::eRepeat,
		.addressModeW = vk::SamplerAddressMode::eRepeat,
		.mipLodBias = 0.0f,
		.anisotropyEnable = vk::True,
		.maxAnisotropy = properties.limits.maxSamplerAnisotropy,
		.compareEnable = vk::False,
		.compareOp = vk::CompareOp::eAlways,
		.minLod = 0.0f,
		.maxLod = vk::LodClampNone };
	textureSampler = vk::raii::Sampler(device, samplerInfo);



	vk::PhysicalDeviceProperties properties2 = physicalDevice.getProperties();
	vk::SamplerCreateInfo        samplerInfo2{
		.magFilter = vk::Filter::eLinear,
		.minFilter = vk::Filter::eLinear,
		.mipmapMode = vk::SamplerMipmapMode::eLinear,
		.addressModeU = vk::SamplerAddressMode::eClampToEdge,
		.addressModeV = vk::SamplerAddressMode::eClampToEdge,
		.addressModeW = vk::SamplerAddressMode::eClampToEdge,
		.mipLodBias = 0.0f,
		.anisotropyEnable = vk::True,
		.maxAnisotropy = properties.limits.maxSamplerAnisotropy,
		.compareEnable = vk::False,
		.compareOp = vk::CompareOp::eAlways,
		.minLod = 0.0f,
		.maxLod = vk::LodClampNone };
	postProcessSampler = vk::raii::Sampler(device, samplerInfo);

}

vk::raii::ImageView VulkanApp::createImageView(vk::Image const& image, vk::Format format,
	vk::ImageAspectFlags aspectFlags, uint32_t mipLevels) const
{
	vk::ImageViewCreateInfo viewInfo{
		.image = image,
		.viewType = vk::ImageViewType::e2D,
		.format = format,
		.subresourceRange = {.aspectMask = aspectFlags, .baseMipLevel = 0, .levelCount = mipLevels, .baseArrayLayer = 0, .layerCount = 1} };
	return vk::raii::ImageView(device, viewInfo);
}

std::pair<vk::raii::Image, vk::raii::DeviceMemory> VulkanApp::createImage(uint32_t width,
	uint32_t height, uint32_t mipLevels, vk::SampleCountFlagBits numSamples, vk::Format format, vk::ImageTiling tiling,
	vk::ImageUsageFlags usage, vk::MemoryPropertyFlags properties)
{
	vk::ImageCreateInfo imageInfo{ .imageType = vk::ImageType::e2D,
		.format = format,
		.extent = {width, height, 1},
		.mipLevels = mipLevels,
		.arrayLayers = 1,
		.samples = numSamples,
		.tiling = tiling,
		.usage = usage,
		.sharingMode = vk::SharingMode::eExclusive,
		.initialLayout = vk::ImageLayout::eUndefined };

	vk::raii::Image image = vk::raii::Image(device, imageInfo);

	vk::MemoryRequirements memRequirements = image.getMemoryRequirements();
	vk::MemoryAllocateInfo allocInfo{ .allocationSize = memRequirements.size,
		.memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties) };
	vk::raii::DeviceMemory imageMemory = vk::raii::DeviceMemory(device, allocInfo);
	image.bindMemory(imageMemory, 0);

	return { std::move(image), std::move(imageMemory) };
}

void VulkanApp::transitionImageLayout(vk::raii::CommandBuffer& commandBuffer,
	vk::raii::Image const& image, vk::ImageLayout oldLayout, vk::ImageLayout newLayout, uint32_t mipLevels)
{
	vk::ImageMemoryBarrier barrier{ .oldLayout = oldLayout,
		.newLayout = newLayout,
		.srcQueueFamilyIndex = vk::QueueFamilyIgnored,
		.dstQueueFamilyIndex = vk::QueueFamilyIgnored,
		.image = image,
		.subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eColor, .levelCount = mipLevels, .layerCount = 1} };

	vk::PipelineStageFlags sourceStage;
	vk::PipelineStageFlags destinationStage;

	if (oldLayout == vk::ImageLayout::eUndefined && newLayout == vk::ImageLayout::eTransferDstOptimal)
	{
		barrier.srcAccessMask = {};
		barrier.dstAccessMask = vk::AccessFlagBits::eTransferWrite;

		sourceStage = vk::PipelineStageFlagBits::eTopOfPipe;
		destinationStage = vk::PipelineStageFlagBits::eTransfer;
	}
	else if (oldLayout == vk::ImageLayout::eTransferDstOptimal && newLayout == vk::ImageLayout::eShaderReadOnlyOptimal)
	{
		barrier.srcAccessMask = vk::AccessFlagBits::eTransferWrite;
		barrier.dstAccessMask = vk::AccessFlagBits::eShaderRead;

		sourceStage = vk::PipelineStageFlagBits::eTransfer;
		destinationStage = vk::PipelineStageFlagBits::eFragmentShader;
	}
	else
	{
		throw std::invalid_argument("unsupported layout transition!");
	}
	commandBuffer.pipelineBarrier(sourceStage, destinationStage, {}, {}, {}, barrier);
}

void VulkanApp::copyBufferToImage(vk::raii::CommandBuffer& commandBuffer, const vk::raii::Buffer& buffer,
	vk::raii::Image& image, uint32_t width, uint32_t height)
{
	vk::BufferImageCopy region{ .bufferOffset = 0,
		.bufferRowLength = 0,
		.bufferImageHeight = 0,
		.imageSubresource = {.aspectMask = vk::ImageAspectFlagBits::eColor, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1},
		.imageOffset = {0, 0, 0},
		.imageExtent = {width, height, 1} };
	commandBuffer.copyBufferToImage(buffer, image, vk::ImageLayout::eTransferDstOptimal, region);
}

std::pair<vk::raii::Buffer, vk::raii::DeviceMemory> VulkanApp::createBuffer(vk::DeviceSize size,
	vk::BufferUsageFlags usage, vk::MemoryPropertyFlags properties)
{
	vk::BufferCreateInfo   bufferInfo{ .size = size, .usage = usage, .sharingMode = vk::SharingMode::eExclusive };
	vk::raii::Buffer       buffer = vk::raii::Buffer(device, bufferInfo);
	vk::MemoryRequirements memRequirements = buffer.getMemoryRequirements();
	vk::MemoryAllocateInfo allocInfo{ .allocationSize = memRequirements.size, .memoryTypeIndex = findMemoryType(memRequirements.memoryTypeBits, properties) };
	vk::raii::DeviceMemory bufferMemory = vk::raii::DeviceMemory(device, allocInfo);
	buffer.bindMemory(*bufferMemory, 0);
	return { std::move(buffer), std::move(bufferMemory) };
}

void VulkanApp::createUniformBuffers()
{
	for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
	{
		vk::DeviceSize bufferSize =CDATA_SIZE;
		auto [buffer, bufferMem] = createBuffer(
			bufferSize, vk::BufferUsageFlagBits::eUniformBuffer, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
		uniformBuffers.emplace_back(std::move(buffer));
		uniformBuffersMemory.emplace_back(std::move(bufferMem));
		uniformBuffersMapped.emplace_back(uniformBuffersMemory.back().mapMemory(0, bufferSize));

		vk::DeviceSize lBufferSize =LDATA_SIZE * MAX_LIGHTS;
		auto [Lbuffer, LbufferMem] = createBuffer(
			lBufferSize, vk::BufferUsageFlagBits::eStorageBuffer | vk::BufferUsageFlagBits::eTransferDst , vk::MemoryPropertyFlagBits::eDeviceLocal);
		lightStorageBuffers.emplace_back(std::move(Lbuffer));
		lightStorageBuffersMemory.emplace_back(std::move(LbufferMem));
	}
}

void VulkanApp::createDescriptorPool()
{
	static constexpr  std::size_t maxResources = 500;
	std::array<vk::DescriptorPoolSize, 3> poolSize{ {{.type = vk::DescriptorType::eUniformBuffer, .descriptorCount = MAX_FRAMES_IN_FLIGHT},
		{.type = vk::DescriptorType::eCombinedImageSampler, .descriptorCount = maxResources - (MAX_FRAMES_IN_FLIGHT * 2) },
		{.type = vk::DescriptorType::eStorageBuffer, .descriptorCount = MAX_FRAMES_IN_FLIGHT} } };



	vk::DescriptorPoolCreateInfo          poolInfo{ .flags = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
		.maxSets = maxResources,
		.poolSizeCount = static_cast<uint32_t>(poolSize.size()),
		.pPoolSizes = poolSize.data() };



	descriptorPool = vk::raii::DescriptorPool(device, poolInfo);
}

void VulkanApp::createDescriptorSets()
{
	std::vector<vk::DescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT, descriptorSetLayouts[0]);
	vk::DescriptorSetAllocateInfo        allocInfo{
		.descriptorPool = descriptorPool,
		.descriptorSetCount = static_cast<std::uint32_t>(layouts.size()),
		.pSetLayouts = &*layouts.data() };

	camDescriptorSets = device.allocateDescriptorSets(allocInfo);

	std::vector<vk::DescriptorSetLayout> lightLayouts(MAX_FRAMES_IN_FLIGHT, descriptorSetLayouts[1]);
	vk::DescriptorSetAllocateInfo        lightAllocInfo{
		.descriptorPool = descriptorPool,
		.descriptorSetCount = static_cast<std::uint32_t>(lightLayouts.size()),
		.pSetLayouts = &*lightLayouts.data() };

	lightDescriptorSets = device.allocateDescriptorSets(lightAllocInfo);


	for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
	{
		vk::DescriptorBufferInfo bufferInfo{ .buffer = uniformBuffers[i], .offset = 0, .range = CDATA_SIZE};
		vk::DescriptorBufferInfo lightBufferInfo{ .buffer = lightStorageBuffers[i], .offset = 0, .range = LDATA_SIZE * MAX_LIGHTS };

		std::array<vk::WriteDescriptorSet, 2> descriptorWrites{ {{
			.dstSet = camDescriptorSets[i],
			.dstBinding = 0,
			.dstArrayElement = 0,
			.descriptorCount = 1,
			.descriptorType = vk::DescriptorType::eUniformBuffer,
			.pBufferInfo = &bufferInfo },{
	  		.dstSet = lightDescriptorSets[i],
			.dstBinding = 0,
			.dstArrayElement = 0,
			.descriptorCount = 1,
			.descriptorType = vk::DescriptorType::eStorageBuffer,
			.pBufferInfo = &lightBufferInfo }} };
		device.updateDescriptorSets(descriptorWrites, {});
	}


}

vk::raii::CommandBuffer& VulkanApp::beginSingleTimeCommands()
{
	auto& cBuffer = buffers.Acquire();
	cBuffer.begin({});
	return cBuffer;
}

void VulkanApp::endSingleTimeCommands(const vk::raii::CommandBuffer& cBuffer)
{
	cBuffer.end();
	vk::SubmitInfo submitInfo{ .commandBufferCount = 1, .pCommandBuffers = &*cBuffer };
	device.resetFences(*buffers.GetFence(cBuffer));
	queue.submit(submitInfo, *buffers.GetFence(cBuffer));
	auto fenceResult = device.waitForFences(*buffers.GetFence(cBuffer), vk::True, UINT64_MAX);
	if (fenceResult != vk::Result::eSuccess)
	{
		throw std::runtime_error("failed to wait for fence!");
	}
	buffers.Release(cBuffer);
}

void VulkanApp::copyBuffer(vk::raii::Buffer& srcBuffer, vk::raii::Buffer& dstBuffer, vk::DeviceSize size)
{
	vk::raii::CommandBuffer& commandCopyBuffer = beginSingleTimeCommands();
	commandCopyBuffer.copyBuffer(*srcBuffer, *dstBuffer, vk::BufferCopy{ .size = size });
	endSingleTimeCommands(commandCopyBuffer);
}
uint32_t VulkanApp::findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties)
{
	vk::PhysicalDeviceMemoryProperties memProperties = physicalDevice.getMemoryProperties();

	for (uint32_t i = 0; i < memProperties.memoryTypeCount; i++)
	{
		if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & properties) == properties)
		{
			return i;
		}
	}

	throw std::runtime_error("failed to find suitable memory type!");
}

void VulkanApp::createCommandBuffers()
{
	buffers.Clear();
	vk::CommandBufferAllocateInfo allocInfo{ .commandPool = buffers.GetPool(), .level = vk::CommandBufferLevel::ePrimary, .commandBufferCount = MAX_FRAMES_IN_FLIGHT };

}

void VulkanApp::recordCommandBuffer(vk::raii::CommandBuffer& commandBuffer, std::uint32_t imageIndex, const glm::vec4& clearColor_)
{


	// Before starting rendering, transition the swapchain image to vk::ImageLayout::eColorAttachmentOptimal
	transition_image_layout(commandBuffer,
	                        swapChainImages[imageIndex],
	                        vk::ImageLayout::eUndefined,
	                        vk::ImageLayout::eColorAttachmentOptimal,
	                        {},                                                        // srcAccessMask (no need to wait for previous operations)
	                        vk::AccessFlagBits2::eColorAttachmentWrite,                // dstAccessMask
	                        vk::PipelineStageFlagBits2::eColorAttachmentOutput,        // srcStage
	                        vk::PipelineStageFlagBits2::eColorAttachmentOutput,        // dstStage
	                        vk::ImageAspectFlagBits::eColor);

	// Transition the multisampled color image to vk::ImageLayout::eColorAttachmentOptimal
	transition_image_layout(commandBuffer,
	                        *colorImage,
	                        vk::ImageLayout::eUndefined,
	                        vk::ImageLayout::eColorAttachmentOptimal,
	                        vk::AccessFlagBits2::eColorAttachmentWrite,
	                        vk::AccessFlagBits2::eColorAttachmentWrite,
	                        vk::PipelineStageFlagBits2::eColorAttachmentOutput,
	                        vk::PipelineStageFlagBits2::eColorAttachmentOutput,
	                        vk::ImageAspectFlagBits::eColor);


	transition_image_layout(commandBuffer, *hdrImage,
		vk::ImageLayout::eUndefined, vk::ImageLayout::eColorAttachmentOptimal,
		{}, vk::AccessFlagBits2::eColorAttachmentWrite,
		vk::PipelineStageFlagBits2::eFragmentShader | vk::PipelineStageFlagBits2::eColorAttachmentOutput,
		vk::PipelineStageFlagBits2::eColorAttachmentOutput,
		vk::ImageAspectFlagBits::eColor);

	// Transition depth image to depth attachment optimal layout
	transition_image_layout(commandBuffer,
	                        *depthImage,
	                        vk::ImageLayout::eUndefined,
	                        vk::ImageLayout::eDepthAttachmentOptimal,
	                        vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
	                        vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
	                        vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
	                        vk::PipelineStageFlagBits2::eEarlyFragmentTests | vk::PipelineStageFlagBits2::eLateFragmentTests,
	                        vk::ImageAspectFlagBits::eDepth);

	vk::ClearValue clearColor{ vk::ClearColorValue{ std::array<float, 4>{clearColor_.r, clearColor_.g,clearColor_.b, clearColor_.a} } };
	vk::ClearValue clearDepth{
		.depthStencil = vk::ClearDepthStencilValue{
			.depth = 1.0f,
			.stencil = 0
		}
	};
	vk::RenderingAttachmentInfo colorAttachment;
	if (msaaSamples == vk::SampleCountFlagBits::e1)
	{
		colorAttachment = {
			.imageView =hdrImageView,
			.imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
			.resolveMode = vk::ResolveModeFlagBits::eNone,
			.loadOp = vk::AttachmentLoadOp::eClear,
			.storeOp = vk::AttachmentStoreOp::eStore,
			.clearValue = clearColor };
	}
	else
	{
		colorAttachment = {
			.imageView = colorImageView,
			.imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
			.resolveMode = vk::ResolveModeFlagBits::eAverage,
			.resolveImageView = hdrImageView,
			.resolveImageLayout = vk::ImageLayout::eColorAttachmentOptimal,
			.loadOp = vk::AttachmentLoadOp::eClear,
			.storeOp = vk::AttachmentStoreOp::eStore,
			.clearValue = clearColor };
	}
	// Color attachment (multisampled) with resolve attachment


	// Depth attachment
	vk::RenderingAttachmentInfo depthAttachment = {
		.imageView = depthImageView,
		.imageLayout = vk::ImageLayout::eDepthAttachmentOptimal,
		.loadOp = vk::AttachmentLoadOp::eClear,
		.storeOp = vk::AttachmentStoreOp::eDontCare,
		.clearValue = clearDepth };

	vk::RenderingInfo renderingInfo = {
		.renderArea = {.offset = {0, 0}, .extent = swapChainExtent},
		.layerCount = 1,
		.colorAttachmentCount = 1,
		.pColorAttachments = &colorAttachment,
		.pDepthAttachment = &depthAttachment };

	commandBuffer.beginRendering(renderingInfo);
	commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, *graphicsPipeline);
	// Negative height flips Y for Vulkan; see Uniform buffers.
	commandBuffer.setViewport(0, vk::Viewport(0.0f, static_cast<float>(swapChainExtent.height), static_cast<float>(swapChainExtent.width), -static_cast<float>(swapChainExtent.height), 0.0f, 1.0f));
	commandBuffer.setScissor(0, vk::Rect2D(vk::Offset2D(0, 0), swapChainExtent));
	commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, pipelineLayout, 1, *lightDescriptorSets[frameIndex], nullptr);
	commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, pipelineLayout, 0, *camDescriptorSets[frameIndex], nullptr);



	for (std::size_t i = 0 ; i < m_meshes.size() ; ++i)
	{
		PushData push
		{
			.model = m_models[i],
			.lightCount = lightCount,
			.activeTemp = mode == 2 ? 1 : 0
		};
		for (auto& subMesh : m_meshes[i]->subMeshes)
		{
			push.emissiveFactor = subMesh.mat.emissiveFactor;
			push.temp = subMesh.mat.temp;
			commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, pipelineLayout, 2, subMesh.mat.albedoMap == nullptr ? *albedo->m_set : subMesh.mat.albedoMap->m_set, nullptr);
			commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, pipelineLayout, 3, subMesh.mat.normalMap == nullptr ? *normal->m_set : subMesh.mat.normalMap->m_set, nullptr);
			commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, pipelineLayout, 4, subMesh.mat.ormMap == nullptr ? *orm->m_set : subMesh.mat.ormMap->m_set, nullptr);
			commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, pipelineLayout, 5, subMesh.mat.emissiveMap == nullptr ? *emissive->m_set : subMesh.mat.emissiveMap->m_set, nullptr);
		
			commandBuffer.pushConstants(pipelineLayout, vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment, 0, PCONST_SIZE, &push);
			commandBuffer.bindVertexBuffers(0, *subMesh.vertexBuffer, { 0 });
			commandBuffer.bindIndexBuffer(*subMesh.indexBuffer, 0, vk::IndexTypeValue<decltype(subMesh.indices)::value_type>::value);
			commandBuffer.drawIndexed(static_cast<uint32_t>(subMesh.indexBufferSize), 1, 0, 0, 0);
		}
	}

	commandBuffer.endRendering();

	transition_image_layout(commandBuffer, *hdrImage,
		vk::ImageLayout::eColorAttachmentOptimal, vk::ImageLayout::eShaderReadOnlyOptimal,
		vk::AccessFlagBits2::eColorAttachmentWrite, vk::AccessFlagBits2::eShaderSampledRead,
		vk::PipelineStageFlagBits2::eColorAttachmentOutput, vk::PipelineStageFlagBits2::eFragmentShader,
		vk::ImageAspectFlagBits::eColor);

	
	vk::RenderingAttachmentInfo postAttachment{
		.imageView = swapChainImageViews[imageIndex],
		.imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
		.loadOp = vk::AttachmentLoadOp::eDontCare,
		.storeOp = vk::AttachmentStoreOp::eStore };
	vk::RenderingInfo postInfo{
		.renderArea = {.offset = {0, 0}, .extent = swapChainExtent},
		.layerCount = 1,
		.colorAttachmentCount = 1,
		.pColorAttachments = &postAttachment };

	commandBuffer.beginRendering(postInfo);
	commandBuffer.bindPipeline(vk::PipelineBindPoint::eGraphics, *postPipeline);
	commandBuffer.setViewport(0, vk::Viewport(0.0f, 0.0f, float(swapChainExtent.width), float(swapChainExtent.height), 0.0f, 1.0f));
	commandBuffer.setScissor(0, vk::Rect2D({ 0, 0 }, swapChainExtent));
	commandBuffer.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *postPipelineLayout, 0, *hdrDescriptorSet, nullptr);

	static const auto startTime = std::chrono::steady_clock::now();
	PostPushData post{
		.time = std::chrono::duration<float>(std::chrono::steady_clock::now() - startTime).count(),
		.gain = nvGain,
		.aspect = float(swapChainExtent.width) / float(swapChainExtent.height),
		.mode = mode };
	commandBuffer.pushConstants<PostPushData>(*postPipelineLayout, vk::ShaderStageFlagBits::eFragment, 0, post);
	commandBuffer.draw(3, 1, 0, 0);
	commandBuffer.endRendering();


	// After rendering, transition the swapchain image to vk::ImageLayout::ePresentSrcKHR
	transition_image_layout(commandBuffer,
	                        swapChainImages[imageIndex],
	                        vk::ImageLayout::eColorAttachmentOptimal,
	                        vk::ImageLayout::ePresentSrcKHR,
	                        vk::AccessFlagBits2::eColorAttachmentWrite,                // srcAccessMask
	                        {},                                                        // dstAccessMask
	                        vk::PipelineStageFlagBits2::eColorAttachmentOutput,        // srcStage
	                        vk::PipelineStageFlagBits2::eBottomOfPipe,                 // dstStage
	                        vk::ImageAspectFlagBits::eColor);
	commandBuffer.end();
}

void VulkanApp::transition_image_layout(vk::raii::CommandBuffer& commandBuffer, vk::Image image,
	vk::ImageLayout old_layout, vk::ImageLayout new_layout, vk::AccessFlags2 src_access_mask,
	vk::AccessFlags2 dst_access_mask, vk::PipelineStageFlags2 src_stage_mask, vk::PipelineStageFlags2 dst_stage_mask,
	vk::ImageAspectFlags image_aspect_flags)
{
	vk::ImageMemoryBarrier2 barrier = {
		.srcStageMask = src_stage_mask,
		.srcAccessMask = src_access_mask,
		.dstStageMask = dst_stage_mask,
		.dstAccessMask = dst_access_mask,
		.oldLayout = old_layout,
		.newLayout = new_layout,
		.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
		.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
		.image = image,
		.subresourceRange = {
			.aspectMask = image_aspect_flags,
			.baseMipLevel = 0,
			.levelCount = 1,
			.baseArrayLayer = 0,
			.layerCount = 1} };
	vk::DependencyInfo dependency_info = {
		.dependencyFlags = {},
		.imageMemoryBarrierCount = 1,
		.pImageMemoryBarriers = &barrier };
	commandBuffer.pipelineBarrier2(dependency_info);
}

void VulkanApp::createSyncObjects()
{
	assert(presentCompleteSemaphores.empty() && renderFinishedSemaphores.empty() && inFlightFences.empty());

	for (size_t i = 0; i < swapChainImages.size(); i++)
	{
		renderFinishedSemaphores.emplace_back(device, vk::SemaphoreCreateInfo());
	}

	for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
	{
		presentCompleteSemaphores.emplace_back(device, vk::SemaphoreCreateInfo());
		inFlightFences.emplace_back(device, vk::FenceCreateInfo{ .flags = vk::FenceCreateFlagBits::eSignaled });
	}
}

void VulkanApp::updateUniformBuffer(uint32_t currentImage)
{
	static auto startTime = std::chrono::high_resolution_clock::now();
	float time = std::chrono::duration<float>(std::chrono::high_resolution_clock::now() - startTime).count();
	CameraData data = m_camera->GetData();
	memcpy(uniformBuffersMapped[currentImage], &data, sizeof(data));
}

void VulkanApp::drawFrame(const glm::vec4& clearColor)
{
	// Note: inFlightFences, presentCompleteSemaphores, and commandBuffers are indexed by frameIndex,
	//       while renderFinishedSemaphores is indexed by imageIndex
	auto fenceResult = device.waitForFences(*inFlightFences[frameIndex], vk::True, UINT64_MAX);
	if (fenceResult != vk::Result::eSuccess)
	{
		throw std::runtime_error("failed to wait for fence!");
	}

	auto [result, imageIndex] = swapChain.acquireNextImage(UINT64_MAX, *presentCompleteSemaphores[frameIndex], nullptr);

	// Due to VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS being defined, eErrorOutOfDateKHR can be checked as a result
	// here and does not need to be caught by an exception.
	if (result == vk::Result::eErrorOutOfDateKHR)
	{
		recreateSwapChain();
		return;
	}
	// On other success codes than eSuccess and eSuboptimalKHR we just throw an exception.
	// On any error code, aquireNextImage already threw an exception.
	if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR)
	{
		assert(result == vk::Result::eTimeout || result == vk::Result::eNotReady);
		throw std::runtime_error("failed to acquire swap chain image!");
	}

	auto& cmBuffer = buffers.Acquire();

	fenceResult = device.waitForFences(*buffers.GetFence(cmBuffer), vk::True, UINT64_MAX);
	if (fenceResult != vk::Result::eSuccess)
	{
		throw std::runtime_error("failed to wait for fence!");
	}
	cmBuffer.reset();

	clearMemoryBuffer[frameIndex].clear();
	clearMemoryBufferM[frameIndex].clear();
	cmBuffer.begin({});

	updateUniformBuffer(frameIndex);

	if (!m_lights.empty())
	{
		static constexpr std::int32_t lightSize = LDATA_SIZE * MAX_LIGHTS;
		auto [b,bm] = createBuffer(lightSize, vk::BufferUsageFlagBits::eTransferSrc, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
		void* memory = bm.mapMemory(0, lightSize);
		lightCount = std::min<std::uint32_t>(m_lights.size(), MAX_LIGHTS);
		memcpy(memory, m_lights.data(), lightCount * LDATA_SIZE);
		bm.unmapMemory();
		
		cmBuffer.copyBuffer(*b, *lightStorageBuffers[frameIndex], vk::BufferCopy{ .size = lightCount * LDATA_SIZE });
		clearMemoryBuffer[frameIndex].push_back(std::move(b));
		clearMemoryBufferM[frameIndex].push_back(std::move(bm));
	}




	// Only reset the fence if we are submitting work
	device.resetFences(*inFlightFences[frameIndex]);

	
	

	recordCommandBuffer(cmBuffer, imageIndex, clearColor);

	vk::PipelineStageFlags waitDestinationStageMask(vk::PipelineStageFlagBits::eColorAttachmentOutput);
	const vk::SubmitInfo   submitInfo{ .waitSemaphoreCount = 1,
		.pWaitSemaphores = &*presentCompleteSemaphores[frameIndex],
		.pWaitDstStageMask = &waitDestinationStageMask,
		.commandBufferCount = 1,
		.pCommandBuffers = &*cmBuffer,
		.signalSemaphoreCount = 1,
		.pSignalSemaphores = &*renderFinishedSemaphores[imageIndex] };

	device.resetFences(*buffers.GetFence(cmBuffer));
	queue.submit(submitInfo, *buffers.GetFence(cmBuffer));
	queue.submit({}, *inFlightFences[frameIndex]);

	const vk::PresentInfoKHR presentInfoKHR{ .waitSemaphoreCount = 1,
		.pWaitSemaphores = &*renderFinishedSemaphores[imageIndex],
		.swapchainCount = 1,
		.pSwapchains = &*swapChain,
		.pImageIndices = &imageIndex };
	result = queue.presentKHR(presentInfoKHR);
	// Due to VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS being defined, eErrorOutOfDateKHR can be checked as a result
	// here and does not need to be caught by an exception.
	if ((result == vk::Result::eSuboptimalKHR) || (result == vk::Result::eErrorOutOfDateKHR) || framebufferResized)
	{
		framebufferResized = false;
		recreateSwapChain();
	}
	else
	{
		// There are no other success codes than eSuccess; on any error code, presentKHR already threw an exception.
		assert(result == vk::Result::eSuccess);
	}
	buffers.Release(cmBuffer);
	frameIndex = (frameIndex + 1) % MAX_FRAMES_IN_FLIGHT;
}

vk::raii::ShaderModule VulkanApp::createShaderModule(const std::vector<char>& code) const
{
	vk::ShaderModuleCreateInfo createInfo{ .codeSize = code.size(), .pCode = reinterpret_cast<const uint32_t*>(code.data()) };
	vk::raii::ShaderModule     shaderModule{ device, createInfo };

	return shaderModule;
}

uint32_t VulkanApp::chooseSwapMinImageCount(vk::SurfaceCapabilitiesKHR const& surfaceCapabilities)
{
	auto minImageCount = std::max(3u, surfaceCapabilities.minImageCount);
	if ((0 < surfaceCapabilities.maxImageCount) && (surfaceCapabilities.maxImageCount < minImageCount))
	{
		minImageCount = surfaceCapabilities.maxImageCount;
	}
	return minImageCount;
}

vk::SurfaceFormatKHR VulkanApp::chooseSwapSurfaceFormat(
	const std::vector<vk::SurfaceFormatKHR>& availableFormats)
{
	assert(!availableFormats.empty());
	const auto formatIt = std::ranges::find_if(
		availableFormats,
		[](const auto& format) { return format.format == vk::Format::eB8G8R8A8Srgb && format.colorSpace == vk::ColorSpaceKHR::eSrgbNonlinear; });
	return formatIt != availableFormats.end() ? *formatIt : availableFormats[0];
}

vk::PresentModeKHR VulkanApp::chooseSwapPresentMode(
	std::vector<vk::PresentModeKHR> const& availablePresentModes)
{
	assert(std::ranges::any_of(availablePresentModes, [](auto presentMode) { return presentMode == vk::PresentModeKHR::eFifo; }));
	return std::ranges::any_of(availablePresentModes,
	                           [](const vk::PresentModeKHR value) { return vk::PresentModeKHR::eMailbox == value; }) ?
		       vk::PresentModeKHR::eMailbox :
		       vk::PresentModeKHR::eFifo;
}

vk::Extent2D VulkanApp::chooseSwapExtent(vk::SurfaceCapabilitiesKHR const& capabilities)
{
	if (capabilities.currentExtent.width != std::numeric_limits<uint32_t>::max())
	{
		return capabilities.currentExtent;
	}
	int width, height;
	glfwGetFramebufferSize(window, &width, &height);

	return {
		std::clamp<uint32_t>(width, capabilities.minImageExtent.width, capabilities.maxImageExtent.width),
		std::clamp<uint32_t>(height, capabilities.minImageExtent.height, capabilities.maxImageExtent.height) };
}

std::vector<const char*> VulkanApp::getRequiredInstanceExtensions()
{
	uint32_t glfwExtensionCount = 0;
	auto     glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

	std::vector extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);
	if (enableValidationLayers)
	{
		extensions.push_back(vk::EXTDebugUtilsExtensionName);
	}

	return extensions;
}

vk::Bool32 VulkanApp::debugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT severity,
	vk::DebugUtilsMessageTypeFlagsEXT type, const vk::DebugUtilsMessengerCallbackDataEXT* pCallbackData, void*)
{
	if (severity == vk::DebugUtilsMessageSeverityFlagBitsEXT::eError || severity == vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning)
	{
		std::cerr << "validation layer: type " << to_string(type) << " msg: " << pCallbackData->pMessage << std::endl;
	}

	return vk::False;
}

std::vector<char> VulkanApp::readFile(const std::string& filename)
{
	std::ifstream file(filename, std::ios::ate | std::ios::binary);
	if (!file.is_open())
	{
		throw std::runtime_error("failed to open file!");
	}
	std::vector<char> buffer(file.tellg());
	file.seekg(0, std::ios::beg);
	file.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
	file.close();
	return buffer;
}

vk::SampleCountFlagBits VulkanApp::getMaxUsableSampleCount()
{
	vk::PhysicalDeviceProperties physicalDeviceProperties = physicalDevice.getProperties();

	vk::SampleCountFlags counts = physicalDeviceProperties.limits.framebufferColorSampleCounts & physicalDeviceProperties.limits.framebufferDepthSampleCounts;
	if (counts & vk::SampleCountFlagBits::e64) { return vk::SampleCountFlagBits::e64; }
	if (counts & vk::SampleCountFlagBits::e32) { return vk::SampleCountFlagBits::e32; }
	if (counts & vk::SampleCountFlagBits::e16) { return vk::SampleCountFlagBits::e16; }
	if (counts & vk::SampleCountFlagBits::e8) { return vk::SampleCountFlagBits::e8; }
	if (counts & vk::SampleCountFlagBits::e4) { return vk::SampleCountFlagBits::e4; }
	if (counts & vk::SampleCountFlagBits::e2) { return vk::SampleCountFlagBits::e2; }

	return vk::SampleCountFlagBits::e1;
}

void VulkanApp::createPostPipeline()
{
	vk::raii::ShaderModule shaderModule = createShaderModule(readFile(FilePathSystem::GetAbsoluteFilePath(SHADER_PATH_2).string()));

	vk::PipelineShaderStageCreateInfo stages[] = {
		{.stage = vk::ShaderStageFlagBits::eVertex,   .module = shaderModule, .pName = "vertMain"},
		{.stage = vk::ShaderStageFlagBits::eFragment, .module = shaderModule, .pName = "fragMain"} };

	vk::PipelineVertexInputStateCreateInfo   vertexInput{};   // aucun vertex buffer
	vk::PipelineInputAssemblyStateCreateInfo inputAssembly{ .topology = vk::PrimitiveTopology::eTriangleList };
	vk::PipelineViewportStateCreateInfo      viewportState{ .viewportCount = 1, .scissorCount = 1 };
	vk::PipelineRasterizationStateCreateInfo rasterizer{
		.polygonMode = vk::PolygonMode::eFill, .cullMode = vk::CullModeFlagBits::eNone,
		.frontFace = vk::FrontFace::eCounterClockwise, .lineWidth = 1.0f };
	vk::PipelineMultisampleStateCreateInfo   multisampling{ .rasterizationSamples = vk::SampleCountFlagBits::e1 };

	vk::PipelineColorBlendAttachmentState blendAtt{
		.blendEnable = vk::False,
		.colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG |
		vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA };
	vk::PipelineColorBlendStateCreateInfo colorBlending{ .attachmentCount = 1, .pAttachments = &blendAtt };

	std::array dynStates = { vk::DynamicState::eViewport, vk::DynamicState::eScissor };
	vk::PipelineDynamicStateCreateInfo dynamicState{
		.dynamicStateCount = static_cast<uint32_t>(dynStates.size()), .pDynamicStates = dynStates.data() };

	vk::DescriptorSetLayout setLayout = *descriptorSetLayouts[2];
	vk::PushConstantRange range{ .stageFlags = vk::ShaderStageFlagBits::eFragment, .offset = 0, .size = sizeof(PostPushData) };
	vk::PipelineLayoutCreateInfo layoutInfo{
		.setLayoutCount = 1, .pSetLayouts = &setLayout, .pushConstantRangeCount = 1, .pPushConstantRanges = &range };
	postPipelineLayout = vk::raii::PipelineLayout(device, layoutInfo);

	vk::StructureChain<vk::GraphicsPipelineCreateInfo, vk::PipelineRenderingCreateInfo> chain = {
		{.stageCount = 2, .pStages = stages,
			.pVertexInputState = &vertexInput, .pInputAssemblyState = &inputAssembly,
			.pViewportState = &viewportState, .pRasterizationState = &rasterizer,
			.pMultisampleState = &multisampling, .pColorBlendState = &colorBlending,
			.pDynamicState = &dynamicState, .layout = postPipelineLayout, .renderPass = nullptr},
		{.colorAttachmentCount = 1, .pColorAttachmentFormats = &swapChainSurfaceFormat.format} };  

	postPipeline = vk::raii::Pipeline(device, nullptr, chain.get<vk::GraphicsPipelineCreateInfo>());
}


