//#include "KTR_VK_Instance.h"
//
//KTR::vulkan::Version::Version(std::uint32_t major, std::uint32_t minor, std::uint32_t patch): m_version(VK_MAKE_VERSION(major, minor, patch))
//{}
//
//KTR::vulkan::Instance::Instance(const Application& app, Context& context)
//{
//	vk::ApplicationInfo appInfo{ .pApplicationName = app.appName,
//		.applicationVersion = app.appVersion.m_version,
//		.pEngineName = app.engineName,
//		.engineVersion = app.engineVersion.m_version,
//		.apiVersion = vk::ApiVersion14};
//	// Get the required layers
//	auto requiredLayers = std::move(ComputeLayers(context.m_context));
//	auto requiredExtensions = std::move(ComputeExt(context.m_context));
//	// Get the required extensions.
//	vk::InstanceCreateInfo createInfo{ .pApplicationInfo = &appInfo,
//		.enabledLayerCount = static_cast<uint32_t>(requiredLayers.size()),
//		.ppEnabledLayerNames = requiredLayers.data(),
//		.enabledExtensionCount = static_cast<uint32_t>(requiredExtensions.size()),
//		.ppEnabledExtensionNames = requiredExtensions.data() };
//	m_instance = vk::raii::Instance(context.m_context, createInfo);
//}
//
//std::vector<char const*> KTR::vulkan::Instance::getRequiredInstanceExtensions()
//{
//	uint32_t glfwExtensionCount = 0;
//	auto glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);
//
//	std::vector extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);
//	if (enableValidationLayers)
//	{
//		extensions.push_back(vk::EXTDebugUtilsExtensionName);
//	}
//
//	return extensions;
//}
//
//std::vector<char const*> KTR::vulkan::Instance::ComputeLayers(vk::raii::Context& context)
//{
//	std::vector<char const*> requiredLayers;
//	if (enableValidationLayers)
//	{
//		requiredLayers.assign(validationLayers.begin(), validationLayers.end());
//	}
//
//	// Check if the required layers are supported by the Vulkan implementation.
//	auto layerProperties = context.enumerateInstanceLayerProperties();
//	auto unsupportedLayerIt = std::ranges::find_if(requiredLayers,
//	                                               [&layerProperties](auto const& requiredLayer) {
//		                                               return std::ranges::none_of(layerProperties,
//			                                               [requiredLayer](auto const& layerProperty) { return strcmp(layerProperty.layerName, requiredLayer) == 0; });
//	                                               });
//	if (unsupportedLayerIt != requiredLayers.end())
//	{
//		throw std::runtime_error("Required layer not supported: " + std::string(*unsupportedLayerIt));
//	}
//	return requiredLayers;
//}
//
//std::vector<char const*> KTR::vulkan::Instance::ComputeExt(vk::raii::Context& context)
//{
//	auto requiredExtensions = getRequiredInstanceExtensions();
//
//	// Check if the required extensions are supported by the Vulkan implementation.
//	auto extensionProperties = context.enumerateInstanceExtensionProperties();
//	auto unsupportedPropertyIt =
//		std::ranges::find_if(requiredExtensions,
//		                     [&extensionProperties](auto const& requiredExtension) {
//			                     return std::ranges::none_of(extensionProperties,
//			                                                 [requiredExtension](auto const& extensionProperty) { return strcmp(extensionProperty.extensionName, requiredExtension) == 0; });
//		                     });
//	if (unsupportedPropertyIt != requiredExtensions.end())
//	{
//		throw std::runtime_error("Required extension not supported: " + std::string(*unsupportedPropertyIt));
//	}
//	return requiredExtensions;
//}
