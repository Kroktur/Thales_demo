#pragma once
#include "DEMO/GlobHeader.h"
#include "DEMO/Camera.h"
#include"DEMO/Light.h"
#include "DEMO/Material.h"
#include "DEMO/Mesh.h"
#include "DEMO/VulkanCore.h"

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

};
