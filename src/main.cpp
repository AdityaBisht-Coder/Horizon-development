#include "horizon/Core/Version.hpp"
#include "horizon/Engine.hpp"

#include <cstring>
#include <iostream>

int main(int argc, char** argv)
{
    horizon::EngineLaunchOptions options;
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--game") == 0 && i + 1 < argc)
        {
            options.standaloneGameMode = true;
            options.projectPath = argv[++i];
        }
        else if (std::strcmp(argv[i], "--project") == 0 && i + 1 < argc)
        {
            options.standaloneGameMode = false;
            options.projectPath = argv[++i];
        }
        else if (std::strcmp(argv[i], "--scene") == 0 && i + 1 < argc)
        {
            options.scenePath = argv[++i];
        }
        else if (std::strcmp(argv[i], "--run-benchmarks") == 0 && i + 1 < argc)
        {
            options.benchmarkOutputDir = argv[++i];
        }
        else if (std::strcmp(argv[i], "--version") == 0)
        {
            std::cout << horizon::kEngineTitle << '\n';
            return 0;
        }
    }

    std::cout << "================================\n";
    std::cout << "     " << horizon::kEngineTitle << "\n";
    std::cout << "================================\n";

    horizon::Engine engine;
    if (!engine.initialize(1280, 720, horizon::getEngineTitle(), options))
    {
        std::cerr << "Horizon Engine failed to initialize!\n";
        return 1;
    }

    engine.run();
    return 0;
}
