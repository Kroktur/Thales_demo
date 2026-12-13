

// TODO scene with flash light on and off and good to go ! 


#include <filesystem>
#include <iostream>

#include "DEMO/CachData.h"
#include "DEMO/Scene.h"

int main(int argc, char* argv[])
{
	try
	{
		std::filesystem::path path = argv[0];
		FilePathSystem::AddFilePath(path.parent_path().parent_path().parent_path().parent_path().parent_path() / "Resources");
		DemoScene scene;
		scene.Loop();
	}
	catch (const std::exception& e)
	{
		std::cerr << e.what() << std::endl;
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
