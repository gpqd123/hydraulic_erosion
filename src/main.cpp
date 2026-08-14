#include <vk_engine.h>

#include <exception>
#include <iostream>

int main(int argc, char* argv[])
{
    VulkanEngine engine;
    try {
        engine.init();
        engine.run();
        engine.cleanup();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Hydraulic Erosion Simulator failed: " << error.what() << '\n';
        engine.cleanup();
        return 1;
    }
}
