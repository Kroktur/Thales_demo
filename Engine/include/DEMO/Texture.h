#pragma once
#include <filesystem>
#include <stb_image.h>

#include "CachData.h"
#include "DEMO/GlobHeader.h"
class VulkanApp;

enum class TextureFormat :std::underlying_type_t<vk::Format>
{
	None = 0,
	Srgb = static_cast<std::underlying_type_t<vk::Format>>(vk::Format::eR8G8B8A8Srgb),
	Linear = static_cast<std::underlying_type_t<vk::Format>>(vk::Format::eR8G8B8A8Unorm)
};

struct Texture
{
public:
	static std::unique_ptr<Texture> Load(const std::filesystem::path& texturePath, VulkanApp& app, TextureFormat format);

public:
	vk::raii::Image m_image = nullptr;
	vk::raii::ImageView m_view = nullptr;
	vk::raii::DeviceMemory m_memory = nullptr;
	vk::raii::DescriptorSet m_set = nullptr;
	std::uint32_t m_mipLevels = 1;
};

using texture_loader_t = ResourceManager<Texture, TypeWrapper<VulkanApp&,TextureFormat>, &Texture::Load>;