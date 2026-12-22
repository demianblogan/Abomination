#include "UI/Windows/AudioWindow.h"

#include "Audio/SoundEvent.h"
#include "Core/Assets/AssetLifetime.h"
#include "UI/UIScale.h"
#include "UI/Widgets.h"

#include <glm/geometric.hpp>
#include <imgui.h>

#include <algorithm>
#include <cstddef>
#include <format>
#include <string>
#include <utility>
#include <vector>

namespace Abomination::UI
{
    namespace
    {
        // The window opens for the first time at the left edge, below the Player window.
        constexpr ImVec2 InitialPosition(10.0f, 560.0f);

        // The test sound is placed this far in front of the camera (meters).
        constexpr float TestSoundDistance = 3.0f;

        const std::string TestSoundPath = "Sounds/Debug/TestKnock.ogg";

        // Where a point is for the listener, in words: "3.2 m, in front, left".
        std::string DescribeDirection(const glm::vec3& listenerPosition, const glm::vec3& listenerForward,
                                      const glm::vec3& point)
        {
            const glm::vec3 toPoint = point - listenerPosition;
            const float distance = glm::length(toPoint);
            if (distance < 0.1f)
                return "at the listener";

            // The right of the listener is perpendicular to where they look and to the world up (+Y). The dot product
            // with a direction tells how much of toPoint goes that way: positive in front / to the right.
            const glm::vec3 forward = glm::normalize(listenerForward);
            const glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0.0f, 1.0f, 0.0f)));
            const float ahead = glm::dot(toPoint, forward) / distance;
            const float side = glm::dot(toPoint, right) / distance;

            // Within about 25 degrees of a direction it counts as straight that way (sin 25° is about 0.42).
            constexpr float Straight = 0.42f;
            std::string description = std::format("{:.1f} m", distance);
            if (ahead > Straight)
                description += ", in front";
            else if (ahead < -Straight)
                description += ", behind";
            if (side > Straight)
                description += ", right";
            else if (side < -Straight)
                description += ", left";

            return description;
        }
    }

    void AudioWindow::Draw(bool* isOpen, Audio::AudioEngine& audio, bool& isSaveRequested)
    {
        ImGui::SetNextWindowPos(ScaleToUI(InitialPosition), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("Audio", isOpen))
        {
            ImGui::End();
            return;
        }

        ImGui::Text("Sound card:     %s", audio.HasDevice() ? "yes" : "NONE (the game is silent)");
        ImGui::Text("Playing voices: %zu / %zu", audio.GetPlayingVoiceCount(), Audio::AudioEngine::VoiceCount);
        ImGui::SetItemTooltip("A voice is one sound playing. When all are busy, the oldest sound is cut off.");

        DrawVolumes(audio);
        DrawEverySound(audio, isSaveRequested);
        DrawTestSound(audio);
        DrawSoundList(audio);

        ImGui::End();
    }

    void AudioWindow::DrawVolumes(Audio::AudioEngine& audio)
    {
        // The volume a sound plays at is master x group x its own volume (see Audio::SoundGroup); the groups will be the
        // volume sliders of the options menu (0.8).
        ImGui::SeparatorText("Volume");
        float masterVolume = audio.GetMasterVolume();
        if (DrawSlider("Master", masterVolume, 0.0f, 1.0f, "%.2f", "Every sound of the game."))
            audio.SetMasterVolume(masterVolume);

        for (std::size_t index = 0; index < Audio::SoundGroupCount; ++index)
        {
            const auto group = static_cast<Audio::SoundGroup>(index);
            float volume = audio.GetGroupVolume(group);
            if (DrawSlider(Audio::SoundGroupNames[index].data(), volume, 0.0f, 1.0f, "%.2f"))
                audio.SetGroupVolume(group, volume);
        }
    }

    void AudioWindow::DrawEverySound(Audio::AudioEngine& audio, bool& isSaveRequested)
    {
        ImGui::SeparatorText("Every sound");
        ImGui::TextWrapped("Tune every sound by ear. Its volume here multiplies the one the code gives it; the group and "
                           "the master come on top. The sounds of a level are listed once it is loaded.");
        DrawSaveButton("Save sounds", isSaveRequested,
                       "Writes the volume of every sound tuned so far into Settings/Sounds.settings,\n"
                       "which the game reads as it starts (in the build and in the project).");

        // What is listed: the sound events and the streams (the music, the wind), each in its group, by name.
        struct Row
        {
            std::string name;
            Audio::SoundGroup group = Audio::SoundGroup::Effects;
            Audio::SoundEventHandle event;  // Invalid for a stream.
        };
        std::vector<Row> rows;
        for (const auto& [name, handle] : audio.ListSoundEvents())
            rows.push_back({.name = name, .group = audio.GetSoundEvent(handle)->group, .event = handle});
        for (const auto [stream, group] : {std::pair(Audio::Stream::Music, Audio::SoundGroup::Music),
                                           std::pair(Audio::Stream::Ambience, Audio::SoundGroup::Ambient)})
            if (const std::string& path = audio.GetStreamPath(stream); !path.empty())
                rows.push_back({.name = path, .group = group});
        std::ranges::sort(rows, {}, &Row::name);

        // A table per group: one row per sound. The flags give it borders between the columns and lighter and darker
        // rows. The event is played after the tables, so playing does not happen in the middle of reading the list.
        constexpr ImGuiTableFlags TableFlags =
            ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit;
        Audio::SoundEventHandle eventToPlay;
        for (std::size_t groupIndex = 0; groupIndex < Audio::SoundGroupCount; ++groupIndex)
        {
            const auto group = static_cast<Audio::SoundGroup>(groupIndex);
            const auto count = std::ranges::count(rows, group, &Row::group);
            // "###" keeps the id of the header the same while the count in its label changes.
            const std::string header =
                std::format("{} ({})###Group{}", Audio::SoundGroupNames[groupIndex], count, groupIndex);
            if (count == 0 || !ImGui::CollapsingHeader(header.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
                continue;

            ImGui::PushID(static_cast<int>(groupIndex));
            if (ImGui::BeginTable("Sounds", 4, TableFlags))
            {
                ImGui::TableSetupColumn("");
                ImGui::TableSetupColumn("Sound");
                ImGui::TableSetupColumn("Volume");
                ImGui::TableSetupColumn("Pitch +-");
                ImGui::TableHeadersRow();

                for (const Row& row : rows)
                {
                    if (row.group != group)
                        continue;
                    Audio::SoundEvent* event = audio.GetSoundEvent(row.event);
                    ImGui::PushID(row.name.c_str());
                    ImGui::TableNextRow();

                    ImGui::TableNextColumn();
                    if (event != nullptr && ImGui::SmallButton("Play"))
                        eventToPlay = row.event;

                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(row.name.c_str());
                    if (event == nullptr)
                        ImGui::SetItemTooltip("Read from its file while it plays, over and over (a stream).");
                    else if (event->variants.empty())
                        ImGui::SetItemTooltip("No sound files yet: the event plays nothing.");

                    // "##" hides the labels: the column headers say what the sliders are.
                    ImGui::TableNextColumn();
                    ImGui::SetNextItemWidth(ScaleToUI(140.0f));
                    float volume = Audio::FindTunedVolume(audio.GetTuning(), row.name);
                    if (ImGui::SliderFloat("##Volume", &volume, 0.0f, 2.0f, "%.2f"))
                        audio.TuneVolume(row.name, volume);
                    if (event != nullptr)
                        ImGui::SetItemTooltip("Times the volume the code gives it (%.2f), before the group and the master.\n"
                                              "1: as the code says; 2: twice as loud.",
                                              static_cast<double>(event->volume));
                    else
                        ImGui::SetItemTooltip("Its volume, before the group and the master. 1: as recorded.");

                    ImGui::TableNextColumn();
                    if (event != nullptr)
                    {
                        ImGui::SetNextItemWidth(ScaleToUI(100.0f));
                        ImGui::SliderFloat("##Pitch", &event->pitchVariation, 0.0f, 0.3f, "%.2f");
                        ImGui::SetItemTooltip("How much the pitch changes at random every play: 0.05 is up to 5%% lower\n"
                                              "or higher. Not saved: write the number into the code.");
                    }

                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            ImGui::PopID();
        }

        audio.Play(eventToPlay);
    }

    void AudioWindow::DrawTestSound(Audio::AudioEngine& audio)
    {
        ImGui::SeparatorText("3D test sound");

        if (ImGui::Button(m_isTestSoundPlaced ? "Move here" : "Place in front of the camera"))
        {
            audio.Stop(m_testVoice);

            // A 3D sound must not change its pitch at random while it is compared with itself, so no variation.
            const Audio::SoundEvent knock{
                .variants = {audio.LoadSound(TestSoundPath, Core::AssetLifetime::Global)},
                .pitchVariation = 0.0f,
            };
            m_testPosition = audio.GetListenerPosition() + glm::normalize(audio.GetListenerForward()) * TestSoundDistance;
            m_testVoice = audio.Play(knock, m_testPosition, true);
            m_isTestSoundPlaced = true;
        }
        ImGui::SetItemTooltip("A knock that repeats at one point in the world. Walk around it, turn away,\n"
                              "go farther: it moves between the ears and gets quieter. Headphones help.");

        if (!m_isTestSoundPlaced)
            return;

        ImGui::SameLine();
        if (ImGui::Button("Stop"))
        {
            audio.Stop(m_testVoice);
            m_isTestSoundPlaced = false;
            return;
        }

        const std::string where = DescribeDirection(audio.GetListenerPosition(), audio.GetListenerForward(), m_testPosition);
        ImGui::Text("The sound is %s", where.c_str());
    }

    void AudioWindow::DrawSoundList(Audio::AudioEngine& audio)
    {
        if (!ImGui::CollapsingHeader("Loaded files"))
            return;

        // The sounds are played after the list is drawn: playing does not change the list, but it keeps the visitor
        // free of side effects on the engine it reads.
        Audio::SoundHandle soundToPlay;
        bool isPlayRequested = false;

        audio.GetSounds().VisitSounds([&](const std::string& path, Audio::SoundHandle handle, const Audio::SoundClip& clip,
                                          bool isFallback, Core::AssetLifetime lifetime)
        {
            // PushID makes the "Play" buttons of different rows different for ImGui, although their labels are equal.
            ImGui::PushID(path.c_str());
            if (ImGui::SmallButton("Play"))
            {
                soundToPlay = handle;
                isPlayRequested = true;
            }
            ImGui::PopID();

            ImGui::SameLine();
            const double seconds = static_cast<double>(clip.GetFrameCount()) / clip.sampleRate;
            ImGui::Text("%s  %.2f s  %s%s", path.c_str(), seconds, Core::GetAssetLifetimeName(lifetime).data(),
                        isFallback ? "  MISSING (beep)" : "");
        });

        if (isPlayRequested)
            audio.Play(Audio::SoundEvent{.variants = {soundToPlay}, .pitchVariation = 0.0f});
    }
}
