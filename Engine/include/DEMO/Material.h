
#pragma once
#include "DEMO/Texture.h"

struct Material
{
	Texture* albedoMap = nullptr;
	Texture* normalMap = nullptr;
	Texture* emissiveMap = nullptr;
	Texture* ormMap = nullptr;
	float emissiveFactor = 1.0f;
	float temp = -10.0f;
};