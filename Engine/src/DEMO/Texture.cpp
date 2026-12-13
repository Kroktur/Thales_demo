#define STB_IMAGE_IMPLEMENTATION
#include "DEMO/Texture.h"
#include "DEMO/VulkanCore.h"
std::unique_ptr<Texture> Texture::Load(const std::filesystem::path& texturePath, VulkanApp& app, TextureFormat format)
{
	std::unique_ptr<Texture> texture = std::make_unique<Texture>();
	texture->m_mipLevels = app.CreateImage(texturePath, texture->m_image, texture->m_memory, texture->m_view, static_cast<vk::Format>(format));
	app.CreateImageDescriptor(texture->m_set, texture->m_view);
	return texture;
}
