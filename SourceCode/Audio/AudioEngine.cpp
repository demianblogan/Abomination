#include "Audio/AudioEngine.h"

#include "Audio/VoiceSelection.h"
#include "Core/Assets/AssetCache.h"
#include "Core/Logging/Log.h"
#include "Core/Math/Random.h"

#include <miniaudio.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>

namespace Abomination::Audio
{
    using Core::LogCategory;
    using Core::LogLevel;

    namespace
    {
        // How a 3D sound gets quieter with distance: at full volume up to MinimumDistance, then at half the volume at
        // twice that distance, a third at three times, ... (the "inverse" model, like in the real world), never quieter
        // than at MaximumDistance. Game meters.
        // MinimumDistance is of the sound (see SoundEvent::fullVolumeDistance).
        constexpr float MaximumDistance = 50.0f;

        // The muffle is a low-pass filter: it lets through the tones below its cutoff frequency and dampens the higher ones
        // (a sound heard through a wall). Unmuffled the cutoff is above what the ear hears, fully muffled only the low
        // rumble passes. The order of the filter is how steeply it dampens above the cutoff.
        constexpr double ClearCutoff = 20000.0;
        constexpr double MuffledCutoff = 500.0;
        constexpr ma_uint32 MuffleFilterOrder = 2;

        // What thick walls leave of the sounds of the outdoors in the middle of a building: the tones below this, at this
        // part of their volume.
        constexpr double IndoorsCutoff = 700.0;
        constexpr float IndoorsVolume = 0.45f;

        // Every group at its full volume, as the game starts.
        constexpr std::array<float, SoundGroupCount> MakeFullVolumes()
        {
            std::array<float, SoundGroupCount> volumes{};
            volumes.fill(1.0f);
            return volumes;
        }

        // The groups of the sounds of the world: muffled by a blow and slowed down with the time (see SetMuffle and
        // SetTimeScale). The voice of the player, the music's pitch and the interface stay as they are.
        bool IsOfTheWorld(SoundGroup group)
        {
            return group == SoundGroup::Effects || group == SoundGroup::Monsters || group == SoundGroup::Ambient;
        }

        // The cutoff for a muffle amount (0 to 1). The ear hears frequencies in proportions (an octave is twice the
        // frequency), so the cutoff moves evenly in proportions: at 0.5 it is the geometric middle, about 3200 Hz.
        double CalculateMuffleCutoff(float amount, double muffledCutoff = MuffledCutoff)
        {
            return ClearCutoff * std::pow(muffledCutoff / ClearCutoff, static_cast<double>(amount));
        }

        // One voice: a sound playing (or a free place for one).
        struct Voice
        {
            // A data source that reads the samples of a SoundClip where they are, without copying them. The clip must
            // stay in memory while the voice plays (see AudioEngine::RemoveSounds).
            ma_audio_buffer_ref buffer{};

            // The playing sound: volume, pitch, position, and the mixing in miniaudio's thread.
            ma_sound sound{};

            // buffer and sound are set up and must be released.
            bool isInitialized = false;

            SoundHandle eventKey;
            std::uint64_t startOrder = 0;

            // Its volume without the volumeScale of Play and SetVoiceVolume.
            float baseVolume = 1.0f;

            // Its pitch without the slow motion (the random change and the pitchScale of Play), and whether the slow motion
            // changes it (an effect).
            float basePitch = 1.0f;
            bool isSlowed = false;
        };

        void ReleaseVoice(Voice& voice)
        {
            if (!voice.isInitialized)
                return;

            // ma_sound_uninit() also stops the sound and waits until miniaudio's thread no longer reads it.
            ma_sound_uninit(&voice.sound);
            ma_audio_buffer_ref_uninit(&voice.buffer);
            voice.isInitialized = false;
        }
    }

    struct AudioEngine::Implementation
    {
        explicit Implementation(const std::filesystem::path& assetsDirectory)
            : assetsDirectory(assetsDirectory)
            , sounds(assetsDirectory)
        {}

        ~Implementation()
        {
            for (Voice& voice : voices)
                ReleaseVoice(voice);
            for (std::size_t stream = 0; stream < streams.size(); ++stream)
                ReleaseStream(stream);

            // The groups after the voices that play into them, the engine last.
            if (hasDevice)
            {
                ma_sound_group_uninit(&outdoors);
                ma_lpf_node_uninit(&outdoorsFilter, nullptr);
                for (ma_sound_group& group : groups)
                    ma_sound_group_uninit(&group);
                ma_lpf_node_uninit(&muffleFilter, nullptr);
                ma_engine_uninit(&engine);
            }
        }

        // Neither copied nor moved: miniaudio points into it (see m_implementation).
        Implementation(const Implementation&) = delete;
        Implementation& operator=(const Implementation&) = delete;

        // The folder all sound paths are relative to (the streams are opened from there by miniaudio itself).
        std::filesystem::path assetsDirectory;

        SoundStore sounds;

        // The sound events, by name ("Sounds/Weapons/Shotgun/Fire"): whoever plays one keeps its handle.
        Core::AssetCache<SoundEvent> events;

        // The miniaudio engine: the sound card, the mixer, the listener.
        ma_engine engine{};
        bool hasDevice = false;

        std::array<Voice, VoiceCount> voices{};

        // The streams (see PlayStream): sounds miniaudio reads from their files while they play, outside the voices,
        // and whether each is set up.
        std::array<ma_sound, static_cast<std::size_t>(Stream::Count)> streams{};
        std::array<bool, static_cast<std::size_t>(Stream::Count)> hasStreams{};
        // What each stream plays or played last.
        std::array<std::string, static_cast<std::size_t>(Stream::Count)> streamPaths;

        // The volumes tuned by ear (see SoundTuning).
        SoundTuning tuning;

        void ReleaseStream(std::size_t stream)
        {
            if (std::exchange(hasStreams[stream], false))
                ma_sound_uninit(&streams[stream]);
        }

        // Grows with every started voice (see VoiceInfo::startOrder); 0 means "no voice".
        std::uint64_t nextStartOrder = 1;

        float masterVolume = 1.0f;

        // One miniaudio sound group per SoundGroup: every voice plays into the group of its event, and the volume of a
        // group applies to all of its voices at once.
        std::array<ma_sound_group, SoundGroupCount> groups{};
        std::array<float, SoundGroupCount> groupVolumes = MakeFullVolumes();

        // The sounds of the outdoors (see SetIndoors): they play into a group of their own, which goes through a filter of its
        // own into the Ambient group. indoors: how much in a building the player is now.
        ma_sound_group outdoors{};
        ma_lpf_node outdoorsFilter{};
        float indoors = 0.0f;

        // The low-pass filter the effects and the music pass through on their way to the speakers (see SetMuffle): how
        // muffled it is now, and the two amounts asked for (of a blow, of the slow motion), the stronger of which it is.
        ma_lpf_node muffleFilter{};
        float muffle = 0.0f;
        float blowMuffle = 0.0f;
        float slowMuffle = 0.0f;

        // The speed of the world for the pitch of the effects (see SetSlowMotion).
        float timeScale = 1.0f;

        // The last listener given to SetListener(); looks along -Z like a new miniaudio listener.
        glm::vec3 listenerPosition{0.0f};
        glm::vec3 listenerForward{0.0f, 0.0f, -1.0f};

        // Chooses the variants and the pitch.
        Core::Random random;

        // Sets the muffle filter to the stronger of blowMuffle and slowMuffle.
        void ApplyMuffle();
    };

    AudioEngine::AudioEngine(const std::filesystem::path& assetsDirectory)
        : m_implementation(std::make_unique<Implementation>(assetsDirectory))
    {
        // The default configuration opens the default sound card of the system, in its own format.
        if (ma_engine_init(nullptr, &m_implementation->engine) != MA_SUCCESS)
        {
            Core::Log::Write(LogCategory::Audio, LogLevel::Warning, "No sound card could be started: the game runs silently");

            return;
        }

        m_implementation->hasDevice = true;

        // A group is a mixer channel between the voices and the master: 0 flags, attached to the engine (nullptr parent).
        for (ma_sound_group& group : m_implementation->groups)
            ma_sound_group_init(&m_implementation->engine, 0, nullptr, &group);

        // The sounds of the world (the effects, the monsters, the place) and the music go through the muffle filter to the
        // endpoint (the speakers); the voice and the interface go straight there. A miniaudio engine is a graph of nodes: every node sends its output into the input of another one.
        ma_engine* engine = &m_implementation->engine;
        const ma_lpf_node_config filterConfig = ma_lpf_node_config_init(ma_engine_get_channels(engine),
                                                                        ma_engine_get_sample_rate(engine), ClearCutoff,
                                                                        MuffleFilterOrder);
        ma_lpf_node_init(ma_engine_get_node_graph(engine), &filterConfig, nullptr, &m_implementation->muffleFilter);
        ma_node_attach_output_bus(&m_implementation->muffleFilter, 0, ma_engine_get_endpoint(engine), 0);
        for (const SoundGroup group :
             {SoundGroup::Effects, SoundGroup::Music, SoundGroup::Monsters, SoundGroup::Ambient})
        {
            ma_sound_group* soundGroup = &m_implementation->groups[static_cast<std::size_t>(group)];
            ma_node_attach_output_bus(soundGroup, 0, &m_implementation->muffleFilter, 0);
        }

        // The outdoors, into the Ambient group through a filter: outdoors -> outdoorsFilter -> Ambient -> muffleFilter. So the
        // volume of the group in the options, the pause and the muffle of a blow hold for them too.
        ma_sound_group_init(engine, 0, nullptr, &m_implementation->outdoors);
        ma_lpf_node_init(ma_engine_get_node_graph(engine), &filterConfig, nullptr, &m_implementation->outdoorsFilter);
        ma_node_attach_output_bus(&m_implementation->outdoors, 0, &m_implementation->outdoorsFilter, 0);
        ma_node_attach_output_bus(&m_implementation->outdoorsFilter, 0,
                                  &m_implementation->groups[static_cast<std::size_t>(SoundGroup::Ambient)], 0);

        Core::Log::Write(LogCategory::Audio, LogLevel::Info, "Audio started: {} Hz, {} channels",
                         ma_engine_get_sample_rate(&m_implementation->engine),
                         ma_engine_get_channels(&m_implementation->engine));
    }

    AudioEngine::~AudioEngine() = default;
    AudioEngine::AudioEngine(AudioEngine&& other) noexcept = default;
    AudioEngine& AudioEngine::operator=(AudioEngine&& other) noexcept = default;

    SoundHandle AudioEngine::LoadSound(const std::string& path, Core::AssetLifetime lifetime)
    {
        return m_implementation->sounds.Load(path, lifetime);
    }

    SoundEventHandle AudioEngine::LoadSoundEvent(const std::string& pathWithoutNumber, int variantCount,
                                                 SoundGroup group, Core::AssetLifetime lifetime)
    {
        Core::AssetCache<SoundEvent>& events = m_implementation->events;
        if (const std::optional<SoundEventHandle> loaded = events.Find(pathWithoutNumber); loaded.has_value())
        {
            events.ExtendLifetime(*loaded, lifetime);
            return *loaded;
        }

        SoundEvent event{.group = group, .tunedVolume = FindTunedVolume(m_implementation->tuning, pathWithoutNumber)};
        for (int variant = 1; variant <= variantCount; ++variant)
            event.variants.push_back(LoadSound(pathWithoutNumber + std::to_string(variant) + ".ogg", lifetime));

        return events.Add(pathWithoutNumber, std::move(event), lifetime);
    }

    SoundEvent* AudioEngine::GetSoundEvent(SoundEventHandle handle)
    {
        return m_implementation->events.Get(handle);
    }

    const SoundEvent* AudioEngine::GetSoundEvent(SoundEventHandle handle) const
    {
        return m_implementation->events.Get(handle);
    }

    std::vector<std::pair<std::string, SoundEventHandle>> AudioEngine::ListSoundEvents() const
    {
        const Core::AssetCache<SoundEvent>& events = m_implementation->events;
        std::vector<std::pair<std::string, SoundEventHandle>> list;
        events.VisitAssets([&](const std::string& name, const SoundEvent&, Core::AssetLifetime)
        {
            list.emplace_back(name, *events.Find(name));
        });
        return list;
    }

    void AudioEngine::RemoveSounds(Core::AssetLifetime lifetime)
    {
        StopAll();
        m_implementation->sounds.RemoveAll(lifetime);
        m_implementation->events.RemoveAll(lifetime);
    }

    const SoundStore& AudioEngine::GetSounds() const noexcept
    {
        return m_implementation->sounds;
    }

    VoiceId AudioEngine::Play(SoundEventHandle eventHandle, std::optional<glm::vec3> position, bool isLooping,
                              float volumeScale, float pitchScale)
    {
        SoundEvent* event = GetSoundEvent(eventHandle);
        if (event == nullptr || event->variants.empty())
            return {};

        // Any variant but the one that played last (if there is another).
        const std::size_t count = event->variants.size();
        Core::Random& random = m_implementation->random;
        if (count == 1 || event->lastVariant >= count)
            event->lastVariant = random.GetIndex(count);
        else
            event->lastVariant = SkipLastVariant(random.GetIndex(count - 1), event->lastVariant);
        return StartVoice(*event, event->lastVariant, position, isLooping, volumeScale, pitchScale);
    }

    VoiceId AudioEngine::Play(const SoundEvent& event, std::optional<glm::vec3> position, bool isLooping, float volumeScale,
                              float pitchScale)
    {
        if (event.variants.empty())
            return {};
        return StartVoice(event, m_implementation->random.GetIndex(event.variants.size()), position, isLooping, volumeScale,
                          pitchScale);
    }

    VoiceId AudioEngine::StartVoice(const SoundEvent& event, std::size_t variantIndex, std::optional<glm::vec3> position,
                                    bool isLooping, float volumeScale, float pitchScale)
    {
        Implementation& state = *m_implementation;
        if (!state.hasDevice)
            return {};

        // The voice: an event at its limit replaces its oldest copy, otherwise a free voice or the oldest of all.
        std::array<VoiceInfo, VoiceCount> voiceInfos;
        for (std::size_t index = 0; index < VoiceCount; ++index)
        {
            const Voice& voice = state.voices[index];
            voiceInfos[index] = {
                .isPlaying = voice.isInitialized && ma_sound_is_playing(&voice.sound),
                .eventKey = voice.eventKey,
                .startOrder = voice.startOrder,
            };
        }
        const std::size_t voiceIndex = ChooseVoice(voiceInfos, event.variants.front(), event.maxVoices);
        Voice& voice = state.voices[voiceIndex];
        ReleaseVoice(voice);

        const SoundHandle variant = event.variants[variantIndex];
        const SoundClip& clip = state.sounds.Get(variant);

        // The data source reads the samples of the clip in place. sampleRate is set after init: the init function of
        // this version has no parameter for it, and without it miniaudio would assume the rate of the sound card.
        ma_audio_buffer_ref_init(ma_format_f32, clip.channelCount, clip.samples.data(), clip.GetFrameCount(), &voice.buffer);
        voice.buffer.sampleRate = clip.sampleRate;

        // A 2D sound skips spatialization: it plays as recorded, whatever the listener does.
        const ma_uint32 flags = position.has_value() ? 0 : MA_SOUND_FLAG_NO_SPATIALIZATION;
        ma_sound_group* group =
            event.isOutdoors ? &state.outdoors : &state.groups[static_cast<std::size_t>(event.group)];
        if (ma_sound_init_from_data_source(&state.engine, &voice.buffer, flags, group, &voice.sound) != MA_SUCCESS)
        {
            ma_audio_buffer_ref_uninit(&voice.buffer);
            Core::Log::Write(LogCategory::Audio, LogLevel::Warning, "A sound could not be started");

            return {};
        }

        voice.isInitialized = true;
        voice.eventKey = event.variants.front();
        voice.startOrder = state.nextStartOrder++;

        voice.baseVolume = event.volume * event.tunedVolume;
        ma_sound_set_volume(&voice.sound, voice.baseVolume * volumeScale);
        voice.basePitch = pitchScale * (1.0f + state.random.GetFloat(-event.pitchVariation, event.pitchVariation));
        voice.isSlowed = IsOfTheWorld(event.group);
        ma_sound_set_pitch(&voice.sound, voice.basePitch * (voice.isSlowed ? state.timeScale : 1.0f));
        ma_sound_set_looping(&voice.sound, isLooping ? MA_TRUE : MA_FALSE);
        if (isLooping && clip.GetFrameCount() > 0)
            ma_sound_seek_to_pcm_frame(&voice.sound, state.random.GetIndex(clip.GetFrameCount()));
        if (position.has_value())
        {
            ma_sound_set_position(&voice.sound, position->x, position->y, position->z);
            ma_sound_set_min_distance(&voice.sound, event.fullVolumeDistance);
            ma_sound_set_max_distance(&voice.sound, MaximumDistance);
            ma_sound_set_directional_attenuation_factor(&voice.sound, event.panning);
        }

        ma_sound_start(&voice.sound);

        return {.index = voiceIndex, .startOrder = voice.startOrder};
    }

    void AudioEngine::Stop(VoiceId voiceId)
    {
        if (voiceId.startOrder == 0 || voiceId.index >= VoiceCount)
            return;

        Voice& voice = m_implementation->voices[voiceId.index];
        if (voice.startOrder == voiceId.startOrder)
            ReleaseVoice(voice);
    }

    void AudioEngine::FadeOut(VoiceId voiceId, float seconds)
    {
        if (voiceId.startOrder == 0 || voiceId.index >= VoiceCount)
            return;

        // miniaudio lowers the volume to 0 over the time and then stops the sound; a stopped voice is free for the next
        // Play(), like one that has played to its end.
        Voice& voice = m_implementation->voices[voiceId.index];
        if (voice.startOrder == voiceId.startOrder && voice.isInitialized)
            ma_sound_stop_with_fade_in_milliseconds(&voice.sound, static_cast<ma_uint64>(seconds * 1000.0f));
    }

    bool AudioEngine::IsPlaying(VoiceId voiceId) const
    {
        if (voiceId.startOrder == 0 || voiceId.index >= VoiceCount)
            return false;

        const Voice& voice = m_implementation->voices[voiceId.index];
        return voice.startOrder == voiceId.startOrder && voice.isInitialized && ma_sound_is_playing(&voice.sound);
    }

    void AudioEngine::SetVoiceVolume(VoiceId voiceId, float volumeScale)
    {
        if (!IsPlaying(voiceId))
            return;

        Voice& voice = m_implementation->voices[voiceId.index];
        ma_sound_set_volume(&voice.sound, voice.baseVolume * volumeScale);
    }

    void AudioEngine::SetVoicePosition(VoiceId voiceId, const glm::vec3& position)
    {
        if (IsPlaying(voiceId))
            ma_sound_set_position(&m_implementation->voices[voiceId.index].sound, position.x, position.y, position.z);
    }

    void AudioEngine::StopAll()
    {
        for (Voice& voice : m_implementation->voices)
            ReleaseVoice(voice);
    }

    void AudioEngine::PlayStream(Stream stream, const std::string& path, float fadeInSeconds, float volume)
    {
        Implementation& state = *m_implementation;
        const auto slot = static_cast<std::size_t>(stream);
        state.ReleaseStream(slot);
        state.streamPaths[slot] = path;
        if (!state.hasDevice)
            return;

        // MA_SOUND_FLAG_STREAM: the resource manager of the engine decodes the file a piece at a time in its own thread,
        // ahead of what is heard, instead of all of it now. A stream is in the head of the player (no position in the
        // world). The wide-character variant of the function: the folder of the game may have any letters in its path.
        const std::filesystem::path fullPath = state.assetsDirectory / path;
        constexpr ma_uint32 flags = MA_SOUND_FLAG_STREAM | MA_SOUND_FLAG_NO_SPATIALIZATION;
        // The bed of the place is the wind: a sound of the outdoors.
        ma_sound_group* group = stream == Stream::Music ? &state.groups[static_cast<std::size_t>(SoundGroup::Music)]
                                                        : &state.outdoors;
        ma_sound* sound = &state.streams[slot];
        if (ma_sound_init_from_file_w(&state.engine, fullPath.c_str(), flags, group, nullptr, sound) != MA_SUCCESS)
        {
            Core::Log::Write(LogCategory::Audio, LogLevel::Warning, "Stream not played: {} cannot be opened", path);
            return;
        }
        state.hasStreams[slot] = true;

        ma_sound_set_looping(sound, MA_TRUE);
        // Its volume as tuned; the fade below changes the volume of its own fader, which multiplies this one.
        ma_sound_set_volume(sound, FindTunedVolume(state.tuning, path));
        // From silence to volume over the time (-1 as the start would mean "from the volume it has now").
        ma_sound_set_fade_in_milliseconds(sound, 0.0f, volume, static_cast<ma_uint64>(fadeInSeconds * 1000.0f));
        ma_sound_start(sound);
        Core::Log::Write(LogCategory::Audio, LogLevel::Info, "Stream started: {}", path);
    }

    void AudioEngine::StopStream(Stream stream, float fadeOutSeconds)
    {
        // The sound stays set up while it fades; the next PlayStream() of the stream or the end of the engine releases it.
        Implementation& state = *m_implementation;
        const auto slot = static_cast<std::size_t>(stream);
        if (!state.hasStreams[slot])
            return;
        ma_sound_stop_with_fade_in_milliseconds(&state.streams[slot], static_cast<ma_uint64>(fadeOutSeconds * 1000.0f));
        Core::Log::Write(LogCategory::Audio, LogLevel::Info, "Stream fading out");
    }

    const std::string& AudioEngine::GetStreamPath(Stream stream) const
    {
        return m_implementation->streamPaths[static_cast<std::size_t>(stream)];
    }

    void AudioEngine::SetTuning(SoundTuning tuning)
    {
        m_implementation->tuning = std::move(tuning);
    }

    const SoundTuning& AudioEngine::GetTuning() const noexcept
    {
        return m_implementation->tuning;
    }

    void AudioEngine::TuneVolume(std::string_view name, float volume)
    {
        Implementation& state = *m_implementation;
        state.tuning.insert_or_assign(std::string(name), volume);

        // A voice of the event playing now keeps its volume; the next play has the new one.
        if (const std::optional<SoundEventHandle> event = state.events.Find(std::string(name)); event.has_value())
            state.events.Get(*event)->tunedVolume = volume;

        for (std::size_t stream = 0; stream < state.streams.size(); ++stream)
            if (state.hasStreams[stream] && state.streamPaths[stream] == name)
                ma_sound_set_volume(&state.streams[stream], volume);
    }

    void AudioEngine::SetListener(const glm::vec3& position, const glm::vec3& forward)
    {
        m_implementation->listenerPosition = position;
        m_implementation->listenerForward = forward;
        if (!m_implementation->hasDevice)
            return;

        // miniaudio uses the same axes as OpenGL and the game (right-handed, +Y up, a listener looks along -Z by
        // default), so the vectors are passed as they are. 0 is the index of the listener: there is only one.
        ma_engine* engine = &m_implementation->engine;
        ma_engine_listener_set_position(engine, 0, position.x, position.y, position.z);
        ma_engine_listener_set_direction(engine, 0, forward.x, forward.y, forward.z);
        ma_engine_listener_set_world_up(engine, 0, 0.0f, 1.0f, 0.0f);
    }

    glm::vec3 AudioEngine::GetListenerPosition() const noexcept
    {
        return m_implementation->listenerPosition;
    }

    glm::vec3 AudioEngine::GetListenerForward() const noexcept
    {
        return m_implementation->listenerForward;
    }

    void AudioEngine::SetMasterVolume(float volume)
    {
        m_implementation->masterVolume = std::clamp(volume, 0.0f, 1.0f);
        if (m_implementation->hasDevice)
            ma_engine_set_volume(&m_implementation->engine, m_implementation->masterVolume);
    }

    float AudioEngine::GetMasterVolume() const noexcept
    {
        return m_implementation->masterVolume;
    }

    void AudioEngine::SetGroupVolume(SoundGroup group, float volume)
    {
        const auto index = static_cast<std::size_t>(group);
        m_implementation->groupVolumes[index] = std::clamp(volume, 0.0f, 1.0f);
        if (m_implementation->hasDevice)
            ma_sound_group_set_volume(&m_implementation->groups[index], m_implementation->groupVolumes[index]);
    }

    float AudioEngine::GetGroupVolume(SoundGroup group) const noexcept
    {
        return m_implementation->groupVolumes[static_cast<std::size_t>(group)];
    }

    void AudioEngine::SetMuffle(float amount)
    {
        m_implementation->blowMuffle = std::clamp(amount, 0.0f, 1.0f);
        m_implementation->ApplyMuffle();
    }

    void AudioEngine::SetIndoors(float amount)
    {
        Implementation& state = *m_implementation;
        amount = std::clamp(amount, 0.0f, 1.0f);
        // Only when it has really changed, as for the muffle (see ApplyMuffle).
        if (std::abs(amount - state.indoors) < 0.01f && !(amount == 0.0f && state.indoors != 0.0f))
            return;

        state.indoors = amount;
        if (!state.hasDevice)
            return;
        ma_sound_group_set_volume(&state.outdoors, 1.0f + (IndoorsVolume - 1.0f) * amount);
        const ma_lpf_config config = ma_lpf_config_init(ma_format_f32, ma_engine_get_channels(&state.engine),
                                                        ma_engine_get_sample_rate(&state.engine),
                                                        CalculateMuffleCutoff(amount, IndoorsCutoff), MuffleFilterOrder);
        ma_lpf_node_reinit(&config, &state.outdoorsFilter);
    }

    void AudioEngine::SetGamePaused(bool isPaused)
    {
        if (!m_implementation->hasDevice)
            return;
        // A group is a node of the graph of miniaudio (see the constructor). A stopped node gives silence and does not read
        // its inputs at all: the voices playing into it are not read either, so each stays where it was, as a paused
        // record. Started again, they play on from there.
        for (std::size_t index = 0; index < SoundGroupCount; ++index)
            if (static_cast<SoundGroup>(index) != SoundGroup::Interface)
                ma_node_set_state(&m_implementation->groups[index], isPaused ? ma_node_state_stopped : ma_node_state_started);
    }

    void AudioEngine::SetSlowMotion(float timeScale, float muffle)
    {
        Implementation& state = *m_implementation;
        state.slowMuffle = std::clamp(muffle, 0.0f, 1.0f);
        state.ApplyMuffle();

        // The pitch of every effect that plays now follows the speed of the world (the new ones start with it). Only when
        // it has really changed: a pitch set every frame to the same value costs miniaudio nothing, but there is no need.
        timeScale = std::clamp(timeScale, 0.01f, 1.0f);
        if (std::abs(timeScale - state.timeScale) < 0.001f)
            return;
        state.timeScale = timeScale;
        for (Voice& voice : state.voices)
        {
            if (voice.isInitialized && voice.isSlowed)
                ma_sound_set_pitch(&voice.sound, voice.basePitch * timeScale);
        }
    }

    void AudioEngine::Implementation::ApplyMuffle()
    {
        Implementation& state = *this;
        const float amount = std::max(blowMuffle, slowMuffle);

        // Recalculating the filter costs a little and may click while sound plays through it, so it is done only when the
        // amount has really changed.
        if (std::abs(amount - state.muffle) < 0.01f && !(amount == 0.0f && state.muffle != 0.0f))
            return;

        state.muffle = amount;
        if (!state.hasDevice)
            return;

        const ma_lpf_config config = ma_lpf_config_init(ma_format_f32, ma_engine_get_channels(&state.engine),
                                                        ma_engine_get_sample_rate(&state.engine),
                                                        CalculateMuffleCutoff(amount), MuffleFilterOrder);
        ma_lpf_node_reinit(&config, &state.muffleFilter);
    }

    float AudioEngine::GetMuffle() const noexcept
    {
        return m_implementation->muffle;
    }

    std::size_t AudioEngine::GetPlayingVoiceCount() const
    {
        return static_cast<std::size_t>(std::ranges::count_if(m_implementation->voices, [](const Voice& voice)
        {
            return voice.isInitialized && ma_sound_is_playing(&voice.sound);
        }));
    }

    bool AudioEngine::HasDevice() const noexcept
    {
        return m_implementation->hasDevice;
    }
}
