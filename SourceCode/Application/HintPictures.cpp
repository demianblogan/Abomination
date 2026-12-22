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

        // The graveyard and the chapel: these parts of the level are finished, the pictures stay true.
        // VIEW is about single pixels: a small part of the screen shown large, the twigs of a bare tree before the sky, the
        // roofs behind it and the iron fence.
        constexpr std::array<double, 5> TwigsPlace = {1104.0, 1150.0, 40.0, 120.0, 10.0};
        constexpr float TwigsWidth = 294.0f / 1920.0f;
        constexpr glm::vec2 TwigsMiddle{0.411f, 0.432f};

        constexpr std::array<HintScene, 3> Scenes = {{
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
            {.key = "chromatic-aberration",
             .place = {1104.0, 920.0, 40.0, 90.0, -8.0},
             .moment = HintMoment::Blow,
             .dogDistance = 2.3f,
             .pictures = ChromaticAberration},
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
        graphics.shadows = UI::GraphicsQuality::High;
        graphics.clouds = UI::GraphicsQuality::High;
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
            return command;
        }
        command.isStopped = true;
        command.isPictureStart = m_frame == 0;
        command.isSaveDue = m_frame == SettleFrames - 1;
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
