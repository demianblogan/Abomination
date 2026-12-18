#include "UI/LoadingScreen.h"

#include "Core/Logging/Log.h"
#include "UI/StyleValues.h"

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>

#include <cmath>
#include <format>
#include <numbers>

namespace Abomination::UI
{
    namespace
    {
        // PRESS ANY KEY breathes between PressLowOpacity and 1, once every PressBreathTime seconds, like the hint of the
        // death screen; it starts fully seen.
        constexpr float PressLowOpacity = 0.45f;
        constexpr float PressBreathTime = 1.6f;

        // The document lies in Assets/UI and RmlUi reads the paths in it from there; the paths of the episode are from
        // the assets folder, one up.
        std::string FromDocument(const std::string& assetsPath)
        {
            return "../" + assetsPath;
        }
    }

    LoadingScreen LoadingScreen::Load(Rml::Context& context, const std::string& documentPath)
    {
        LoadingScreen screen;
        screen.m_document = context.LoadDocument(documentPath);
        if (screen.m_document == nullptr)
        {
            Core::Log::Write(Core::LogCategory::UI, Core::LogLevel::Warning, "Loading screen not loaded: {}", documentPath);
            return screen;
        }

        Rml::ElementDocument& document = *screen.m_document;
        screen.m_picture = document.GetElementById("picture");
        screen.m_topBar = document.GetElementById("top-bar");
        screen.m_bottomBar = document.GetElementById("bottom-bar");
        screen.m_levelNumber = document.GetElementById("level-number");
        screen.m_levelName = document.GetElementById("level-name");
        screen.m_loading = document.GetElementById("loading");
        screen.m_fill = document.GetElementById("fill");
        screen.m_press = document.GetElementById("press");
        return screen;
    }

    void LoadingScreen::SetShown(bool isShown)
    {
        m_isShown = isShown;
        if (m_document != nullptr)
            UI::SetShown(*m_document, isShown);
    }

    void LoadingScreen::SetLevel(const LoadingLevel& level)
    {
        if (m_document == nullptr)
            return;

        m_isLoaded = false;
        m_loadedTime = 0.0f;
        m_levelNumber->SetInnerRML(std::format("LEVEL {}", level.number));
        m_levelName->SetInnerRML(level.name);

        // An img with no picture would ask RmlUi for a file named "": hidden instead, the black of the body shows.
        SetProperty(m_picture, "display", level.picturePath.empty() ? "none" : "block");
        if (!level.picturePath.empty())
            m_picture->SetAttribute("src", FromDocument(level.picturePath));

        // The same picture for both bars, the bottom one upside down: its outer edge goes to the bottom of the screen.
        const std::string bar = FromDocument(level.barPath);
        SetProperty(m_topBar, "decorator", level.barPath.empty() ? "none" : std::format("image({})", bar));
        SetProperty(m_bottomBar, "decorator", level.barPath.empty() ? "none" : std::format("image({} flip-vertical)", bar));

        SetProperty(m_loading, "display", "block");
        SetProperty(m_press, "display", "none");
    }

    void LoadingScreen::SetLoaded()
    {
        if (m_document == nullptr)
            return;

        m_isLoaded = true;
        m_loadedTime = 0.0f;
        SetProperty(m_loading, "display", "none");
        SetProperty(m_press, "display", "block");
        SetOpacity(m_press, 1.0f);
    }

    void LoadingScreen::Update(float deltaTime)
    {
        if (m_document == nullptr || !m_isLoaded)
            return;

        // A cosine from 1 down to PressLowOpacity and back: (1 + cos) / 2 goes 1 -> 0 -> 1 over one breath.
        m_loadedTime += deltaTime;
        const float breath = 0.5f + 0.5f * std::cos(m_loadedTime * 2.0f * std::numbers::pi_v<float> / PressBreathTime);
        SetOpacity(m_press, PressLowOpacity + (1.0f - PressLowOpacity) * breath);
    }

    std::optional<glm::vec4> LoadingScreen::GetFillRect() const
    {
        if (m_fill == nullptr || !m_isShown || m_isLoaded)
            return std::nullopt;

        const Rml::Vector2f offset = m_fill->GetAbsoluteOffset(Rml::BoxArea::Border);
        const Rml::Vector2f size = m_fill->GetBox().GetSize(Rml::BoxArea::Border);
        return glm::vec4(offset.x, offset.y, size.x, size.y);
    }
}
