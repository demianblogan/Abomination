#pragma once

#include "Core/Files/Image.h"
#include "UI/GameOptions.h"

#include <glm/vec2.hpp>

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Abomination
{
    // Taking the pictures of the hints of the options (--hint-pictures, see Tools/HintPictures/Take.ps1): one run of the
    // game that goes from scene to scene of the level by itself and saves what every value of an option looks like.
    //
    // All pictures of an option must show the same moment, so that nothing but the option changes between them: the same
    // clouds, the same leaves in the air, the same instant of a blow. Playing the scene again for every value would not
    // give that (the game draws random numbers all the time). So the scene is played once, and at its moment the game
    // stops: the frame stands still, and is drawn again and again with one value of the option after another.
    //
    //   play (PlayFrames)  ->  the moment: stop  ->  value 1: settle, save  ->  value 2: settle, save  ->  next scene
    //
    // Settling: anti-aliasing over several frames, the clouds and the eye adaptation need a while to show a new value.

    // What happens in a scene just before it stops.
    enum class HintMoment
    {
        // Nothing: the player stands and looks.
        Still,
        // The player has just been hurt by what stands in front of them.
        Blow,
        // The player stands and turns their head: the game has stopped, but the eyes turn for the last frames before every
        // picture and look, in the frame that is saved, exactly where the scene says.
        Turn,
        // The player shoots the shotgun at what stands in front of them. Without the blood it would lose: on the picture its
        // drops look like marks of a blow on the screen.
        Shot,
    };

    // One picture: the file it is saved as (without ".png") and the value of the option it shows.
    struct HintPicture
    {
        std::string_view file;
        void (*choose)(UI::GameOptions& options);

        // Torn in two, as a monitor shows a turn without V-Sync: the upper part of the screen is still an older frame. The
        // game cannot see that itself (the monitor tears the picture), so it is put together from two frames of the turn.
        bool isTorn = false;
    };

    struct HintScene
    {
        // To take only some of the scenes: --hint-pictures=chromatic-aberration.
        std::string_view key;

        // Where the player stands and looks, as in --start: x, y, z, angle, pitch.
        std::array<double, 5> place{};
        HintMoment moment = HintMoment::Still;

        // A dog standing still in front of the player, so many meters away; 0 for none.
        float dogDistance = 0.0f;

        // Things to pick up in a row in front of the player, by their classes in the map (see Gameplay::PickupKind), one
        // meter apart; the middle one so many meters away.
        std::span<const std::string_view> pickups;
        float pickupDistance = 3.0f;

        // The part of the screen the picture shows: its width (1: the whole screen; the height goes with it) and its
        // middle, from the bottom left corner (0, 0) to the top right one (1, 1).
        float width = 1.0f;
        glm::vec2 middle{0.5f};

        // Whether the interface is in the picture: the HUD, the red edges and the arc of a blow. Only where the picture is
        // about it: anywhere else it takes the eye away from the option.
        bool isInterfaceShown = false;

        // Whether the weapon in the hands is in the picture; it hides a good part of it. And whether it is the shotgun: the
        // axe has no corner marks around the crosshair.
        bool isWeaponShown = true;
        bool isShotgunHeld = false;

        // Whether the wind carries fog and leaves through the picture: not where they would lie over what it shows.
        bool isWindSeen = true;

        std::span<const HintPicture> pictures;
    };

    [[nodiscard]] std::span<const HintScene> GetHintScenes();

    // The options every picture starts from: the player's own, with the lighting at its best, no upscaling, every post
    // effect off and nothing of the HUD on the screen. Then HintPicture::choose sets the one value the picture shows, so
    // two effects never mix in a picture.
    [[nodiscard]] UI::GameOptions GetHintPictureOptions(UI::GameOptions options);

    // The part of a picture described by HintScene::width and middle, moved inside if it would stick out.
    [[nodiscard]] Core::Image CutHintPicture(const Core::Image& frame, float width, glm::vec2 middle);

    // A torn picture (see HintPicture::isTorn): the rows of older above the tear, those of newer below it. Both frames of the
    // same size.
    [[nodiscard]] Core::Image TearHintPicture(const Core::Image& older, const Core::Image& newer);

    // Which scene and picture it is now; the application does what it says every frame (see Application::UpdateHintPictures).
    class HintPictureRun
    {
    public:
        // The game counts every frame as 1 / FrameRate seconds, however long drawing it takes.
        static constexpr int FrameRate = 60;
        // How long a scene plays before its moment, how long before the stop the blow lands, how long a value settles.
        static constexpr int PlayFrames = 120;
        static constexpr int BlowFrames = 5;
        // How long before the stop the shot: the last frame, so the picture has the first moment of its flash and tells what
        // the red dots of the pellets come from.
        static constexpr int ShotFrames = 1;
        // (FSR 3 at a third of the size gathers a pixel over 72 frames).
        static constexpr int SettleFrames = 90;
        // A turn of the head: how many frames before the picture it begins, and how far it goes every frame (degrees to the
        // left): 180 a second, a player looking round quickly.
        static constexpr int TurnFrames = 8;
        static constexpr float TurnDegrees = 3.0f;
        // How many frames older the upper part of a torn picture is: far enough apart to see at a glance.
        static constexpr int TearFrames = 2;

        // What to do in a frame.
        struct Command
        {
            // The scene has just begun: put the player and the dog in their places.
            bool isSceneStart = false;
            // The blow lands in this frame.
            bool isBlowDue = false;
            // The player shoots in this frame (see ShotFrames).
            bool isShotDue = false;
            // The game stands still.
            bool isStopped = false;
            // The value shown has just changed: apply its options.
            bool isPictureStart = false;
            // How far the eyes turn in this frame (degrees, to the left).
            float turn = 0.0f;
            // The frame is kept once it is drawn: the older part of a torn picture.
            bool isKeepDue = false;
            // The frame is saved once it is drawn.
            bool isSaveDue = false;
        };

        // keys: the scenes to take (see HintScene::key); empty for all of them. Unknown keys are left out.
        explicit HintPictureRun(std::span<const std::string> keys);

        [[nodiscard]] bool IsDone() const { return m_scene >= m_scenes.size(); }
        [[nodiscard]] const HintScene& GetScene() const { return *m_scenes[m_scene]; }
        // While the scene plays: its first picture.
        [[nodiscard]] const HintPicture& GetPicture() const { return GetScene().pictures[m_picture]; }

        // What to do in the current frame.
        [[nodiscard]] Command GetCommand() const;
        // After the frame is drawn (and saved).
        void Advance();

    private:
        std::vector<const HintScene*> m_scenes;
        std::size_t m_scene = 0;
        std::size_t m_picture = 0;
        // The frame of the scene while it plays, then of the picture while it settles.
        bool m_isStopped = false;
        int m_frame = 0;
    };

    // The folder of the pictures, next to the executable.
    inline constexpr std::string_view HintPictureDirectoryName = "HintPictures";
}
