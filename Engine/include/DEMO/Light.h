#pragma once
#include "DEMO/GlobHeader.h"
enum class LightType : std::int32_t
{
	Point = 0,
	Dir = 1,
	Spot = 2
};

struct LightData
{
	// spot / point
	glm::vec3 pos = { 0,0,0 };
	float intensity = 100.0f;
	// spot / dir
	glm::vec3 dir = { 0,-1,0 };
	float openAngle = glm::pi<float>() / 3.f;
	// all
	glm::vec3 color = glm::vec4(1.0f);
	float AdditionalSmooth = 1.f;
	// all
	glm::vec3 specColor = glm::vec4(1.0f);
	// all
	LightType type = LightType::Dir;

};

using lightData_t = LightData;
struct Light
{
public:
	template<LightType LT> requires (LT == LightType::Point)
	static Light Create(const glm::vec3& pos , float intensity,const glm::vec3& color,const glm::vec3& specColor)
	{
		Light result;
		result.SetType(LightType::Point);
		result.SetPos(pos);
		result.SetIntensity(intensity);
		result.SetColor(color, specColor);
		return result;
	}

	template<LightType LT> requires (LT == LightType::Dir)
		static Light Create(const glm::vec3& dir,float intensity, const glm::vec3& color, const glm::vec3& specColor)
	{
		Light result;
		result.SetType(LightType::Dir);
		result.SetIntensity(intensity);
		result.SetColor(color, specColor);
		result.SetDir(dir);
		return result;
	}
	template<LightType LT> requires (LT == LightType::Spot)
		static Light Create(const glm::vec3& pos,const glm::vec3& dir, float intensity, const glm::vec3& color, const glm::vec3& specColor,float spotAngle,float spotSmooth)
	{
		Light result;
		result.SetType(LightType::Spot);
		result.SetPos(pos);
		result.SetDir(dir);
		result.SetIntensity(intensity);
		result.SetColor(color, specColor);
		result.SetSpotData(spotAngle, spotSmooth);
		return result;
	}
	Light() = default;
	Light(const Light&) = default;
	Light(Light&&) noexcept = default;
	Light& operator=(const Light&) = default;
	Light& operator=(Light&&) noexcept = default;
	~Light() = default;
	void SetColor(const glm::vec3& color, const glm::vec3& specColor = glm::vec3(1.0f));
	[[nodiscard]] glm::vec3 GetColor() const;
	[[nodiscard]] glm::vec3 GetSpecColor() const;
	void SetType(LightType type);
	[[nodiscard]] LightType GetType() const;
	void SetIntensity(float i);
	[[nodiscard]] float GetIntensity() const;
	void SetPos(const glm::vec3& pos);
	[[nodiscard]] glm::vec3 GetPos() const;
	void SetDir(const glm::vec3& dir);
	[[nodiscard]] glm::vec3 GetDir() const;
	void SetSpotData(float openAngle, float additionalSmooth);
	[[nodiscard]] float GetOpenAngle() const;
	[[nodiscard]] float GetAdditionalSmooth() const;
	[[nodiscard]] lightData_t GetData() const;

private:
	lightData_t m_data;
};