#include "World/MapData.h"

#include <algorithm>
#include <charconv>
#include <utility>

namespace Abomination::World
{
    const std::string* FindProperty(const MapEntity& entity, const std::string& key)
    {
        const auto iterator = entity.properties.find(key);
        if (iterator == entity.properties.end())
            return nullptr;

        return &iterator->second;
    }

    std::optional<MapEntity> GatherWorld(const MapData& map)
    {
        const auto isClass = [](const MapEntity& entity, std::string_view className)
        {
            const std::string* value = FindProperty(entity, "classname");
            return value != nullptr && *value == className;
        };

        const auto world =
            std::ranges::find_if(map.entities, [&](const MapEntity& entity) { return isClass(entity, "worldspawn"); });
        if (world == map.entities.end())
            return std::nullopt;

        MapEntity gathered = *world;
        for (const MapEntity& entity : map.entities)
        {
            if (!isClass(entity, "func_group"))
                continue;

            // The scale of the group goes to every brush of it: the brushes leave the group here. Below 1 the
            // luxels would be finer than the atlas allows for, so it is never less.
            const double lightmapScale = std::max(ReadNumberProperty(entity, "_lightmap_scale", 1.0), 1.0);
            for (MapBrush brush : entity.brushes)
            {
                brush.lightmapScale = lightmapScale;
                gathered.brushes.push_back(std::move(brush));
            }
        }

        return gathered;
    }

    double ReadNumberProperty(const MapEntity& entity, const std::string& key, double fallback)
    {
        const std::string* text = FindProperty(entity, key);
        if (text == nullptr)
            return fallback;

        double value = fallback;
        const auto [end, error] = std::from_chars(text->data(), text->data() + text->size(), value);

        return error == std::errc() ? value : fallback;
    }

    bool IsClipBrush(const MapBrush& brush)
    {
        return std::ranges::any_of(brush.faces, [](const MapFace& face) { return face.textureName == ClipTextureName; });
    }
}
