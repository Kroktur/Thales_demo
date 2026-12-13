#pragma once
#include <tiny_obj_loader.h>
#include "DEMO/CachData.h"
#include "DEMO/GlobHeader.h"
#include <filesystem>

#include "Material.h"
class VulkanApp;

struct Vertex
{
	glm::vec3 pos;
	glm::vec3 normal;
	glm::vec4 color;
	glm::vec2 uv;
	glm::vec4 tangent;

	static vk::VertexInputBindingDescription getBindingDescription();

	static std::vector<vk::VertexInputAttributeDescription> getAttributeDescriptions();

	bool operator==(const Vertex& other) const;
};


template <>
struct std::hash<Vertex>
{
	size_t operator()(const Vertex& v) const noexcept;
};

struct TangentData
{
	glm::vec3 tangent = glm::vec3(0.f);
	glm::vec3 bitangent = glm::vec3(0.f);
};

struct SubMesh
{
	SubMesh() = default;
	SubMesh(const std::vector<Vertex>& vertices, const std::vector<uint32_t>& indices, const std::string& name, VulkanApp& app);

	Material mat = {};

	std::vector<Vertex> vertices;
	std::vector<uint32_t> indices;
	std::string name;

	vk::raii::Buffer vertexBuffer = nullptr;
	vk::raii::DeviceMemory vertexBufferMemory = nullptr;
	std::uint32_t vertexBufferSize = 0;

	vk::raii::Buffer indexBuffer = nullptr;
	vk::raii::DeviceMemory indexBufferMemory = nullptr;
	std::uint32_t indexBufferSize = 0;
};


struct Mesh
{
	std::vector<SubMesh> subMeshes;
	static void ComputeTangent(std::vector<Vertex>& vertices, std::vector<std::uint32_t>& indices);
	static std::unique_ptr<Mesh> CreateMesh(const std::filesystem::path& path, VulkanApp& app);
};

using mesh_loader_t = ResourceManager<Mesh, TypeWrapper<VulkanApp&>, &Mesh::CreateMesh>;