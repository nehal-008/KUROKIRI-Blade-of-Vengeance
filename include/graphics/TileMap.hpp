#pragma once

#include "core/ResourceManager.hpp"
#include "core/Types.hpp"
#include "graphics/Camera2D.hpp"
#include <SDL2/SDL.h>
#include <string>
#include <vector>

namespace kurokiri {

enum class TileType {
    Empty = 0,
    Solid,
    OneWay,
    HazardSpikes,
    HazardFire
};

struct TileCell {
    TileType type = TileType::Empty;
    int atlasCol = 0;
    int atlasRow = 0;
};

struct MapProp {
    std::string kind; // "lantern", "shrine", "banner", "pillar", "brazier"
    Vec2 worldPos{};
    bool activated = false;
};

class TileMap {
public:
    bool loadTileset(ResourceManager& resources, const std::string& path);
    void createEmpty(int widthTiles, int heightTiles);
    void buildFromRows(const std::vector<std::string>& rows, ChapterTheme theme);

    int widthTiles() const { return width_; }
    int heightTiles() const { return height_; }
    float worldWidth() const { return static_cast<float>(width_ * TILE_SIZE); }
    float worldHeight() const { return static_cast<float>(height_ * TILE_SIZE); }

    const TileCell& cellAt(int tx, int ty) const;
    void setCell(int tx, int ty, TileCell cell);
    bool isSolidAt(int tx, int ty) const;
    bool isOneWayAt(int tx, int ty) const;
    TileType tileTypeAtWorld(Vec2 worldPos) const;

    // AABB collision resolution against solid & one-way tiles
    void resolveHorizontal(Rect& box, Vec2& vel) const;
    bool resolveVertical(Rect& box, Vec2& vel, bool dropThroughOneWay) const;
    bool overlapsHazard(const Rect& box, TileType* outHazardType = nullptr,
                        float* outHazardCenterX = nullptr) const;

    void addProp(const MapProp& prop) { props_.push_back(prop); }
    std::vector<MapProp>& props() { return props_; }
    const std::vector<MapProp>& props() const { return props_; }

    void update(float dt);
    void render(SDL_Renderer* renderer, const Camera2D& camera) const;

private:
    int width_ = 0;
    int height_ = 0;
    std::vector<TileCell> cells_;
    std::vector<MapProp> props_;
    TexturePtr tileset_;
    float animTimer_ = 0.0f;
};

} // namespace kurokiri
