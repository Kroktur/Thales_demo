//#ifndef KTR_VULKAN_INSTANCE_F
//#define KTR_VULKAN_INSTANCE_F
//
//#pragma once
////TODO move this to proper file
//#include <GLFW/glfw3.h>
//
//#include "Priv/vulkanRaii.h"
//
//
//const std::vector<char const*> validationLayers = {
//	"VK_LAYER_KHRONOS_validation" };
//
//#ifdef NDEBUG
//constexpr bool enableValidationLayers = false;
//#else
//constexpr bool enableValidationLayers = true;
//#endif
//
//
//
//
//namespace KTR::vulkan
//{
//	struct Instance;
//
//
//	struct Context
//	{
//	public:
//		friend class KTR::vulkan::Instance;
//
//		Context() = default;
//		Context(Context&&) noexcept = default;
//		Context& operator=(Context&&) noexcept = default;
//		~Context() = default;
//	private:
//		vk::raii::Context m_context;
//	};
//
//	struct Version
//	{
//		friend class KTR::vulkan::Instance;
//		Version() = default;
//		Version(const Version&) = default;
//		Version(Version&&)noexcept = default;
//		Version& operator=(const Version&) = default;
//		Version& operator=(Version&&) noexcept = default;
//		~Version() = default;
//		Version(std::uint32_t major, std::uint32_t minor, std::uint32_t patch);
//	private:
//		std::uint32_t m_version = VK_MAKE_VERSION(1, 0, 0);
//	};
//
//
//	struct Application
//	{
//		const char* appName = "No Name";
//		const char* engineName = "No Engine";
//		Version appVersion = {};
//		Version engineVersion = {};
//	};
//
//	struct Instance
//	{
//		Instance() = default;
//		Instance(const Instance&) = delete;
//		Instance(Instance&&)noexcept = default;
//		Instance& operator=(const Instance&) = delete;
//		Instance& operator=(Instance&&) noexcept = default;
//		~Instance() = default;
//
//		Instance(const Application& app, Context& context);
//
//	private:
//		std::vector<const char*> getRequiredInstanceExtensions();
//		std::vector<char const*>  ComputeLayers(vk::raii::Context& context);
//		std::vector<char const*> ComputeExt(vk::raii::Context& context);
//		//TODO make private
//	public:
//		vk::raii::Instance m_instance = nullptr;
//	};
//}
//#endif
