#pragma once
#include <filesystem>
#include "Transform.h"
#include "DEMO/GlobHeader.h"


struct CameraData;
struct LightData;
struct Camera;
struct Texture;
struct Mesh;



constexpr uint32_t WIDTH = 800;
constexpr uint32_t HEIGHT = 600;
constexpr int      MAX_FRAMES_IN_FLIGHT = 3;

const std::string  MODEL_PATH = "C:/Users/arthu/Desktop/RenderEngine/Resources/ray.obj";
const std::filesystem::path TEXTURE_PATH = "C:/Users/arthu/Desktop/RenderEngine/Resources/Textures";
const std::string SHADER_PATH = "C:/Users/arthu/Desktop/RenderEngine/Resources/Shaders/test.spv";
const std::string SHADER_PATH_2 = "C:/Users/arthu/Desktop/RenderEngine/Resources/Shaders/test_2.spv";


struct CommandsBuffers
{
public:
	void Init(vk::raii::Device& device, std::uint32_t queueIndex);

	vk::raii::CommandPool& GetPool();

	const vk::raii::CommandPool& GetPool() const;

	vk::raii::CommandBuffer& Acquire();

	vk::raii::Fence& GetFence(const vk::raii::CommandBuffer& cBuf);

	void Release(const vk::raii::CommandBuffer& cBuf);

	void Clear();

private:
	struct CommandBufferData
	{
		vk::raii::CommandBuffer commandBuffer = nullptr;
		vk::raii::Fence isGpuFree = nullptr;
		bool isCpuFree;
	};

	vk::raii::CommandPool m_pool = nullptr;
	std::unordered_map<VkCommandBuffer, CommandBufferData> m_commandBuffers;
	vk::raii::Device* m_device = nullptr;
};
static constexpr float MIN_TEMP = -20;
static constexpr float MAX_TEMP = 200;

struct PushData
{
	glm::mat4 model;
	std::int32_t lightCount = 0;
	float emissiveFactor = 1.0;
	float temp = 0.0f;
	std::int32_t activeTemp = 0;
};

enum class Mode : std::int32_t
{
	None = 0,
	Night = 1,
	Thermal = 2
};

class VulkanApp
{
public:
	VulkanApp();
	~VulkanApp();

	

public:
	std::uint32_t CreateImage(const std::filesystem::path& texturePath, vk::raii::Image& textureImage, vk::raii::DeviceMemory& textureImageMemory, vk::raii::ImageView& textureImageView, vk::Format format);
	void CreateImageDescriptor(vk::raii::DescriptorSet& descriptorSets, vk::raii::ImageView& textureImageView,bool post = false);

	template<typename T>
	void CreateVertexBuffer(const std::vector<T>& vertices, vk::raii::Buffer& buffer, vk::raii::DeviceMemory& bufferMemory)
	{
		vk::DeviceSize bufferSize = sizeof(vertices[0]) * vertices.size();

		auto [stagingBuffer, stagingBufferMemory] =
			createBuffer(bufferSize, vk::BufferUsageFlagBits::eTransferSrc, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);

		void* dataStaging = stagingBufferMemory.mapMemory(0, bufferSize);
		memcpy(dataStaging, vertices.data(), bufferSize);
		stagingBufferMemory.unmapMemory();

		std::tie(buffer, bufferMemory) =
			createBuffer(bufferSize, vk::BufferUsageFlagBits::eVertexBuffer | vk::BufferUsageFlagBits::eTransferDst, vk::MemoryPropertyFlagBits::eDeviceLocal);

		copyBuffer(stagingBuffer, buffer, bufferSize);
	}


	template<typename T>
	void CreateIndexBuffer(const std::vector<T>& indices, vk::raii::Buffer& indexBuffer, vk::raii::DeviceMemory& indexBufferMemory)
	{
		vk::DeviceSize bufferSize = sizeof(indices[0]) * indices.size();

		auto [stagingBuffer, stagingBufferMemory] =
			createBuffer(bufferSize, vk::BufferUsageFlagBits::eTransferSrc, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);

		void* data = stagingBufferMemory.mapMemory(0, bufferSize);
		memcpy(data, indices.data(), (size_t)bufferSize);
		stagingBufferMemory.unmapMemory();

		std::tie(indexBuffer, indexBufferMemory) =
			createBuffer(bufferSize, vk::BufferUsageFlagBits::eIndexBuffer | vk::BufferUsageFlagBits::eTransferDst, vk::MemoryPropertyFlagBits::eDeviceLocal);

		copyBuffer(stagingBuffer, indexBuffer, bufferSize);
	}
	void Render();
	void EndRender();
	void Register(Mesh* mesh,const glm::mat4& model);
	void Register(Camera* camera);
	void Register(const LightData& light);
	bool ShouldClose() const;
	static void PollEvent() ;

	void SwitchVision(Mode _mode)
	{
		mode = static_cast<std::int32_t>(_mode);
	}
	GLFWwindow* GetWindow()
	{
		return window;
	}
	const GLFWwindow* GetWindow() const 
	{
		return window;
	}
private:

	// data 
	std::vector<Mesh*> m_meshes;
	std::vector<glm::mat4> m_models;
	std::vector<LightData> m_lights;
	Camera* m_camera;
	std::int32_t lightCount = 0;


	GLFWwindow* window = nullptr;
	vk::raii::Context                context;
	vk::raii::Instance               instance = nullptr;
	vk::raii::DebugUtilsMessengerEXT debugMessenger = nullptr;
	vk::raii::SurfaceKHR             surface = nullptr;
	vk::raii::PhysicalDevice         physicalDevice = nullptr;
	vk::raii::Device                 device = nullptr;
	uint32_t                         queueIndex = ~0;
	vk::raii::Queue                  queue = nullptr;
	vk::raii::SwapchainKHR           swapChain = nullptr;
	std::vector<vk::Image>           swapChainImages;
	vk::SurfaceFormatKHR             swapChainSurfaceFormat;
	vk::Extent2D                     swapChainExtent;
	std::vector<vk::raii::ImageView> swapChainImageViews;

	std::vector<vk::raii::DescriptorSetLayout> descriptorSetLayouts = {};
	std::vector < vk::DescriptorSetLayout> realLayouts = {};
	vk::raii::PipelineLayout      pipelineLayout = nullptr;
	vk::raii::Pipeline            graphicsPipeline = nullptr;

	vk::raii::Image        depthImage = nullptr;
	vk::raii::DeviceMemory depthImageMemory = nullptr;
	vk::raii::ImageView    depthImageView = nullptr;

	vk::raii::Image        colorImage = nullptr;
	vk::raii::DeviceMemory colorImageMemory = nullptr;
	vk::raii::ImageView    colorImageView = nullptr;


	





	Texture* albedo = nullptr;
	Texture* normal = nullptr;
	Texture* emissive = nullptr;
	Texture* orm = nullptr;

	/*Mesh* mesh = nullptr;
	Camera* camera = nullptr;
	PushData mModel;
	std::vector<LightData> mLights = {};*/

	//vk::raii::Image        textureImage = nullptr;
	//vk::raii::DeviceMemory textureImageMemory = nullptr;
	//vk::raii::ImageView    textureImageView = nullptr;
	vk::raii::Sampler    textureSampler = nullptr;
	vk::raii::Sampler    postProcessSampler = nullptr;

	//std::vector<Vertex>    vertices;
	//std::vector<uint32_t>  indices;
	//vk::raii::Buffer       vertexBuffer = nullptr;
	//vk::raii::DeviceMemory vertexBufferMemory = nullptr;
	//vk::raii::Buffer       indexBuffer = nullptr;
	//vk::raii::DeviceMemory indexBufferMemory = nullptr;

	std::vector<vk::raii::Buffer>       uniformBuffers;
	std::vector<vk::raii::DeviceMemory> uniformBuffersMemory;
	std::vector<void*>                 uniformBuffersMapped;

	std::vector<vk::raii::Buffer>       lightStorageBuffers;
	std::vector<vk::raii::DeviceMemory> lightStorageBuffersMemory;


	std::vector<std::vector<vk::raii::Buffer>> clearMemoryBuffer = {};
	std::vector<std::vector<vk::raii::DeviceMemory>> clearMemoryBufferM = {};


	vk::raii::DescriptorPool             descriptorPool = nullptr;
	// cam
	std::vector<vk::raii::DescriptorSet> camDescriptorSets;
	// light
	std::vector < vk::raii::DescriptorSet > lightDescriptorSets;
	CommandsBuffers buffers;

	std::vector<vk::raii::Semaphore> presentCompleteSemaphores;
	std::vector<vk::raii::Semaphore> renderFinishedSemaphores;
	std::vector<vk::raii::Fence>     inFlightFences;
	uint32_t                         frameIndex = 0;
	vk::SampleCountFlagBits msaaSamples = vk::SampleCountFlagBits::e1;
	bool framebufferResized = false;

	std::vector<const char*> requiredDeviceExtension = {
		vk::KHRSwapchainExtensionName };



	vk::raii::Image          hdrImage = nullptr;
	vk::raii::DeviceMemory   hdrImageMemory = nullptr;
	vk::raii::ImageView      hdrImageView = nullptr;
	vk::raii::DescriptorSet  hdrDescriptorSet = nullptr;

	vk::raii::PipelineLayout postPipelineLayout = nullptr;
	vk::raii::Pipeline       postPipeline = nullptr;

	std::uint32_t mode = static_cast<std::int32_t>(Mode::None);  
	float         nvGain = 4.0f;
	struct PostPushData { float time; float gain; float aspect; std::uint32_t mode; };


	void initWindow();

	static void framebufferResizeCallback(GLFWwindow* window, int width, int height);

	void initVulkan();

	void mainLoop();

	void cleanupSwapChain();

	void cleanup();

	void recreateSwapChain();

	void createInstance();

	void setupDebugMessenger();

	void createSurface();

	bool isDeviceSuitable(vk::raii::PhysicalDevice const& physicalDevice);

	void pickPhysicalDevice();

	void createLogicalDevice();

	void createSwapChain();

	void createImageViews();

	void createDescriptorSetLayout();

	void createGraphicsPipeline();

	void createCommandPool();

	void createDepthResources();

	void createColorResources();

	vk::Format findSupportedFormat(const std::vector<vk::Format>& candidates, vk::ImageTiling tiling, vk::FormatFeatureFlags features) const;

	[[nodiscard]] vk::Format findDepthFormat() const;

	/*void createTextureImage()
	{
		int            texWidth, texHeight, texChannels;
		stbi_uc* pixels = stbi_load(TEXTURE_PATH.c_str(), &texWidth, &texHeight, &texChannels, STBI_rgb_alpha);
		vk::DeviceSize imageSize = texWidth * texHeight * 4;
		mipLevels = static_cast<uint32_t>(std::floor(std::log2(std::max(texWidth, texHeight)))) + 1;

		if (!pixels)
		{
			throw std::runtime_error("failed to load texture image!");
		}

		auto [stagingBuffer, stagingBufferMemory] =
			createBuffer(imageSize, vk::BufferUsageFlagBits::eTransferSrc, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);

		void* data = stagingBufferMemory.mapMemory(0, imageSize);
		memcpy(data, pixels, imageSize);
		stagingBufferMemory.unmapMemory();

		stbi_image_free(pixels);

		std::tie(textureImage, textureImageMemory) =
			createImage(texWidth,
				texHeight,
				mipLevels,
				vk::SampleCountFlagBits::e1,
				vk::Format::eR8G8B8A8Srgb,
				vk::ImageTiling::eOptimal,
				vk::ImageUsageFlagBits::eTransferSrc | vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled,
				vk::MemoryPropertyFlagBits::eDeviceLocal);

		vk::raii::CommandBuffer& commandBuffer = beginSingleTimeCommands();
		transitionImageLayout(commandBuffer, textureImage, vk::ImageLayout::eUndefined, vk::ImageLayout::eTransferDstOptimal, mipLevels);
		copyBufferToImage(commandBuffer, stagingBuffer, textureImage, static_cast<uint32_t>(texWidth), static_cast<uint32_t>(texHeight));
		generateMipmaps(commandBuffer, textureImage, vk::Format::eR8G8B8A8Srgb, texWidth, texHeight, mipLevels);
		endSingleTimeCommands(commandBuffer);
	}*/

	void generateMipmaps(vk::raii::CommandBuffer& commandBuffer,
		vk::raii::Image& image,
		vk::Format               imageFormat,
		int32_t                  texWidth,
		int32_t                  texHeight,
		uint32_t                 mipLevels);

	/*void createTextureImageView()
	{
		textureImageView = createImageView(*textureImage, vk::Format::eR8G8B8A8Srgb, vk::ImageAspectFlagBits::eColor, mipLevels);
	}*/

	void createTextureSampler();

	vk::raii::ImageView createImageView(vk::Image const& image, vk::Format format, vk::ImageAspectFlags aspectFlags, uint32_t mipLevels) const;

	std::pair<vk::raii::Image, vk::raii::DeviceMemory>
		createImage(uint32_t                width,
			uint32_t                height,
			uint32_t                mipLevels,
			vk::SampleCountFlagBits numSamples,
			vk::Format              format,
			vk::ImageTiling         tiling,
			vk::ImageUsageFlags     usage,
			vk::MemoryPropertyFlags properties);

	void transitionImageLayout(
		vk::raii::CommandBuffer& commandBuffer, vk::raii::Image const& image, vk::ImageLayout oldLayout, vk::ImageLayout newLayout, uint32_t mipLevels);

	void copyBufferToImage(vk::raii::CommandBuffer& commandBuffer, const vk::raii::Buffer& buffer, vk::raii::Image& image, uint32_t width, uint32_t height);


	std::pair<vk::raii::Buffer, vk::raii::DeviceMemory> createBuffer(vk::DeviceSize size, vk::BufferUsageFlags usage, vk::MemoryPropertyFlags properties);


	void createUniformBuffers();

	void createDescriptorPool();

	void createDescriptorSets();

	vk::raii::CommandBuffer& beginSingleTimeCommands();

	void endSingleTimeCommands(const vk::raii::CommandBuffer& cBuffer);

	void copyBuffer(vk::raii::Buffer& srcBuffer, vk::raii::Buffer& dstBuffer, vk::DeviceSize size);

	uint32_t findMemoryType(uint32_t typeFilter, vk::MemoryPropertyFlags properties);

	void createCommandBuffers();

	void recordCommandBuffer(vk::raii::CommandBuffer& commandBuffer, std::uint32_t imageIndex);

	void transition_image_layout(vk::raii::CommandBuffer& commandBuffer,
	                             vk::Image               image,
	                             vk::ImageLayout         old_layout,
	                             vk::ImageLayout         new_layout,
	                             vk::AccessFlags2        src_access_mask,
	                             vk::AccessFlags2        dst_access_mask,
	                             vk::PipelineStageFlags2 src_stage_mask,
	                             vk::PipelineStageFlags2 dst_stage_mask,
	                             vk::ImageAspectFlags    image_aspect_flags);

	void createSyncObjects();

	void updateUniformBuffer(uint32_t currentImage);

	void drawFrame();

	[[nodiscard]] vk::raii::ShaderModule createShaderModule(const std::vector<char>& code) const;

	static uint32_t chooseSwapMinImageCount(vk::SurfaceCapabilitiesKHR const& surfaceCapabilities);

	static vk::SurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<vk::SurfaceFormatKHR>& availableFormats);

	static vk::PresentModeKHR chooseSwapPresentMode(std::vector<vk::PresentModeKHR> const& availablePresentModes);

	vk::Extent2D chooseSwapExtent(vk::SurfaceCapabilitiesKHR const& capabilities);

	[[nodiscard]] std::vector<const char*> getRequiredInstanceExtensions();

	static VKAPI_ATTR vk::Bool32 VKAPI_CALL debugCallback(vk::DebugUtilsMessageSeverityFlagBitsEXT      severity,
	                                                      vk::DebugUtilsMessageTypeFlagsEXT             type,
	                                                      const vk::DebugUtilsMessengerCallbackDataEXT* pCallbackData,
	                                                      void*);

	static std::vector<char> readFile(const std::string& filename);

	vk::SampleCountFlagBits getMaxUsableSampleCount();


	void createPostPipeline();
};