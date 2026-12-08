#pragma once

#include "Renderer/LightBuffer.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <optional>
#include <span>

namespace Abomination::Renderer
{
    // The weapon in the hands throws its shadow on the hands that hold it (and they on it), from one light: the one that
    // lights it most. The shadow maps of the world do not hold the weapon (it is drawn over the world, with its own
    // projection), so it has a small shadow map of its own, of the weapon and the hands only (see Application::Render):
    // seen from that light, about a millimeter a texel. The other lights reach the weapon without shadows; usually one
    // light is much stronger than the rest, and its shadow is the one seen.

    // Where the light of the weapon's shadow is: the sun, or a light of the light buffer; none for everything that is not
    // the weapon (the value Lit.frag is given then, see WeaponShadowLightUniform).
    inline constexpr int WeaponShadowFromSun = -1;
    inline constexpr int NoWeaponShadow = -2;

    // Texels on a side of the weapon's shadow map: about a millimeter each over the sphere around a shotgun.
    inline constexpr int WeaponShadowMapSize = 1024;

    // How much larger the sphere of the map is than the one around the weapon model: the hands hold it from outside.
    inline constexpr float WeaponShadowMargin = 1.3f;

    // The light whose shadow the weapon throws (see ChooseWeaponShadowLight): towards it (length 1, the coordinates of the
    // camera) and which it is (WeaponShadowFromSun, or its place in the light buffer).
    struct WeaponShadowLight
    {
        glm::vec3 towardsLight{0.0f, 1.0f, 0.0f};
        int lightIndex = WeaponShadowFromSun;
    };

    // How much stronger a light must be than the one chosen in the frame before to take its place: walking between two
    // lamps alike, the shadow would jump back and forth between their directions at the middle.
    inline constexpr float WeaponShadowSwitchFactor = 1.5f;

    // The light that lights point (the weapon, the coordinates of the camera) most: the sun (sunLight, its light there, 0
    // where a wall hides it, from towardsSun) or one of lights from firstLight on (the lights before are dynamic, the
    // flashlight and the flash of a shot: a shadow jumping to the muzzle at every shot would flicker). How much each
    // gives is the brightness of its light at point, as Lit.frag lights it (ReachLight). previous is the light chosen in
    // the frame before (see WeaponShadowSwitchFactor). None when no light reaches point.
    [[nodiscard]] std::optional<WeaponShadowLight> ChooseWeaponShadowLight(std::span<const ShaderLight> lights,
                                                                           int firstLight, const glm::vec3& point,
                                                                           const glm::vec3& sunLight,
                                                                           const glm::vec3& towardsSun,
                                                                           std::optional<int> previous);

    // The matrix from the coordinates of the camera into the weapon's shadow map (x, y and the depth -1..1): the sphere
    // around the weapon and the hands (center, radius) seen along the light from towardsLight, its whole depth in front
    // of the eye of the map.
    [[nodiscard]] glm::mat4 CalculateWeaponShadowMatrix(const glm::vec3& center, float radius,
                                                        const glm::vec3& towardsLight);
}
