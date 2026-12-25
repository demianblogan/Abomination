find_package(GTest CONFIG REQUIRED)
find_package(Stb REQUIRED)  # ImageTests writes test PNG files with stb_image_write
find_package(RmlUi CONFIG REQUIRED)  # StyleValuesTests runs RmlUi with a renderer that only counts

# --- Unit tests: one executable for all tests, mirrors SourceCode/ ------------
set(TEST_SOURCES
    Application/BenchmarkRouteTests.cpp
    Application/HintPicturesTests.cpp
    Application/LaunchOptionsTests.cpp
    Application/MenuAmbienceTests.cpp
    Application/RenderSweepTests.cpp
    Application/ScreenFlowTests.cpp
    Audio/AudioEngineTests.cpp
    Audio/SoundStoreTests.cpp
    Audio/SoundTuningTests.cpp
    Audio/VoiceSelectionTests.cpp
    Baking/LightmapBakerTests.cpp
    Baking/LightmapFileTests.cpp
    Baking/RayTracerTests.cpp
    Core/VersionTests.cpp
    Core/Assets/AssetCacheTests.cpp
    Core/Files/FileSystemTests.cpp
    Core/Files/FileWatcherTests.cpp
    Core/Files/ImageTests.cpp
    Core/Files/SettingsFileTests.cpp
    Core/Logging/LogHistoryTests.cpp
    Core/Logging/LogTests.cpp
    Core/Math/BoundingBoxTests.cpp
    Core/Math/ConvexPolygonTests.cpp
    Core/Math/PlaneTests.cpp
    Core/Math/RandomTests.cpp
    Core/Math/SpringTests.cpp
    Core/Math/UnitsTests.cpp
    Core/Scene/TransformInterpolationTests.cpp
    Core/Scene/TransformTests.cpp
    Core/Time/FixedTimestepTests.cpp
    Core/Time/FrameLimiterTests.cpp
    Core/Time/FrameStatisticsTests.cpp
    Core/Time/FrameTimerTests.cpp
    Core/Time/StepTimesTests.cpp
    Core/Threading/ParallelForTests.cpp

    Gameplay/SpinTests.cpp
    Gameplay/GameplaySettingsFilesTests.cpp
    Gameplay/FoundHintTests.cpp
    Gameplay/Letters/LettersTests.cpp
    Gameplay/Pickups/PickupsTests.cpp
    Renderer/ModelOutlineTests.cpp
    Gameplay/Animation/AnimatorTests.cpp
    Gameplay/Camera/FreeFlyCameraControllerTests.cpp
    Gameplay/Camera/AimAssistTests.cpp
    Gameplay/Camera/StickLookTests.cpp
    Gameplay/Characters/ArmorTests.cpp
    Gameplay/Characters/CharacterCollisionTests.cpp
    Gameplay/Characters/HealthTests.cpp
    Gameplay/Enemies/DogMindTests.cpp
    Gameplay/Enemies/GroundFitTests.cpp
    Gameplay/Enemies/LimpBodyTests.cpp
    Gameplay/Enemies/PackSteeringTests.cpp
    Gameplay/Effects/BloodTests.cpp
    Gameplay/Effects/GibsTests.cpp
    Gameplay/Effects/EffectsTests.cpp
    Gameplay/Effects/FiresTests.cpp
    Gameplay/Effects/CrowsTests.cpp
    Gameplay/Effects/FliesTests.cpp
    Gameplay/Effects/FogWispsTests.cpp
    Gameplay/Effects/ParticlesTests.cpp
    Gameplay/Effects/TumblingTests.cpp
    Gameplay/Effects/WindLitterTests.cpp
    Gameplay/Effects/WorldSoundsTests.cpp
    Gameplay/Player/DamageReactionTests.cpp
    Gameplay/Player/FlashlightTests.cpp
    Gameplay/Player/FootstepsTests.cpp
    Gameplay/Player/LandingDipTests.cpp
    Gameplay/Player/PlayerDeathTests.cpp
    Gameplay/Player/PlayerSystemTests.cpp
    Gameplay/Player/PlayerTests.cpp
    Gameplay/Player/VibrationTests.cpp
    Gameplay/Weapons/AmmoTests.cpp
    Gameplay/Weapons/AxeTests.cpp
    Gameplay/Weapons/CrosshairTests.cpp
    Gameplay/Weapons/MuzzleLightTests.cpp
    Gameplay/Weapons/PumpActionTests.cpp
    Gameplay/Weapons/WeaponSwitchTests.cpp
    Gameplay/Weapons/WeaponWheelTests.cpp
    Gameplay/Weapons/WeaponTests.cpp
    Gameplay/Weapons/WeaponViewModelMotionTests.cpp
    Gameplay/Weapons/WeaponViewModelTests.cpp

    Input/ActionStatesTests.cpp
    Input/GamepadTests.cpp
    Input/InputBindingsTests.cpp
    Input/InputNamesTests.cpp
    Input/KeyboardTests.cpp
    Input/MouseTests.cpp

    Navigation/NavMeshTests.cpp
    Physics/CharacterMovementMapTests.cpp
    Physics/CharacterMovementTests.cpp
    Physics/RagdollTests.cpp

    Platform/GamepadsTests.cpp
    Platform/RmlUiFileInterfaceTests.cpp
    Platform/VSyncModeTests.cpp
    Platform/WindowSizingTests.cpp

    Renderer/Animation/AnimationSamplingTests.cpp
    Renderer/Animation/PosedBodyTests.cpp
    Renderer/Animation/SkeletonPoseTests.cpp
    Renderer/Assets/GLTFLoaderTests.cpp
    Renderer/Assets/MaterialFilesTests.cpp
    Renderer/Assets/MeshPrimitivesTests.cpp
    Renderer/Assets/MeshTangentsTests.cpp
    Renderer/Assets/ModelPartSplitTests.cpp
    Renderer/Camera/FrustumTests.cpp
    Renderer/Camera/ViewTests.cpp
    Renderer/ColorSpaceTests.cpp
    Renderer/CloudNoiseTests.cpp
    Renderer/BloomTests.cpp
    Renderer/ReflectionProbesTests.cpp
    Renderer/PlanarReflectionTests.cpp
    Renderer/PuddleMirrorTests.cpp
    Renderer/ColorGradeTests.cpp
    Renderer/RenderSettingsFileTests.cpp
    Renderer/MotionBlurTests.cpp
    Renderer/FireBufferTests.cpp
    Renderer/FogTests.cpp
    Renderer/LightBufferTests.cpp
    Renderer/ShadowMapTests.cpp
    Renderer/StillSceneTests.cpp
    Renderer/Fsr3Tests.cpp
    Renderer/ObjectMotionTests.cpp
    Renderer/TemporalAntiAliasingTests.cpp
    Renderer/WeaponShadowTests.cpp
    Renderer/AmbientOcclusionTests.cpp
    Renderer/Debug/DebugLinesTests.cpp
    Renderer/Debug/LightDebugLinesTests.cpp
    Renderer/OpenGL/CutOutMipmapsTests.cpp
    Renderer/OpenGL/GLShaderProgramTests.cpp
    Renderer/OpenGL/ShaderIncludesTests.cpp
    Renderer/OpenGL/GLTextureTests.cpp
    Renderer/OpenGL/OpenGLLoaderTests.cpp

    ThirdParty/EnTTTests.cpp

    UI/AudioOptionRowsTests.cpp
    UI/ControlOptionRowsTests.cpp
    UI/GamepadLetterTests.cpp
    UI/GameplayOptionRowsTests.cpp
    UI/LanguageOptionRowsTests.cpp
    UI/OptionPicturesTests.cpp
    UI/DisplayOptionRowsTests.cpp
    UI/GameFontsTests.cpp
    UI/GameOptionsTests.cpp
    UI/GraphicsOptionRowsTests.cpp
    UI/LettersJournalTests.cpp
    UI/LetterTextTests.cpp
    UI/MenuMotionTests.cpp
    UI/StyleValuesTests.cpp

    World/BrushGeometryTests.cpp
    World/BrushGridTests.cpp
    World/CollisionBrushTests.cpp
    World/CollisionDebugTests.cpp
    World/CollisionTraceTests.cpp
    World/ShotTargetsTests.cpp
    World/SurfaceTests.cpp
    World/EpisodeTests.cpp
    World/LevelGrassTests.cpp
    World/MeshSquaresTests.cpp
    World/LevelMeshTests.cpp
    World/LightmapAtlasTests.cpp
    World/LightSourcesTests.cpp
    World/MapFilesTests.cpp
    World/MapLightsTests.cpp
    World/MapReflectionProbesTests.cpp
    World/LevelWaterTests.cpp
    World/MapCoordinatesTests.cpp
    World/MapParserTests.cpp
    World/PlayerStartTests.cpp
    World/TextureCoordinatesTests.cpp
)

add_executable(AbominationTests
    ${TEST_SOURCES}
)
target_link_libraries(AbominationTests PRIVATE
    AbominationCore
    GTest::gtest
    GTest::gtest_main   # Provides main() that runs all tests
    RmlUi::RmlUi        # StyleValuesTests creates an RmlUi context of its own
)
target_include_directories(AbominationTests SYSTEM PRIVATE ${Stb_INCLUDE_DIR})
# The font tests read the fonts of the game from the source tree.
target_compile_definitions(AbominationTests PRIVATE ABOMINATION_TEST_ASSETS_DIRECTORY="${PROJECT_SOURCE_DIR}/Assets")
abomination_set_compiler_options(AbominationTests)

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${TEST_SOURCES})

# --- CTest integration -------------------------------------------------------
# Registers every TEST(...) as a separate CTest test. PRE_TEST lists the tests
# when CTest runs instead of after every build, so building never runs test code.
# Listing the tests starts the executable once; a Debug build on a CI machine
# may take longer than the default 5 seconds to start, which fails the run
# before any test, so it gets a minute.
include(GoogleTest)
gtest_discover_tests(AbominationTests DISCOVERY_MODE PRE_TEST DISCOVERY_TIMEOUT 60)
