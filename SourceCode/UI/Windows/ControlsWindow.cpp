#include "UI/Windows/ControlsWindow.h"

#include "Input/InputNames.h"
#include "UI/UIScale.h"

#include <imgui.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

namespace Abomination::UI
{
    namespace
    {
        // The window opens for the first time in the middle of the default window.
        constexpr ImVec2 InitialPosition(560.0f, 120.0f);

        // A table of two columns, the action and its keys. Table flags:
        //   RowBg          - every second row a little darker, so a long row is easy to follow;
        //   BordersInnerV  - a line between the columns;
        //   SizingFixedFit - each column as wide as its widest text.
        constexpr ImGuiTableFlags TableFlags =
            ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingFixedFit;

        // Starts a table of the window. Every table gets the same width of the first column, so the keys of all the groups
        // stand in one line under each other.
        bool BeginControlsTable(const char* id, float actionColumnWidth)
        {
            if (!ImGui::BeginTable(id, 2, TableFlags))
                return false;
            ImGui::TableSetupColumn("Action", ImGuiTableColumnFlags_WidthFixed, actionColumnWidth);
            ImGui::TableSetupColumn("Keys", ImGuiTableColumnFlags_WidthFixed);
            return true;
        }

        void DrawRow(std::string_view action, std::string_view keys)
        {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(action.data(), action.data() + action.size());
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(keys.data(), keys.data() + keys.size());
        }
    }

    void DrawControlsWindow(bool* isOpen, const Input::InputBindings& bindings)
    {
        ImGui::SetNextWindowPos(ScaleToUI(InitialPosition), ImGuiCond_FirstUseEver);
        // AlwaysAutoResize: the window fits the table; there is nothing to scroll.
        if (!ImGui::Begin("Controls", isOpen, ImGuiWindowFlags_AlwaysAutoResize))
        {
            ImGui::End();
            return;
        }

        // The widest name of an action, and of the other rows below.
        float actionColumnWidth = ImGui::CalcTextSize("Start again after GAME OVER").x;
        for (std::size_t index = 0; index < Input::ActionCount; ++index)
        {
            const std::string_view name = Input::DescribeAction(static_cast<Input::Action>(index)).name;
            actionColumnWidth = std::max(actionColumnWidth, ImGui::CalcTextSize(name.data(), name.data() + name.size()).x);
        }

        // The actions come in groups in the order of Input::Action; a new group starts a new table under its title.
        std::string_view group;
        bool isTableOpen = false;
        for (std::size_t index = 0; index < Input::ActionCount; ++index)
        {
            const auto action = static_cast<Input::Action>(index);
            const Input::ActionDescription description = Input::DescribeAction(action);
            if (description.group != group)
            {
                if (isTableOpen)
                    ImGui::EndTable();
                group = description.group;
                ImGui::SeparatorText(std::string(group).c_str());
                isTableOpen = BeginControlsTable(group.data(), actionColumnWidth);
            }
            if (!isTableOpen)
                continue;

            // Several bindings of one action: "Left Alt + Enter, Right Alt + Enter".
            std::string keys;
            for (const Input::InputBinding& binding : bindings.GetBindings(action))
                keys += (keys.empty() ? "" : ", ") + Input::FormatBinding(binding);
            DrawRow(description.name, keys.empty() ? "-" : keys);
        }
        if (isTableOpen)
            ImGui::EndTable();

        // What no action stands for.
        ImGui::SeparatorText("Other");
        if (BeginControlsTable("Other", actionColumnWidth))
        {
            DrawRow("Look around", "Mouse, right stick");
            DrawRow("Start again after GAME OVER", "Any key or button");
            DrawRow("Restart the level", "Levels > Restart level");
            ImGui::EndTable();
        }

        ImGui::End();
    }
}
