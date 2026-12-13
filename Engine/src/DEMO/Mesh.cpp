#define TINYOBJLOADER_IMPLEMENTATION
#include "DEMO/Mesh.h"
#include "DEMO/VulkanCore.h"

vk::VertexInputBindingDescription Vertex::getBindingDescription()
{
	return { 0, sizeof(Vertex), vk::VertexInputRate::eVertex };
}

std::vector<vk::VertexInputAttributeDescription> Vertex::getAttributeDescriptions()
{
	return {
		vk::VertexInputAttributeDescription(
			0, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex, pos)),
		vk::VertexInputAttributeDescription(
			1, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex, normal)),
		vk::VertexInputAttributeDescription(
			2, 0, vk::Format::eR32G32B32A32Sfloat, offsetof(Vertex, color)),
		vk::VertexInputAttributeDescription(
			3, 0, vk::Format::eR32G32Sfloat, offsetof(Vertex, uv)),
		vk::VertexInputAttributeDescription(
			4, 0, vk::Format::eR32G32B32A32Sfloat, offsetof(Vertex, tangent)),
	};
}

bool Vertex::operator==(const Vertex& other) const
{
	return pos == other.pos &&
		color == other.color &&
		uv == other.uv && normal == other.normal;
}

size_t std::hash<Vertex>::operator()(const Vertex& v) const noexcept
{
	size_t seed = 0;

	auto hashCombine = [&seed](size_t value)
	{
		seed ^= value + 0x9e3779b9 + (seed << 6) + (seed >> 2);
	};

	hashCombine(std::hash<glm::vec3>{}(v.pos));
	hashCombine(std::hash<glm::vec3>{}(v.normal));
	hashCombine(std::hash<glm::vec4>{}(v.color));
	hashCombine(std::hash<glm::vec2>{}(v.uv));
	hashCombine(std::hash<glm::vec4>{}(v.tangent));

	return seed;
}

SubMesh::SubMesh(const std::vector<Vertex>& vertices, const std::vector<uint32_t>& indices, const std::string& name,
                 VulkanApp& app) : vertices(vertices), indices(indices), name(name)
{
	app.CreateVertexBuffer(vertices, vertexBuffer, vertexBufferMemory);
	app.CreateIndexBuffer(indices, indexBuffer, indexBufferMemory);
	indexBufferSize = static_cast<uint32_t>(indices.size());
	vertexBufferSize = static_cast<uint32_t>(vertices.size());
}

void Mesh::ComputeTangent(std::vector<Vertex>& vertices,std::vector<std::uint32_t>& indices)
{
		std::vector<TangentData> tangents;
		tangents.resize(vertices.size());
		for (std::size_t i = 0; i < indices.size(); i += 3)
		{
			std::size_t i0 = indices[i + 0];
			std::size_t i1 = indices[i + 1];
			std::size_t i2 = indices[i + 2];

			glm::vec3 pos0 = vertices[i0].pos;
			glm::vec3 pos1 = vertices[i1].pos;
			glm::vec3 pos2 = vertices[i2].pos;


			glm::vec2 uv0 = vertices[i0].uv;
			glm::vec2 uv1 = vertices[i1].uv;
			glm::vec2 uv2 = vertices[i2].uv;


			glm::vec2 duv1 = uv1 - uv0;
			glm::vec2 duv2 = uv2 - uv0;

			glm::vec3 dpos1 = pos1 - pos0;
			glm::vec3 dpos2 = pos2 - pos0;

			float det = duv1.x * duv2.y - duv1.y * duv2.x;
			if (std::abs(det) < 1e-8f)
				continue;

			float invDet = 1.f / det;
			glm::vec3 t = glm::vec3((dpos1 * duv2.y - dpos2 * duv1.y) * invDet);
			glm::vec3 b = glm::vec3((dpos2 * duv1.x - dpos1 * duv2.x) * invDet);


			tangents[i0].tangent += t;
			tangents[i1].tangent += t;
			tangents[i2].tangent += t;

			tangents[i0].bitangent += b;
			tangents[i1].bitangent += b;
			tangents[i2].bitangent += b;

		}
		for (std::size_t i = 0; i < vertices.size(); ++i)
		{
			glm::vec3 t = tangents[i].tangent;
			glm::vec3 b = tangents[i].bitangent;
			glm::vec3 n = vertices[i].normal;

			t = t - n * glm::dot(n, t);

			if (glm::length2(t) < 0.001f)
			{
				if (glm::abs(n.x) < 0.9f)
					t = glm::normalize(glm::cross(n, glm::vec3(1.0f, 0.0f, 0.0f)));
				else
					t = glm::normalize(glm::cross(n, glm::vec3(0.0f, 1.0f, 0.0f)));
			}
			t = glm::normalize(t);
			float handedness = glm::dot(glm::cross(t, b), n) > 0.f ? 1.f : -1.f;
			vertices[i].tangent = glm::vec4{ t.x,t.y,t.z,handedness };
		}
}

std::unique_ptr<Mesh> Mesh::CreateMesh(const std::filesystem::path& path, VulkanApp& app)
{
	std::unique_ptr<Mesh> result = std::make_unique<Mesh>();

	tinyobj::attrib_t                attrib;
	std::vector<tinyobj::shape_t>    shapes;

	std::string                      warn, err;

	if (!LoadObj(&attrib, &shapes, nullptr, &warn, &err, path.string().c_str(), nullptr, true))
	{
		throw std::runtime_error(warn + err);
	}
	for (const auto& shape : shapes)
	{
		std::unordered_map<Vertex, uint32_t> uniqueVertices{};
		std::vector<Vertex> allVertices;
		std::vector<uint32_t> indices;

		for (const auto& index : shape.mesh.indices)
		{
			Vertex vertex;

			//POS
			vertex.pos = {
				attrib.vertices[3 * index.vertex_index + 0],
				attrib.vertices[3 * index.vertex_index + 1],
				attrib.vertices[3 * index.vertex_index + 2] };

			// Normal if available
			if (index.normal_index >= 0)
			{
				vertex.normal = {
					attrib.normals[3 * index.normal_index + 0],
					attrib.normals[3 * index.normal_index + 1],
					attrib.normals[3 * index.normal_index + 2]
				};
			}

			// UV if available 
			if (index.texcoord_index >= 0)
			{
				vertex.uv = {
					attrib.texcoords[2 * index.texcoord_index + 0],
					1.0f - attrib.texcoords[2 * index.texcoord_index + 1]
				};
			}
			vertex.color = glm::vec4{ 1,1,1,1 };

			if (!uniqueVertices.contains(vertex))
			{
				uniqueVertices[vertex] = static_cast<uint32_t>(allVertices.size());
				allVertices.push_back(vertex);
			}

			indices.push_back(uniqueVertices[vertex]);
		}
		std::vector<glm::vec3> posS;
		std::vector<glm::vec3> normalS;
		std::vector<glm::vec2> uvS;
		for (auto& v : allVertices)
		{
			posS.push_back(v.pos);
			normalS.push_back(v.normal);
			uvS.push_back(v.uv);
		}
		ComputeTangent(allVertices, indices);
		result->subMeshes.push_back(SubMesh{ allVertices, indices, shape.name,app });
	}

	return result;
}
