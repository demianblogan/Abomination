#include "Renderer/Assets/ShaderStore.h"

#include "Core/Logging/Log.h"

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Abomination::Renderer
{
    using Core::LogCategory;
    using Core::LogLevel;

    namespace
    {
        // The fallback program is written in the code, not in files, so it is available even when the files are not.
        // It only places the vertices like every other program (a skinned mesh bent by its joints) and paints every
        // pixel magenta. It has every uniform the render system sets, so setting them never fails. GLSL text cannot use
        // the C++ constants, so its locations are written as numbers: they must match Renderer/OpenGL/ShaderInterface.h.
        constexpr std::string_view FallbackVertexShaderSource = R"(
            #version 460 core
            layout(location = 0) in vec3 aPosition;
            layout(location = 3) in uvec4 aJoints;
            layout(location = 4) in vec4 aWeights;

            layout(location = 0) uniform mat4 uniModel;
            layout(location = 1) uniform mat4 uniView;
            layout(location = 2) uniform mat4 uniProjection;
            layout(location = 3) uniform bool uniIsSkinned;
            layout(location = 67) uniform vec4 uniClipPlane;

            layout(std430, binding = 0) readonly buffer JointMatrices
            {
                mat4 uniJointMatrices[];
            };

            void main()
            {
                mat4 skin = mat4(1.0);
                if (uniIsSkinned)
                {
                    skin = aWeights.x * uniJointMatrices[aJoints.x] + aWeights.y * uniJointMatrices[aJoints.y] +
                           aWeights.z * uniJointMatrices[aJoints.z] + aWeights.w * uniJointMatrices[aJoints.w];
                }
                vec4 worldPosition = uniModel * skin * vec4(aPosition, 1.0);
                gl_ClipDistance[0] = dot(worldPosition, uniClipPlane);
                gl_Position = uniProjection * uniView * worldPosition;
            }
        )";

        // The uniforms of a material and of the light (Lit.frag) are declared and used too: a uniform a program does not
        // use is removed by the compiler, and setting it is then an OpenGL error. They are used in a way the compiler
        // cannot remove but that changes nothing: only an absurd sum (above 1e30) would add anything to the magenta.
        constexpr std::string_view FallbackFragmentShaderSource = R"(
            #version 460 core
            layout(location = 4) uniform vec4 uniBaseColorFactor;
            layout(location = 5) uniform float uniRoughnessFactor;
            layout(location = 6) uniform float uniMetalnessFactor;
            layout(location = 7) uniform vec3 uniEmissiveFactor;
            layout(location = 8) uniform vec3 uniSunDirection;
            layout(location = 9) uniform vec3 uniSunColor;
            layout(location = 10) uniform vec3 uniAmbientColor;
            layout(location = 11) uniform int uniShadingView;
            layout(location = 12) uniform float uniParallaxDepth;
            layout(location = 13) uniform bool uniIsSpecularAntiAliasingEnabled;
            layout(location = 14) uniform int uniParallaxStepCount;
            layout(location = 15) uniform int uniLightCount;
            layout(location = 16) uniform vec3 uniFogColor;
            layout(location = 17) uniform float uniFogDensity;
            layout(location = 18) uniform float uniFogHeightFalloff;
            layout(location = 19) uniform float uniFogBaseHeight;
            layout(location = 20) uniform float uniCameraHeight;
            layout(location = 21) uniform vec2 uniLightmapSize;
            layout(location = 22) uniform bool uniUsesLightmap;
            layout(location = 23) uniform bool uniHasProbes;
            layout(location = 24) uniform mat4 uniViewToWorld;
            layout(location = 25) uniform vec3 uniProbeCorner;
            layout(location = 26) uniform vec3 uniProbeScale;
            layout(location = 27) uniform vec3 uniProbeSunColor;
            layout(location = 28) uniform vec2 uniFogVolumeDepths;
            layout(location = 29) uniform vec2 uniInverseScreenSize;
            layout(location = 30) uniform bool uniHasFogVolume;
            layout(location = 31) uniform int uniDynamicLightCount;
            layout(location = 32) uniform int uniFireCount;
            layout(location = 35) uniform float uniTransmission;
            layout(location = 36) uniform mat4 uniViewToShadow;
            layout(location = 37) uniform float uniShadowSoftness;
            layout(location = 38) uniform bool uniHasSunShadow;
            layout(location = 39) uniform mat4 uniViewToSunShadow;
            layout(location = 40) uniform bool uniHasAmbientOcclusion;
            layout(location = 41) uniform float uniAmbientOcclusionStrength;
            layout(location = 42) uniform int uniSkippedParts;
            layout(location = 43) uniform int uniLampListCount;
            layout(location = 44) uniform int uniLampList[16];
            layout(location = 60) uniform int uniWeaponShadowLight;
            layout(location = 61) uniform mat4 uniViewToWeaponShadow;
            layout(location = 62) uniform vec3 uniProbeCoarseCorner;
            layout(location = 63) uniform vec3 uniProbeCoarseScale;
            layout(location = 64) uniform vec3 uniProbeFineSize;
            layout(location = 65) uniform vec3 uniProbeCoarseSize;
            layout(location = 66) uniform int uniReflectionProbeCount;

            layout(location = 0) out vec4 FragColor;

            void main()
            {
                float sum = uniBaseColorFactor.x + uniRoughnessFactor + uniMetalnessFactor + uniEmissiveFactor.x +
                            uniSunDirection.x + uniSunColor.x + uniAmbientColor.x + float(uniShadingView) +
                            uniParallaxDepth + float(uniIsSpecularAntiAliasingEnabled) + float(uniParallaxStepCount) +
                            float(uniLightCount) + uniFogColor.x + uniFogDensity + uniFogHeightFalloff + uniFogBaseHeight +
                            uniCameraHeight + uniLightmapSize.x + float(uniUsesLightmap) + float(uniHasProbes) +
                            uniViewToWorld[0].x + uniProbeCorner.x + uniProbeScale.x + uniProbeSunColor.x +
                            uniFogVolumeDepths.x + uniInverseScreenSize.x + float(uniHasFogVolume) +
                            float(uniDynamicLightCount) + float(uniFireCount) + uniTransmission + uniViewToShadow[0].x +
                            uniShadowSoftness + float(uniHasSunShadow) + uniViewToSunShadow[0].x +
                            float(uniHasAmbientOcclusion) + uniAmbientOcclusionStrength + float(uniSkippedParts) +
                            float(uniLampListCount) + float(uniLampList[0]) + float(uniWeaponShadowLight) +
                            uniViewToWeaponShadow[0].x + uniProbeCoarseCorner.x + uniProbeCoarseScale.x +
                            uniProbeFineSize.x + uniProbeCoarseSize.x + float(uniReflectionProbeCount);
                FragColor = vec4(1.0, 0.0, 1.0, 1.0) + vec4(step(1e30, abs(sum)));
            }
        )";

        std::expected<GLShaderProgram, std::string> CreateFallbackProgram()
        {
            return GLShaderProgram::Create(FallbackVertexShaderSource, FallbackFragmentShaderSource, "Fallback");
        }

        // The two files of a program, and the names its variant defines.
        struct ShaderFilePaths
        {
            std::filesystem::path vertexShader;
            std::filesystem::path fragmentShader;
            std::vector<std::string> defines;
        };

        // "Shaders/Lit" -> ".../Assets/Shaders/Lit.vert" and ".../Assets/Shaders/Lit.frag";
        // "Shaders/Lit#OPAQUE" -> the same files, and the define OPAQUE (more names: "Shaders/Lit#A#B").
        // += appends text to the last part of a path (unlike /, which adds a new part). make_preferred() turns the forward
        // slashes of the name into the backslashes of Windows, so paths in log messages do not mix both.
        ShaderFilePaths GetShaderFilePaths(const std::filesystem::path& assetsDirectory, const std::string& name)
        {
            const std::size_t hash = name.find('#');
            std::filesystem::path vertexShaderPath = assetsDirectory / name.substr(0, hash);
            vertexShaderPath.make_preferred();
            std::filesystem::path fragmentShaderPath = vertexShaderPath;
            vertexShaderPath += ".vert";
            fragmentShaderPath += ".frag";

            std::vector<std::string> defines;
            for (std::size_t start = hash; start != std::string::npos;)
            {
                const std::size_t next = name.find('#', start + 1);
                defines.push_back(name.substr(start + 1, next == std::string::npos ? std::string::npos : next - start - 1));
                start = next;
            }

            return ShaderFilePaths{.vertexShader = vertexShaderPath, .fragmentShader = fragmentShaderPath,
                                   .defines = std::move(defines)};
        }
    }

    std::expected<ShaderStore, std::string> ShaderStore::Create(std::filesystem::path assetsDirectory)
    {
        std::expected<GLShaderProgram, std::string> fallbackProgram = CreateFallbackProgram();
        if (!fallbackProgram.has_value())
            return std::unexpected(fallbackProgram.error());

        return ShaderStore(std::move(assetsDirectory), std::move(*fallbackProgram));
    }

    ShaderStore::ShaderStore(std::filesystem::path assetsDirectory, GLShaderProgram fallbackProgram) noexcept
        : m_assetsDirectory(std::move(assetsDirectory))
        , m_fallbackProgram(std::move(fallbackProgram))
    {}

    ShaderHandle ShaderStore::Load(const std::string& name)
    {
        if (const std::optional<ShaderHandle> loadedHandle = m_cache.Find(name); loadedHandle.has_value())
            return *loadedHandle;

        // The files are watched from now on, also when they are broken: fixing them replaces the fallback (see
        // ReloadChangedPrograms).
        const ShaderFilePaths paths = GetShaderFilePaths(m_assetsDirectory, name);
        m_fileWatcher.Watch(name, {paths.vertexShader, paths.fragmentShader});

        std::expected<GLShaderProgram, std::string> program =
            GLShaderProgram::CreateFromFiles(paths.vertexShader, paths.fragmentShader, paths.defines);

        if (program.has_value())
        {
            Core::Log::Write(LogCategory::Renderer, LogLevel::Debug, "Shader program loaded: {}", name);

            return m_cache.Add(name, std::move(*program));
        }

        Core::Log::Write(LogCategory::Renderer, LogLevel::Error, "Shader program {} replaced by the fallback: {}", name,
                         program.error());

        // The fallback compiled when the store was created, so it compiles now too. If it still failed, the name
        // stays unloaded: Load() then returns an invalid handle, and Get() gives m_fallbackProgram for it anyway.
        std::expected<GLShaderProgram, std::string> fallbackProgram = CreateFallbackProgram();
        if (!fallbackProgram.has_value())
            return ShaderHandle{};

        m_fallbackNames.insert(name);

        return m_cache.Add(name, std::move(*fallbackProgram));
    }

    int ShaderStore::ReloadChangedPrograms()
    {
        int reloadedCount = 0;
        for (const std::string& name : m_fileWatcher.CollectChangedKeys())
        {
            const ShaderFilePaths paths = GetShaderFilePaths(m_assetsDirectory, name);
            std::expected<GLShaderProgram, std::string> program =
                GLShaderProgram::CreateFromFiles(paths.vertexShader, paths.fragmentShader, paths.defines);
            if (!program.has_value())
            {
                // A typo in the middle of editing must not turn the world magenta: the old program keeps drawing.
                Core::Log::Write(LogCategory::Renderer, LogLevel::Error,
                                 "Shader program {} not reloaded, the old one stays: {}", name, program.error());
                continue;
            }

            // Adding a loaded name replaces its program and keeps its handle (see Core::AssetCache::Add).
            m_cache.Add(name, std::move(*program));
            m_fallbackNames.erase(name);
            Core::Log::Write(LogCategory::Renderer, LogLevel::Info, "Shader program reloaded: {}", name);
            ++reloadedCount;
        }

        return reloadedCount;
    }

    const GLShaderProgram& ShaderStore::Get(ShaderHandle handle) const
    {
        const GLShaderProgram* program = m_cache.Get(handle);
        if (program == nullptr)
            return m_fallbackProgram;

        return *program;
    }

    std::size_t ShaderStore::GetCount() const noexcept
    {
        return m_cache.GetCount();
    }

    const std::string* ShaderStore::GetName(ShaderHandle handle) const
    {
        return m_cache.GetPath(handle);
    }
}
