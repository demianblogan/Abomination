#include "UI/MainMenu.h"

#include "Core/Logging/Log.h"
#include "UI/StyleValues.h"

#include <RmlUi/Core.h>

#include <string_view>
#include <utility>

namespace Abomination::UI
{
    namespace
    {
        // The items of the document (their ids) and what each of them chooses.
        struct MenuItem
        {
            std::string_view id;
            MainMenuChoice choice;
        };

        constexpr MenuItem MenuItems[] = {
            {"new-game", MainMenuChoice::NewGame},
            {"quit", MainMenuChoice::Quit},
        };
    }

    std::unique_ptr<MainMenu> MainMenu::Load(Rml::Context& context, const std::string& documentPath)
    {
        // The constructor is private, so not std::make_unique.
        std::unique_ptr<MainMenu> menu(new MainMenu());
        menu->m_document = context.LoadDocument(documentPath);
        if (menu->m_document == nullptr)
        {
            Core::Log::Write(Core::LogCategory::UI, Core::LogLevel::Warning, "Main menu not loaded: {}", documentPath);
            return menu;
        }

        // Every item reports its clicks to the menu. A click is the press and the release of the button over the same
        // element, as in any interface.
        for (const MenuItem& item : MenuItems)
            if (Rml::Element* element = menu->m_document->GetElementById(Rml::String(item.id)))
                element->AddEventListener(Rml::EventId::Click, menu.get());

        return menu;
    }

    MainMenu::~MainMenu()
    {
        // The document is destroyed by RmlUi itself when it shuts down (GameUI::Destroy); by then the listener is gone,
        // and a document never calls a listener while it is being destroyed. So nothing is removed here.
    }

    void MainMenu::SetShown(bool isShown)
    {
        if (m_document != nullptr)
            UI::SetShown(*m_document, isShown);
    }

    MainMenuChoice MainMenu::TakeChoice()
    {
        return std::exchange(m_choice, MainMenuChoice::None);
    }

    void MainMenu::ProcessEvent(Rml::Event& event)
    {
        const Rml::String& id = event.GetCurrentElement()->GetId();
        for (const MenuItem& item : MenuItems)
            if (id == item.id)
                m_choice = item.choice;
    }
}
