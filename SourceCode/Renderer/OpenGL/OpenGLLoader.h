#pragma once

#include <expected>
#include <string>

namespace Abomination::Renderer
{
    // What the graphics driver reports about itself.
    struct GraphicsDeviceInfo
    {
        std::string GPUName;                // "NVIDIA GeForce RTX 4060 Laptop GPU/PCIe/SSE2"
        std::string vendor;                 // "NVIDIA Corporation"
        std::string driverVersion;          // "4.6.0 NVIDIA 560.94"
        std::string shadingLanguageVersion; // "4.60 NVIDIA"
    };

    // Loads the addresses of all OpenGL 4.6 functions from the graphics driver and checks that 4.6 is supported.
    // Requires a current OpenGL context. Must be called once, after the window is created and before any other
    // OpenGL call: until then every gl* function pointer is nullptr.
    [[nodiscard]] std::expected<void, std::string> LoadOpenGLFunctions();

    // Asks the driver for the GPU name, vendor and versions. Requires loaded OpenGL functions.
    [[nodiscard]] GraphicsDeviceInfo GetGraphicsDeviceInfo();

    // Whether the video card is the one built into the processor, by its name and maker: every Intel card but the Arc
    // cards of their own ("Intel(R) Arc(TM) A770 Graphics"; the Arc built into a processor has no model number), and the
    // AMD cards of processors ("AMD Radeon(TM) Graphics", "Radeon 780M Graphics", "Radeon(TM) Vega 8 Graphics"). Such a
    // card shares the memory of the processor and draws the game about 3 times slower (see RenderSettings::renderScale).
    [[nodiscard]] bool IsIntegratedGPU(const GraphicsDeviceInfo& info);
}
