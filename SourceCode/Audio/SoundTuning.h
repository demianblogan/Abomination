#pragma once

#include <expected>
#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace Abomination::Audio
{
    // The volume of every sound as tuned by ear in the Audio window of the debug overlay, by its name: the name of a sound
    // event ("Sounds/Weapons/Shotgun/Fire") or the path of a stream ("Music/MainMenuTheme.mp3"). It multiplies the volume
    // the code gives the sound (a sound not in it plays at 1), before the group and the master: a shot too loud is
    // turned down here without touching the code.
    //
    // std::less<> lets a std::string_view look a name up without making a std::string of it.
    using SoundTuning = std::map<std::string, float, std::less<>>;

    // The tuning from the text of its file (Assets/Settings/Sounds.settings): one sound a line, "name = volume"; empty
    // lines and lines starting with # (comments) are skipped. Returns the first line it cannot read, as
    // "line 4: no volume after the name".
    [[nodiscard]] std::expected<SoundTuning, std::string> ParseSoundTuning(std::string_view text);

    // The text of the file with the tuning, the names in alphabetical order (the sounds of a folder together). The comment
    // at the top of oldText (its first lines that start with #, what the file is) is kept above them.
    [[nodiscard]] std::string FormatSoundTuning(const SoundTuning& tuning, std::string_view oldText);

    // The tuned volume of a sound: 1 for a sound not tuned.
    [[nodiscard]] float FindTunedVolume(const SoundTuning& tuning, std::string_view name);
}
