#pragma once
#include <random>

#include "DEMO/GlobHeader.h"
#include "DEMO/Camera.h"
#include"DEMO/Light.h"
#include "DEMO/Material.h"
#include "DEMO/Mesh.h"
#include "DEMO/VulkanCore.h"

struct PoissonRandom
{
	static void Add(const glm::vec2& p, float cell, int gw, int gh,
		std::vector<int>& grid, std::vector<glm::vec2>& samples, std::vector<int>& active)
	{
		const int i = std::min(static_cast<int>(p.x / cell), gw - 1);
		const int j = std::min(static_cast<int>(p.y / cell), gh - 1);
		const int index = static_cast<int>(samples.size());

		grid[j * gw + i] = index;
		samples.push_back(p);
		active.push_back(index);
	}

	static bool IsValid(const glm::vec2& cand, const std::vector<int>& grid,
		const std::vector<glm::vec2>& samples, int gw, int gh, float cell, float r)
	{
		const int gi = static_cast<int>(cand.x / cell);
		const int gj = static_cast<int>(cand.y / cell);
		const float minDistSq = r * r;

	
		for (int dj = -2; dj <= 2; ++dj)
		{
			for (int di = -2; di <= 2; ++di)
			{
				const int ci = gi + di;
				const int cj = gj + dj;
				if (ci < 0 || ci >= gw || cj < 0 || cj >= gh)
					continue;

				const int s = grid[cj * gw + ci];
				if (s == -1)
					continue;

				const glm::vec2 d = samples[s] - cand;
				if (glm::dot(d, d) < minDistSq)
					return false;
			}
		}
		return true;
	}

	static std::vector<glm::vec2> Compute(float width, float height, float r, int k = 30, std::uint32_t seed = 0)
	{
		std::mt19937 rng(seed != 0 ? seed : std::random_device{}());
		std::uniform_real_distribution<float> unit(0.0f, 1.0f);

		const float cell = r / std::sqrt(2.0f);
		const int gw = static_cast<int>(std::ceil(width / cell));
		const int gh = static_cast<int>(std::ceil(height / cell));

		std::vector<int> grid(static_cast<std::size_t>(gw) * gh, -1);
		std::vector<glm::vec2> samples;
		std::vector<int> active;

		Add(glm::vec2(width / 2.0f, height / 2.0f), cell, gw, gh, grid, samples, active);

		while (!active.empty())
		{
			std::uniform_int_distribution<std::size_t> pick(0, active.size() - 1);
			const std::size_t ri = pick(rng);
			const glm::vec2 parent = samples[active[ri]];  
			bool found = false;

			for (int n = 0; n < k; ++n)
			{
				const float angle = unit(rng) * 2.0f * glm::pi<float>();
				const float dist = r + unit(rng) * r;        // entre r et 2r
				const glm::vec2 cand = parent + dist * glm::vec2(std::cos(angle), std::sin(angle));

				if (cand.x < 0.0f || cand.x >= width || cand.y < 0.0f || cand.y >= height)
					continue;
				if (!IsValid(cand, grid, samples, gw, gh, cell, r))
					continue;

				Add(cand, cell, gw, gh, grid, samples, active);
				found = true;
				break;
			}

			if (!found)
			{
				active[ri] = active.back();
				active.pop_back();
			}
		}
		return samples;
	}
};


struct SceneObject
{
	Mesh* m = nullptr;
	Transform t = {};
};

struct DemoScene
{
	DemoScene();

	void Loop();

private:
	void Init();

	void Update(float dt);

	void Render();

	void Inputs();

private:
	std::unique_ptr<VulkanApp> m_app;
private:
	Camera m_cam;
	Transform m_camTransform;
	std::vector<Light> m_lights;
	std::vector<SceneObject> m_objects;

	std::int8_t xyzInputs[3];
	float speed = 2.0f;

	double m_lastX = 0.0, m_lastY = 0.0;
	float m_yaw = 0.0f, m_pitch = 0.0f;

	bool m_cursorLocked = true;
	bool m_escWasDown = false;
	bool m_flashLightWasDown = false;
	bool m_flashLightEnabled = false;
	Light spotL;
};
