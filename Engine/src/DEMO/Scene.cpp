#include "DEMO/Scene.h"

#include <iostream>

DemoScene::DemoScene()
{
	m_app = std::make_unique<VulkanApp>();

}

void DemoScene::Loop()
{
	std::uint64_t frameCount = 0;
	Init();
	auto lastFps = std::chrono::high_resolution_clock::now();
	auto last = std::chrono::high_resolution_clock::now();
	while (!m_app->ShouldClose())
	{
		VulkanApp::PollEvent();
		{
			++frameCount;
			const auto now = std::chrono::high_resolution_clock::now();
			const float elapsed = std::chrono::duration<float, std::milli>(now - lastFps).count();
			if (elapsed >= 1000)
			{
				const double fps = static_cast<double>(frameCount) * 1000.0 / elapsed;
				const std::string title = "FPS: " + std::to_string(static_cast<int>(fps)) + " (" + std::to_string(1000.0f / fps).substr(0, 4) + " ms)";
				glfwSetWindowTitle(m_app->GetWindow(), title.c_str());
				frameCount = 0;
				lastFps = now;
			}
		}
		Inputs();
		const auto now = std::chrono::high_resolution_clock::now();
		const float elapsed = std::chrono::duration<float>(now - last).count();
		last = now;
		Update(elapsed);

		Render();
		m_app->Render();
		m_app->EndRender();
	}
}

void DemoScene::Init()
{
	m_cam = Camera::Perspective();
	m_camTransform.LookAt({ 0,0,-1 });
	

	Light sun = Light::Create<LightType::Dir>({0, -1, -1}, 2.0, { 1.0f, 0.55f, 0.25f }, { 1.0f, 0.55f, 0.25f });
	m_lights.push_back(std::move(sun));

	SceneObject obj;
	obj.m = mesh_loader_t::Load("ray.obj", *m_app);
	obj.t.SetPosition({ 0,0,-10 });


	auto& s = obj.m->subMeshes[0];
	s.mat.albedoMap = texture_loader_t::Load("Textures/Ray/BaseColor.jpg", *m_app, TextureFormat::Srgb);
	s.mat.normalMap = texture_loader_t::Load("Textures/Ray/Normal.jpg", *m_app, TextureFormat::Linear);
	s.mat.ormMap = texture_loader_t::Load("Textures/Ray/ORM.jpg", *m_app, TextureFormat::Linear);
	s.mat.temp = MAX_TEMP;
	m_objects.push_back(std::move(obj));


	auto vec = PoissonRandom::Compute(50, 50, 5, 30, 42);


	for (auto& o : vec)
	{
		SceneObject obj2;
		obj2.m = mesh_loader_t::Load("Tree/tree.obj", *m_app);
		auto& s2 = obj2.m->subMeshes[0];
		s2.mat.albedoMap = texture_loader_t::Load("Tree/diffuse.jpg", *m_app, TextureFormat::Srgb);
		s2.mat.normalMap = texture_loader_t::Load("Tree/normal.jpg", *m_app, TextureFormat::Linear);
		s2.mat.ormMap = texture_loader_t::Load("Tree/ORM.jpg", *m_app, TextureFormat::Linear);

		s2.mat.temp = 50.0f;
		obj2.t.Move({ o.x	,0,o.y });
		m_objects.push_back(std::move(obj2));
	}



	glfwSetInputMode(m_app->GetWindow(), GLFW_CURSOR, GLFW_CURSOR_DISABLED);
	glfwGetCursorPos(m_app->GetWindow(), &m_lastX, &m_lastY);
	spotL = Light::Create<LightType::Spot>(
		m_camTransform.GetPosition(), m_camTransform.GetLocalAxis({ 0, 0, -1 }),
		1000.0f, { 1.0f, 0.78f, 0.62f }, { 1, 1, 1 },
		glm::radians(12.0f), 1.f);
}

void DemoScene::Update(float dt)
{
	glm::vec3 right = m_camTransform.GetLocalAxis({ 1,0,0 }) * static_cast<float>(xyzInputs[0]);
	glm::vec3 up = m_camTransform.GetLocalAxis({ 0,1,0 }) * static_cast<float>(xyzInputs[1]);
	glm::vec3 forward = m_camTransform.GetLocalAxis({ 0,0,1 }) * static_cast<float>(xyzInputs[2]);
	glm::vec3 moveDir = right + up + forward;

	m_camTransform.Move(moveDir *speed * dt);


	spotL.SetPos(m_camTransform.GetPosition() );
	spotL.SetDir(m_camTransform.GetLocalAxis({ 0,0,-1 }));

	m_cam.Update(m_camTransform.GetModelM());
}

void DemoScene::Render()
{
	m_app->Register(&m_cam);
	for (auto& l : m_lights)
		m_app->Register(l.GetData());
	for (auto& o : m_objects)
		m_app->Register(o.m, o.t.GetModelM());

	m_app->Register(spotL.GetData());
}

void DemoScene::Inputs()
{
	if (glfwGetKey(m_app->GetWindow(), GLFW_KEY_1) == GLFW_PRESS)
	{
		m_app->SwitchVision(Mode::None);
	}
	if (glfwGetKey(m_app->GetWindow(), GLFW_KEY_2) == GLFW_PRESS)
	{
		m_app->SwitchVision(Mode::Night);
	}
	if (glfwGetKey(m_app->GetWindow(), GLFW_KEY_3) == GLFW_PRESS)
	{
		m_app->SwitchVision(Mode::Thermal);
	}


	const bool escDown = glfwGetKey(m_app->GetWindow(), GLFW_KEY_ESCAPE) == GLFW_PRESS;
	if (escDown && !m_escWasDown)  
	{
		m_cursorLocked = !m_cursorLocked;
		glfwSetInputMode(m_app->GetWindow(), GLFW_CURSOR,
			m_cursorLocked ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
		glfwGetCursorPos(m_app->GetWindow(), &m_lastX, &m_lastY);   
	}
	m_escWasDown = escDown;

	xyzInputs[0] = (glfwGetKey(m_app->GetWindow(), GLFW_KEY_D) == GLFW_PRESS) - (glfwGetKey(m_app->GetWindow(), GLFW_KEY_A) == GLFW_PRESS);
	xyzInputs[1] = (glfwGetKey(m_app->GetWindow(), GLFW_KEY_Q) == GLFW_PRESS) - (glfwGetKey(m_app->GetWindow(), GLFW_KEY_E) == GLFW_PRESS);
	xyzInputs[2] = (glfwGetKey(m_app->GetWindow(), GLFW_KEY_S) == GLFW_PRESS) - (glfwGetKey(m_app->GetWindow(), GLFW_KEY_W) == GLFW_PRESS);
	if (m_cursorLocked)
	{
		double x, y;
		glfwGetCursorPos(m_app->GetWindow(), &x, &y);
		const float dx = static_cast<float>(x - m_lastX);
		const float dy = static_cast<float>(y - m_lastY);
		m_lastX = x;
		m_lastY = y;

		constexpr float SENSITIVITY = 0.002f;
		m_yaw -= dx * SENSITIVITY;
		m_pitch -= dy * SENSITIVITY;
		m_pitch = glm::clamp(m_pitch, -1.55f, 1.55f);

		const glm::quat qYaw = glm::angleAxis(m_yaw, glm::vec3(0, 1, 0));
		const glm::quat qPitch = glm::angleAxis(m_pitch, glm::vec3(1, 0, 0));
		m_camTransform.SetOrientation(qYaw * qPitch);
	}
}
