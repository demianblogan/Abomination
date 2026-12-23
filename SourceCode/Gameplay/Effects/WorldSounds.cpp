#include "Gameplay/Effects/WorldSounds.h"

#include "Core/Profiling/ProfileZone.h"
#include "Core/Scene/Transform.h"
#include "Gameplay/Effects/Wind.h"
#include "Gameplay/GameplayState.h"
#include "Renderer/Assets/ModelStore.h"
#include "Renderer/Fire.h"
#include "Renderer/ModelRenderer.h"
#include "World/CollisionTrace.h"

#include <glm/common.hpp>
#include <glm/exponential.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <string>

namespace Abomination::Gameplay
{
    namespace
    {
        // How often the places are looked at again (seconds): the player walks 1.4 m in that time at most.
        constexpr float LookInterval = 0.2f;

        // How fast volumes and the roof overhead go to where they should be (the share of the way per second: 5 closes 63% of
        // it in 0.2 s).
        constexpr float ApproachRate = 5.0f;
        constexpr float IndoorsRate = 3.0f;

        // Fires: how far one is heard, how many at once, how far apart two must be, and what is left of one behind a wall.
        constexpr float FireReach = 16.0f;
        constexpr std::size_t FireCount = 4;
        constexpr float FireSpacing = 1.5f;
        constexpr float FireBehindWall = 0.35f;
        constexpr float FireFadeOut = 0.4f;

        // A flame this high (meters) plays as loud as recorded and at its pitch: between a torch and a bonfire.
        constexpr float UsualFlameHeight = 0.4f;

        // How much nearer a sounding fire counts (see ChooseFires).
        constexpr float SoundingAdvantage = 0.8f;

        // The lake is heard this far from its nearest open water.
        constexpr float LakeReach = 45.0f;

        // The pauses between the calls of the crows (seconds).
        constexpr float ShortestCrowPause = 7.0f;
        constexpr float LongestCrowPause = 20.0f;

        // A crow calls from where it flies, but is heard as if it were this near: at its real distance (30 to 100 m) the sound
        // engine would leave nothing of it.
        constexpr float NearestCrow = 9.0f;
        constexpr float FarthestCrow = 18.0f;
        constexpr float CrowDistanceScale = 0.25f;

        // Flies: how far they are heard, over how many bodies at once, and how far apart these must be (two bodies side by
        // side have one swarm).
        constexpr float FlyReach = 9.0f;
        constexpr std::size_t FlyCount = 2;
        constexpr float FlySpacing = 2.5f;

        // Their buzzing goes round the body: how far from its middle, how high over it (meters) and how fast (radians per
        // second).
        constexpr float FlyCircle = 0.5f;
        constexpr float FlyHeight = 0.5f;
        constexpr float FlyCircleSpeed = 1.7f;

        [[nodiscard]] bool IsWayFree(const World::BrushSet& walls, const glm::vec3& from, const glm::vec3& to)
        {
            const World::TraceResult way = World::TraceBox(World::CollisionWorld(walls), glm::dvec3(from), glm::dvec3(to),
                                                           glm::dvec3(0.0));
            return !way.startsInSolid && way.fraction >= 1.0;
        }

        [[nodiscard]] float CalculateApproach(float rate, float deltaTime)
        {
            return 1.0f - std::exp(-rate * deltaTime);
        }

        // Chooses the fires that are heard: stops the others, starts the new ones from silence, and sets how loud each
        // should be.
        void ChooseFireSounds(WorldSounds& sounds, const entt::registry& registry, const World::BrushSet& walls,
                              const glm::vec3& ears, Audio::AudioEngine& audio)
        {
            // Only burning wood and coals crackle: a candle is silent.
            std::vector<entt::entity> flames;
            std::vector<FirePlace> places;
            for (const auto [entity, flame, transform] : registry.view<const Renderer::Flame, const Core::Transform>().each())
            {
                if (flame.kind != Renderer::FlameKind::Wild)
                    continue;
                flames.push_back(entity);
                places.push_back({.position = transform.position,
                                  .isSounding = std::ranges::contains(sounds.fires, entity, &FireSound::flame)});
            }
            const std::vector<std::size_t> chosen = ChooseFires(places, ears, FireReach, FireSpacing, FireCount);

            // The ones no longer heard, or whose voice a more important sound took.
            std::erase_if(sounds.fires, [&](const FireSound& fire)
            {
                const bool isChosen = std::ranges::any_of(chosen, [&](std::size_t index)
                                                            { return flames[index] == fire.flame; });
                if (!isChosen)
                    audio.FadeOut(fire.voice, FireFadeOut);
                return !isChosen || !audio.IsPlaying(fire.voice);
            });

            for (const std::size_t index : chosen)
            {
                const glm::vec3& position = places[index].position;
                const float size = registry.get<Renderer::Flame>(flames[index]).height / UsualFlameHeight;
                auto sound = std::ranges::find(sounds.fires, flames[index], &FireSound::flame);
                if (sound == sounds.fires.end())
                {
                    // A larger fire roars lower than a small one.
                    const float pitch = glm::clamp(1.1f - 0.15f * size, 0.8f, 1.1f);
                    const Audio::VoiceId voice = audio.Play(sounds.fire, position, true, 0.0f, pitch);
                    sounds.fires.push_back({.flame = flames[index], .voice = voice});
                    sound = std::prev(sounds.fires.end());
                }
                // From a little over the flame: its bottom may lie in the bowl of a brazier.
                const bool isFree = IsWayFree(walls, ears, position + glm::vec3(0.0f, 0.2f, 0.0f));
                sound->targetVolume = glm::clamp(size, 0.6f, 1.3f) * (isFree ? 1.0f : FireBehindWall) *
                                      CalculateReachFade(glm::distance(ears, position), FireReach);
            }
        }

        void UpdateLake(WorldSounds& sounds, std::span<const glm::vec3> water, const glm::vec3& ears,
                        Audio::AudioEngine& audio, bool isLookDue, float deltaTime)
        {
            if (water.empty())
                return;
            if (isLookDue || !audio.IsPlaying(sounds.lakeVoice))
            {
                const glm::vec3 nearest =
                    *std::ranges::min_element(water, {}, [&](const glm::vec3& place)
                                              { const glm::vec3 way = place - ears; return glm::dot(way, way); });
                const float distance = glm::distance(nearest, ears);
                if (!audio.IsPlaying(sounds.lakeVoice))
                {
                    if (distance >= LakeReach)
                        return;
                    sounds.lakePlace = nearest;
                    sounds.lakeVolume = 0.0f;
                    sounds.lakeVoice = audio.Play(sounds.lake, nearest, true, 0.0f);
                }
                else if (distance >= LakeReach)
                {
                    audio.Stop(sounds.lakeVoice);
                    return;
                }
                sounds.lakeTarget = nearest;
            }

            // Along the shore smoothly: the nearest water may jump from one side of a pier to the other.
            sounds.lakePlace += (sounds.lakeTarget - sounds.lakePlace) * CalculateApproach(ApproachRate * 0.5f, deltaTime);
            const float target = CalculateReachFade(glm::distance(sounds.lakePlace, ears), LakeReach);
            sounds.lakeVolume += (target - sounds.lakeVolume) * CalculateApproach(ApproachRate, deltaTime);
            audio.SetVoicePosition(sounds.lakeVoice, sounds.lakePlace);
            audio.SetVoiceVolume(sounds.lakeVoice, sounds.lakeVolume);
        }

        // One of the crows that are in the sky now calls, from where it is.
        void CallCrow(WorldSounds& sounds, const Crows& crows, const glm::vec3& ears, Audio::AudioEngine& audio)
        {
            std::vector<glm::vec3> places;
            for (const Crow& crow : crows.flock)
                places.push_back(crow.position);
            for (const PassingCrow& passing : crows.passing)
                places.push_back(passing.crow.position);
            if (places.empty())
                return;

            const glm::vec3 way = places[sounds.random.GetIndex(places.size())] - ears;
            const float distance = glm::length(way);
            if (distance < 0.01f)
                return;
            const float heardAt = glm::clamp(distance * CrowDistanceScale, NearestCrow, FarthestCrow);
            audio.Play(sounds.crow, ears + way / distance * heardAt, false, sounds.random.GetFloat(0.6f, 1.0f),
                       sounds.random.GetFloat(0.82f, 1.12f));
        }

        // Chooses the bodies whose flies are heard: they buzz without a pause as long as the player is near.
        void ChooseFlySounds(WorldSounds& sounds, const World::BrushSet& walls, const glm::vec3& ears,
                             Audio::AudioEngine& audio)
        {
            const std::vector<glm::vec3>& bodies = *sounds.bodies;
            std::vector<FirePlace> places;
            for (const glm::vec3& body : bodies)
                places.push_back({.position = body, .isSounding = std::ranges::contains(sounds.flies, body, &FlySound::body)});
            const std::vector<std::size_t> chosen = ChooseFires(places, ears, FlyReach, FlySpacing, FlyCount);

            std::erase_if(sounds.flies, [&](const FlySound& fly)
            {
                const bool isChosen = std::ranges::any_of(chosen, [&](std::size_t index) { return bodies[index] == fly.body; });
                if (!isChosen)
                    audio.FadeOut(fly.voice, FireFadeOut);
                return !isChosen || !audio.IsPlaying(fly.voice);
            });

            for (const std::size_t index : chosen)
            {
                const glm::vec3 place = bodies[index] + glm::vec3(0.0f, FlyHeight, 0.0f);
                auto sound = std::ranges::find(sounds.flies, bodies[index], &FlySound::body);
                if (sound == sounds.flies.end())
                {
                    // Every swarm a little higher or lower than the other.
                    const Audio::VoiceId voice = audio.Play(sounds.fly, place, true, 0.0f, sounds.random.GetFloat(0.92f, 1.08f));
                    sounds.flies.push_back({.body = bodies[index], .voice = voice,
                                            .angle = sounds.random.GetFloat(0.0f, 2.0f * std::numbers::pi_v<float>)});
                    sound = std::prev(sounds.flies.end());
                }
                sound->targetVolume = (IsWayFree(walls, ears, place) ? 1.0f : FireBehindWall) *
                                      CalculateReachFade(glm::distance(ears, bodies[index]), FlyReach);
            }
        }

        [[nodiscard]] std::vector<glm::vec3> CollectBodies(const entt::registry& registry, const Renderer::ModelStore& models)
        {
            std::vector<glm::vec3> bodies;
            for (const auto [entity, model, transform] :
                 registry.view<const Renderer::ModelRenderer, const Core::Transform>().each())
            {
                const std::string* path = models.GetPath(model.model);
                if (path != nullptr && path->find("BodySack") != std::string::npos)
                    bodies.push_back(transform.position);
            }
            return bodies;
        }
    }

    WorldSounds LoadWorldSounds(Audio::AudioEngine& audio)
    {
        WorldSounds sounds;
        sounds.fire = LoadGameSound(audio, "Sounds/Ambient/Fire", 1, Audio::SoundGroup::Ambient, 6);
        audio.GetSoundEvent(sounds.fire)->pitchVariation = 0.03f;

        // The lake is wide: near it, it is heard from everywhere rather than from one point, and stays as loud farther away.
        sounds.lake = LoadGameSound(audio, "Sounds/Ambient/Lake", 1, Audio::SoundGroup::Ambient, 1);
        Audio::SoundEvent& lake = *audio.GetSoundEvent(sounds.lake);
        lake.pitchVariation = 0.0f;
        lake.fullVolumeDistance = 5.0f;
        lake.panning = 0.5f;
        lake.isOutdoors = true;

        sounds.crow = LoadGameSound(audio, "Sounds/Ambient/CrowCall", 3, Audio::SoundGroup::Ambient, 2);
        audio.GetSoundEvent(sounds.crow)->isOutdoors = true;

        sounds.fly = LoadGameSound(audio, "Sounds/Ambient/FlyLoop", 1, Audio::SoundGroup::Ambient, 3);
        Audio::SoundEvent& fly = *audio.GetSoundEvent(sounds.fly);
        fly.pitchVariation = 0.0f;
        fly.volume = 0.7f;
        fly.fullVolumeDistance = 1.5f;
        return sounds;
    }

    float CalculateOpenness(const World::BrushSet& walls, const glm::vec3& point)
    {
        // The point and eight places around it, 3 m away.
        constexpr float Radius = 3.0f;
        constexpr float Diagonal = 0.7071f;
        constexpr std::array<glm::vec3, 8> Directions = {{{1.0f, 0.0f, 0.0f}, {Diagonal, 0.0f, Diagonal},
                                                          {0.0f, 0.0f, 1.0f}, {-Diagonal, 0.0f, Diagonal},
                                                          {-1.0f, 0.0f, 0.0f}, {-Diagonal, 0.0f, -Diagonal},
                                                          {0.0f, 0.0f, -1.0f}, {Diagonal, 0.0f, -Diagonal}}};
        int reached = 1;
        int open = IsUnderSky(walls, point) ? 1 : 0;
        for (const glm::vec3& direction : Directions)
        {
            const glm::vec3 place = point + direction * Radius;
            if (!IsWayFree(walls, point, place))
                continue;
            ++reached;
            open += IsUnderSky(walls, place) ? 1 : 0;
        }
        return static_cast<float>(open) / static_cast<float>(reached);
    }

    std::vector<std::size_t> ChooseFires(std::span<const FirePlace> fires, const glm::vec3& ears, float reach, float spacing,
                                         std::size_t count)
    {
        struct Candidate
        {
            std::size_t index = 0;
            float distance = 0.0f;
        };
        std::vector<Candidate> candidates;
        for (std::size_t index = 0; index < fires.size(); ++index)
        {
            const float distance = glm::distance(fires[index].position, ears);
            if (distance < reach)
                candidates.push_back({index, distance * (fires[index].isSounding ? SoundingAdvantage : 1.0f)});
        }
        std::ranges::sort(candidates, {}, &Candidate::distance);

        std::vector<std::size_t> chosen;
        for (const Candidate& candidate : candidates)
        {
            if (chosen.size() == count)
                break;
            const glm::vec3& position = fires[candidate.index].position;
            if (std::ranges::none_of(chosen, [&](std::size_t other)
                                     { return glm::distance(fires[other].position, position) < spacing; }))
                chosen.push_back(candidate.index);
        }
        return chosen;
    }

    float CalculateReachFade(float distance, float reach)
    {
        return 1.0f - glm::smoothstep(0.6f * reach, reach, distance);
    }

    void UpdateWorldSounds(WorldSounds& sounds, const entt::registry& registry, const WorldSoundPlaces& places,
                           const glm::vec3& ears, Audio::AudioEngine& audio, float deltaTime)
    {
        PROFILE_ZONE();

        if (!sounds.bodies.has_value())
            sounds.bodies = CollectBodies(registry, places.models);

        sounds.secondsToLook -= deltaTime;
        const bool isLookDue = sounds.secondsToLook <= 0.0f;
        if (isLookDue)
        {
            sounds.secondsToLook = LookInterval;
            ChooseFireSounds(sounds, registry, places.walls, ears, audio);
            ChooseFlySounds(sounds, places.walls, ears, audio);
            // More than half of the space around under the sky counts as outdoors: a pier, an arch and the eaves of a roof do
            // not muffle the wind.
            sounds.targetIndoors = 1.0f - glm::smoothstep(0.0f, 0.6f, CalculateOpenness(places.walls, ears));
        }

        // The first time in a level at once (the player may start under a roof), then smoothly.
        const float indoorsShare = sounds.isFirstUpdate ? 1.0f : CalculateApproach(IndoorsRate, deltaTime);
        sounds.isFirstUpdate = false;
        sounds.indoors += (sounds.targetIndoors - sounds.indoors) * indoorsShare;
        audio.SetIndoors(sounds.indoors);

        for (FireSound& fire : sounds.fires)
        {
            fire.volume += (fire.targetVolume - fire.volume) * CalculateApproach(ApproachRate, deltaTime);
            audio.SetVoiceVolume(fire.voice, fire.volume);
        }

        // The flies circle, now nearer, now farther, once by one ear, once by the other.
        for (FlySound& fly : sounds.flies)
        {
            fly.angle += FlyCircleSpeed * deltaTime;
            const glm::vec3 circle(std::cos(fly.angle) * FlyCircle, FlyHeight, std::sin(fly.angle * 1.3f) * FlyCircle);
            fly.volume += (fly.targetVolume - fly.volume) * CalculateApproach(ApproachRate, deltaTime);
            audio.SetVoicePosition(fly.voice, fly.body + circle);
            audio.SetVoiceVolume(fly.voice, fly.volume);
        }

        UpdateLake(sounds, places.water, ears, audio, isLookDue, deltaTime);

        sounds.secondsToCrow -= deltaTime;
        if (sounds.secondsToCrow <= 0.0f)
        {
            sounds.secondsToCrow = sounds.random.GetFloat(ShortestCrowPause, LongestCrowPause);
            CallCrow(sounds, places.crows, ears, audio);
        }
    }

    void ClearWorldSounds(WorldSounds& sounds, Audio::AudioEngine& audio)
    {
        for (const FireSound& fire : sounds.fires)
            audio.Stop(fire.voice);
        for (const FlySound& fly : sounds.flies)
            audio.Stop(fly.voice);
        audio.Stop(sounds.lakeVoice);
        audio.SetIndoors(0.0f);

        // As new, but for the sounds that are loaded.
        sounds = WorldSounds{.fire = sounds.fire, .lake = sounds.lake, .crow = sounds.crow, .fly = sounds.fly};
    }
}
