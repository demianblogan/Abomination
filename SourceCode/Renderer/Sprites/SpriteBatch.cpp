#include "Renderer/Sprites/SpriteBatch.h"

namespace Abomination::Renderer
{
    void SpriteBatch::AddBillboard(const glm::vec3& center, float halfSize, float rotation, const glm::vec4& color,
                                   TextureHandle texture, SpriteBlend blend)
    {
        m_sprites.push_back(Sprite{
            .center = center,
            .isBillboard = true,
            .halfSize = halfSize,
            .rotation = rotation,
            .color = color,
            .texture = texture,
            .blend = blend,
        });
    }

    void SpriteBatch::AddQuad(const glm::vec3& center, const glm::vec3& right, const glm::vec3& up, const glm::vec4& color,
                              TextureHandle texture, SpriteBlend blend, const glm::vec2& texCoordMinimum,
                              const glm::vec2& texCoordMaximum)
    {
        m_sprites.push_back(Sprite{
            .center = center,
            .isBillboard = false,
            .right = right,
            .up = up,
            .color = color,
            .texCoordMinimum = texCoordMinimum,
            .texCoordMaximum = texCoordMaximum,
            .texture = texture,
            .blend = blend,
        });
    }

    void SpriteBatch::AddSolidQuad(const QuadPlace& place, const QuadPlace& previousPlace, const glm::vec4& color,
                                   TextureHandle texture, const glm::vec2& texCoordMinimum,
                                   const glm::vec2& texCoordMaximum)
    {
        m_sprites.push_back(Sprite{
            .center = place.center,
            .isBillboard = false,
            .right = place.right,
            .up = place.up,
            .previousCenter = previousPlace.center,
            .previousRight = previousPlace.right,
            .previousUp = previousPlace.up,
            .color = color,
            .texCoordMinimum = texCoordMinimum,
            .texCoordMaximum = texCoordMaximum,
            .texture = texture,
            .blend = SpriteBlend::Solid,
        });
    }

    void SpriteBatch::AddCornerQuad(const std::array<glm::vec3, 4>& corners, const std::array<glm::vec4, 4>& colors,
                                    TextureHandle texture, SpriteBlend blend)
    {
        m_sprites.push_back(Sprite{
            .center = (corners[0] + corners[1] + corners[2] + corners[3]) * 0.25f,
            .isBillboard = false,
            .hasCorners = true,
            .corners = corners,
            .cornerColors = colors,
            .texture = texture,
            .blend = blend,
        });
    }

    std::span<const Sprite> SpriteBatch::GetSprites() const noexcept
    {
        return m_sprites;
    }

    void SpriteBatch::Clear() noexcept
    {
        m_sprites.clear();
    }
}
