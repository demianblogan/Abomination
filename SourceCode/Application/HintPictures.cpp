#include "Application/HintPictures.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace Abomination
{
    namespace
    {
        using UI::GameOptions;

        template <UI::GraphicsAntiAliasing Value>
        void ChooseAntiAliasing(GameOptions& options)
        {
            options.graphics.antiAliasing = Value;
        }

        constexpr std::array<HintPicture, 3> AntiAliasing = {{
            {"AntiAliasingOff", ChooseAntiAliasing<UI::GraphicsAntiAliasing::Off>},
            {"AntiAliasingFXAA", ChooseAntiAliasing<UI::GraphicsAntiAliasing::FXAA>},
            {"AntiAliasingTAA", ChooseAntiAliasing<UI::GraphicsAntiAliasing::TAA>},
        }};

        // How the smaller picture is stretched and how small it is: one set for both rows, UPSCALING and RENDER SCALE.
        template <UI::GraphicsUpscaling Value, int Scale>
        void ChooseUpscaling(GameOptions& options)
        {
            options.graphics.upscaling = Value;
            options.graphics.renderScale = Scale;
        }

        constexpr std::array<HintPicture, 15> Upscaling = {{
            {"UpscalingBilinear50", ChooseUpscaling<UI::GraphicsUpscaling::Bilinear, 50>},
            {"UpscalingBilinear67", ChooseUpscaling<UI::GraphicsUpscaling::Bilinear, 67>},
            {"UpscalingBilinear75", ChooseUpscaling<UI::GraphicsUpscaling::Bilinear, 75>},
            {"UpscalingBilinear85", ChooseUpscaling<UI::GraphicsUpscaling::Bilinear, 85>},
            {"UpscalingBilinear100", ChooseUpscaling<UI::GraphicsUpscaling::Bilinear, 100>},
            {"UpscalingFSR50", ChooseUpscaling<UI::GraphicsUpscaling::FSR, 50>},
            {"UpscalingFSR67", ChooseUpscaling<UI::GraphicsUpscaling::FSR, 67>},
            {"UpscalingFSR75", ChooseUpscaling<UI::GraphicsUpscaling::FSR, 75>},
            {"UpscalingFSR85", ChooseUpscaling<UI::GraphicsUpscaling::FSR, 85>},
            {"UpscalingFSR100", ChooseUpscaling<UI::GraphicsUpscaling::FSR, 100>},
            {"UpscalingFSR3At33", ChooseUpscaling<UI::GraphicsUpscaling::FSR3, 33>},
            {"UpscalingFSR3At50", ChooseUpscaling<UI::GraphicsUpscaling::FSR3, 50>},
            {"UpscalingFSR3At59", ChooseUpscaling<UI::GraphicsUpscaling::FSR3, 59>},
            {"UpscalingFSR3At67", ChooseUpscaling<UI::GraphicsUpscaling::FSR3, 67>},
            {"UpscalingFSR3At100", ChooseUpscaling<UI::GraphicsUpscaling::FSR3, 100>},
        }};

        constexpr std::array<HintPicture, 2> TextureSmoothing = {{
            {"TextureSmoothingOff", [](GameOptions& options) { options.graphics.areTexturesSmoothed = false; }},
            {"TextureSmoothingOn", [](GameOptions& options) { options.graphics.areTexturesSmoothed = true; }},
        }};

        constexpr std::array<HintPicture, 4> Shadows = {{
            {"DynamicShadowsOff", [](GameOptions& options) { options.graphics.shadows = UI::GraphicsQuality::Off; }},
            {"DynamicShadowsLow", [](GameOptions& options) { options.graphics.shadows = UI::GraphicsQuality::Low; }},
            {"DynamicShadowsMedium", [](GameOptions& options) { options.graphics.shadows = UI::GraphicsQuality::Medium; }},
            {"DynamicShadowsHigh", [](GameOptions& options) { options.graphics.shadows = UI::GraphicsQuality::High; }},
        }};

        constexpr std::array<HintPicture, 2> LightShafts = {{
            {"LightShaftsOff", [](GameOptions& options) { options.graphics.areLightShaftsEnabled = false; }},
            {"LightShaftsOn", [](GameOptions& options) { options.graphics.areLightShaftsEnabled = true; }},
        }};

        constexpr std::array<HintPicture, 2> AmbientOcclusion = {{
            {"AmbientOcclusionOff", [](GameOptions& options) { options.graphics.isAmbientOcclusionEnabled = false; }},
            {"AmbientOcclusionOn", [](GameOptions& options) { options.graphics.isAmbientOcclusionEnabled = true; }},
        }};

        constexpr std::array<HintPicture, 2> WaterReflections = {{
            {"WaterReflectionsOff", [](GameOptions& options) { options.graphics.areWaterReflectionsEnabled = false; }},
            {"WaterReflectionsOn", [](GameOptions& options) { options.graphics.areWaterReflectionsEnabled = true; }},
        }};

        constexpr std::array<HintPicture, 2> ScreenReflections = {{
            {"ScreenReflectionsOff", [](GameOptions& options) { options.graphics.areScreenReflectionsEnabled = false; }},
            {"ScreenReflectionsOn", [](GameOptions& options) { options.graphics.areScreenReflectionsEnabled = true; }},
        }};

        // With the pain effects, without which the colors do not come apart at all; their red edges belong to the interface,
        // which is not in these pictures.
        constexpr std::array<HintPicture, 2> ChromaticAberration = {{
            {"ChromaticAberrationOff", [](GameOptions&) {}},
            {"ChromaticAberrationOn",
             [](GameOptions& options)
             {
                 options.gameplay.arePainEffectsEnabled = true;
                 options.graphics.isChromaticAberrationEnabled = true;
             }},
        }};

        constexpr std::array<HintPicture, 2> Bloom = {{
            {"BloomOff", [](GameOptions& options) { options.graphics.isBloomEnabled = false; }},
            {"BloomOn", [](GameOptions& options) { options.graphics.isBloomEnabled = true; }},
        }};

        // Smoothed in one picture: TAA softens a picture that moves a little too, and only the blur must differ.
        template <bool Value>
        void ChooseMotionBlur(GameOptions& options)
        {
            options.graphics.antiAliasing = UI::GraphicsAntiAliasing::FXAA;
            options.graphics.isMotionBlurEnabled = Value;
        }

        constexpr std::array<HintPicture, 2> MotionBlur = {{
            {"MotionBlurOff", ChooseMotionBlur<false>},
            {"MotionBlurOn", ChooseMotionBlur<true>},
        }};

        // What the option does in the game: the red edges, and the colors that split if CHROMATIC ABERRATION is on too. The
        // arc of the blow stays without it.
        template <bool Value>
        void ChoosePainEffects(GameOptions& options)
        {
            options.graphics.isChromaticAberrationEnabled = true;
            options.gameplay.arePainEffectsEnabled = Value;
        }

        constexpr std::array<HintPicture, 2> PainEffects = {{
            {"PainEffectsOff", ChoosePainEffects<false>},
            {"PainEffectsOn", ChoosePainEffects<true>},
        }};

        constexpr std::array<HintPicture, 2> ItemOutlines = {{
            {"ItemOutlinesOff", [](GameOptions& options) { options.gameplay.arePickupOutlinesShown = false; }},
            {"ItemOutlinesOn", [](GameOptions& options) { options.gameplay.arePickupOutlinesShown = true; }},
        }};

        // One of every color.
        constexpr std::array<std::string_view, 4> ItemOutlinePickups = {"pickup_health_medium", "pickup_armor_large",
                                                                        "pickup_shells", "pickup_shotgun"};

        constexpr std::array<HintPicture, 2> HUD = {{
            {"HUDOff", [](GameOptions& options) { options.gameplay.isHUDShown = false; }},
            {"HUDOn", [](GameOptions& options) { options.gameplay.isHUDShown = true; }},
        }};

        constexpr std::array<HintPicture, 2> Crosshair = {{
            {"CrosshairOff", [](GameOptions& options) { options.gameplay.isCrosshairShown = false; }},
            {"CrosshairOn", [](GameOptions& options) { options.gameplay.isCrosshairShown = true; }},
        }};

        template <UI::CrosshairColor Value>
        void ChooseCrosshairColor(GameOptions& options)
        {
            options.gameplay.isCrosshairShown = true;
            options.gameplay.crosshairColor = Value;
        }

        constexpr std::array<HintPicture, 4> CrosshairColors = {{
            {"CrosshairColorWhite", ChooseCrosshairColor<UI::CrosshairColor::White>},
            {"CrosshairColorYellow", ChooseCrosshairColor<UI::CrosshairColor::Yellow>},
            {"CrosshairColorGreen", ChooseCrosshairColor<UI::CrosshairColor::Green>},
            {"CrosshairColorCyan", ChooseCrosshairColor<UI::CrosshairColor::Cyan>},
        }};

        template <bool Value>
        void ChooseHitMarkers(GameOptions& options)
        {
            options.gameplay.isCrosshairShown = true;
            options.gameplay.areHitMarkersShown = Value;
        }

        constexpr std::array<HintPicture, 2> HitMarkers = {{
            {"HitMarkersOff", ChooseHitMarkers<false>},
            {"HitMarkersOn", ChooseHitMarkers<true>},
        }};

        // Smoothed in one picture, as for motion blur: only the tear must differ. ADAPTIVE looks like ON.
        void ChooseVSync(GameOptions& options)
        {
            options.graphics.antiAliasing = UI::GraphicsAntiAliasing::FXAA;
        }

        constexpr std::array<HintPicture, 2> VSync = {{
            {.file = "VSyncOff", .choose = ChooseVSync, .isTorn = true},
            {.file = "VSyncOn", .choose = ChooseVSync},
        }};

        // The graveyard and the chapel: these parts of the level are finished, the pictures stay true.
        // VIEW is about single pixels: a small part of the screen shown large, the twigs of a bare tree before the sky, the
        // roofs behind it and the iron fence.
        constexpr std::array<double, 5> TwigsPlace = {1104.0, 1150.0, 40.0, 120.0, 10.0};
        constexpr float TwigsWidth = 294.0f / 1920.0f;
        constexpr glm::vec2 TwigsMiddle{0.411f, 0.432f};

        constexpr std::array<HintScene, 18> Scenes = {{
            // The tomb in the graveyard: its straight columns show the tear best.
            {.key = "v-sync",
             .place = {1104.0, 1050.0, 40.0, 82.0, 8.0},
             .moment = HintMoment::Turn,
             .width = 0.5f,
             .middle = {0.55f, 0.52f},
             .isWeaponShown = false,
             .isWindSeen = false,
             .pictures = VSync},
            {.key = "anti-aliasing",
             .place = TwigsPlace,
             .width = TwigsWidth,
             .middle = TwigsMiddle,
             .pictures = AntiAliasing},
            {.key = "upscaling",
             .place = TwigsPlace,
             .width = TwigsWidth,
             .middle = TwigsMiddle,
             .pictures = Upscaling},
            // Sacks at a wall of the chapel, close: the weave of the sackcloth and the stones show their texels.
            {.key = "texture-smoothing",
             .place = {64.0, 260.0, 40.0, 122.0, -28.0},
             .width = 0.32f,
             .middle = {0.43f, 0.46f},
             .isWeaponShown = false,
             .isWindSeen = false,
             .pictures = TextureSmoothing},
            // The shadow of a dog in the sun, close: on the flagstones of the square, a rough ground would hide its edge.
            {.key = "dynamic-shadows",
             .place = {740.0, -2740.0, -22.0, 90.0, -32.0},
             .dogDistance = 2.0f,
             .width = 0.42f,
             .middle = {0.42f, 0.6f},
             .isWeaponShown = false,
             .isWindSeen = false,
             .pictures = Shadows},
            // The sun through the barred windows of the chapel, from below: the beams fall slanting down to the left.
            {.key = "light-shafts",
             .place = {500.0, 400.0, 40.0, 340.0, 18.0},
             .width = 0.8f,
             .middle = {0.41f, 0.5f},
             .isWeaponShown = false,
             .pictures = LightShafts},
            // Sacks at a wall of the chapel in the light of the lanterns: the shade under them and along the wall.
            {.key = "ambient-occlusion",
             .place = {64.0, 260.0, 40.0, 122.0, -28.0},
             .width = 0.32f,
             .middle = {0.43f, 0.46f},
             .isWeaponShown = false,
             .isWindSeen = false,
             .pictures = AmbientOcclusion},
            // The chapel in the lake, from the shore at the bridge.
            {.key = "water-reflections",
             .place = {0.0, -1960.0, -22.0, 78.0, 0.0},
             .isWeaponShown = false,
             .isWindSeen = false,
             .pictures = WaterReflections},
            // A dog in a puddle: the puddles are all on the square of the town.
            {.key = "screen-reflections",
             .place = {427.0, -2706.0, -22.0, 90.0, -22.0},
             .dogDistance = 4.0f,
             .width = 0.85f,
             .middle = {0.5f, 0.45f},
             .isWeaponShown = false,
             .isWindSeen = false,
             .pictures = ScreenReflections},
            // The bright windows over the altar of the dark chapel.
            {.key = "bloom",
             .place = {384.0, 1100.0, 40.0, 90.0, 16.0},
             .width = 0.7f,
             .middle = {0.5f, 0.52f},
             .isWeaponShown = false,
             .pictures = Bloom},
            // The weapon stays sharp: it moves with the eyes.
            {.key = "motion-blur",
             .place = {1104.0, 700.0, 40.0, 90.0, 5.0},
             .moment = HintMoment::Turn,
             .pictures = MotionBlur},
            {.key = "chromatic-aberration",
             .place = {1104.0, 920.0, 40.0, 90.0, -8.0},
             .moment = HintMoment::Blow,
             .dogDistance = 2.3f,
             .pictures = ChromaticAberration},
            // The rest of GAMEPLAY is about the interface over the picture: the only scenes that show it.
            {.key = "pain-effects",
             .place = {1104.0, 920.0, 40.0, 90.0, -8.0},
             .moment = HintMoment::Blow,
             .dogDistance = 2.3f,
             .isInterfaceShown = true,
             .pictures = PainEffects},
            // On the flagstones of the square: in the grass the small things would be lost.
            {.key = "item-outlines",
             .place = {384.0, -2430.0, -22.0, 90.0, -10.0},
             .pickups = ItemOutlinePickups,
             .pickupDistance = 3.2f,
             .width = 0.72f,
             .middle = {0.5f, 0.42f},
             .isWeaponShown = false,
             .isWindSeen = false,
             .pictures = ItemOutlines},
            {.key = "hud",
             .place = {1104.0, 920.0, 40.0, 90.0, 0.0},
             .isInterfaceShown = true,
             .isShotgunHeld = true,
             .pictures = HUD},
            {.key = "crosshair",
             .place = {1104.0, 920.0, 40.0, 90.0, 0.0},
             .width = 0.3f,
             .isInterfaceShown = true,
             .isShotgunHeld = true,
             .isWindSeen = false,
             .pictures = Crosshair},
            {.key = "crosshair-color",
             .place = {1104.0, 920.0, 40.0, 90.0, 0.0},
             .width = 0.12f,
             .isInterfaceShown = true,
             .isShotgunHeld = true,
             .isWindSeen = false,
             .pictures = CrosshairColors},
            {.key = "hit-markers",
             .place = {1104.0, 920.0, 40.0, 90.0, -17.0},
             .moment = HintMoment::Shot,
             .dogDistance = 4.0f,
             .width = 0.36f,
             .middle = {0.57f, 0.47f},
             .isInterfaceShown = true,
             .isShotgunHeld = true,
             .isWindSeen = false,
             .pictures = HitMarkers},
        }};
    }

    std::span<const HintScene> GetHintScenes()
    {
        return Scenes;
    }

    UI::GameOptions GetHintPictureOptions(UI::GameOptions options)
    {
        UI::GraphicsOptions& graphics = options.graphics;
        graphics.fieldOfView = 90;
        graphics.renderScale = 100;
        graphics.upscaling = UI::GraphicsUpscaling::Bilinear;
        graphics.antiAliasing = UI::GraphicsAntiAliasing::TAA;
        graphics.areTexturesSmoothed = false;
        graphics.shadows = UI::GraphicsQuality::High;
        graphics.areLightShaftsEnabled = true;
        graphics.isAmbientOcclusionEnabled = true;
        graphics.areWaterReflectionsEnabled = true;
        graphics.areScreenReflectionsEnabled = true;
        graphics.isBloomEnabled = false;
        graphics.isMotionBlurEnabled = false;
        graphics.isVignetteEnabled = false;
        graphics.isChromaticAberrationEnabled = false;
        graphics.isFilmGrainEnabled = false;

        options.display.isFPSShown = false;
        options.display.brightness = UI::OptionStepCount / 2;
        options.gameplay = {};
        options.gameplay.isHUDShown = false;
        options.gameplay.isCrosshairShown = false;
        options.gameplay.areHitMarkersShown = false;
        options.gameplay.arePainEffectsEnabled = false;
        return options;
    }

    Core::Image CutHintPicture(const Core::Image& frame, float width, glm::vec2 middle)
    {
        const auto scale = [width](int size)
        {
            return std::clamp(static_cast<int>(std::lround(static_cast<float>(size) * width)), 1, size);
        };
        Core::Image cut{.width = scale(frame.width), .height = scale(frame.height)};
        // The bottom left corner; the rows of an image go from the bottom up, as the middle is given.
        const auto findCorner = [](int size, int cutSize, float place)
        {
            const float corner = static_cast<float>(size) * place - static_cast<float>(cutSize) * 0.5f;
            return std::clamp(static_cast<int>(std::lround(corner)), 0, size - cutSize);
        };
        const int left = findCorner(frame.width, cut.width, middle.x);
        const int bottom = findCorner(frame.height, cut.height, middle.y);

        const std::size_t rowSize = static_cast<std::size_t>(cut.width) * Core::ImageChannelCount;
        cut.pixels.reserve(rowSize * static_cast<std::size_t>(cut.height));
        for (int row = bottom; row < bottom + cut.height; ++row)
        {
            const std::size_t start = (static_cast<std::size_t>(row) * static_cast<std::size_t>(frame.width) +
                                       static_cast<std::size_t>(left)) * Core::ImageChannelCount;
            const auto first = frame.pixels.begin() + static_cast<std::ptrdiff_t>(start);
            cut.pixels.insert(cut.pixels.end(), first, first + static_cast<std::ptrdiff_t>(rowSize));
        }
        return cut;
    }

    Core::Image TearHintPicture(const Core::Image& older, const Core::Image& newer)
    {
        // The rows go from the bottom up: up to the tear, a little under the middle, those of the newer frame stay.
        constexpr float TearHeight = 0.46f;
        Core::Image torn = newer;
        const auto rows = static_cast<std::size_t>(static_cast<float>(newer.height) * TearHeight);
        const std::size_t start = rows * static_cast<std::size_t>(newer.width) * Core::ImageChannelCount;
        std::ranges::copy(std::span(older.pixels).subspan(start), torn.pixels.begin() + static_cast<std::ptrdiff_t>(start));
        return torn;
    }

    HintPictureRun::HintPictureRun(std::span<const std::string> keys)
    {
        for (const HintScene& scene : Scenes)
            if (keys.empty() || std::ranges::find(keys, scene.key) != keys.end())
                m_scenes.push_back(&scene);
    }

    HintPictureRun::Command HintPictureRun::GetCommand() const
    {
        if (IsDone())
            return {};
        Command command;
        if (!m_isStopped)
        {
            command.isSceneStart = m_frame == 0;
            // The scene plays with the options of its first picture.
            command.isPictureStart = m_frame == 0;
            command.isBlowDue = GetScene().moment == HintMoment::Blow && m_frame == PlayFrames - BlowFrames;
            command.isShotDue = GetScene().moment == HintMoment::Shot && m_frame == PlayFrames - ShotFrames;
            return command;
        }
        command.isStopped = true;
        command.isPictureStart = m_frame == 0;
        command.isSaveDue = m_frame == SettleFrames - 1;
        command.isKeepDue = GetPicture().isTorn && m_frame == SettleFrames - 1 - TearFrames;
        if (GetScene().moment == HintMoment::Turn)
        {
            // First away to where the turn begins, there everything settles; then back, a step a frame.
            if (m_frame == 0)
                command.turn = -TurnDegrees * static_cast<float>(TurnFrames);
            else if (m_frame >= SettleFrames - TurnFrames)
                command.turn = TurnDegrees;
        }
        return command;
    }

    void HintPictureRun::Advance()
    {
        if (IsDone())
            return;
        ++m_frame;
        if (m_frame < (m_isStopped ? SettleFrames : PlayFrames))
            return;
        m_frame = 0;
        // The moment has come: from here on the pictures of the scene, one after another.
        if (!m_isStopped)
        {
            m_isStopped = true;
            return;
        }
        if (++m_picture < GetScene().pictures.size())
            return;
        m_picture = 0;
        m_isStopped = false;
        ++m_scene;
    }
}
