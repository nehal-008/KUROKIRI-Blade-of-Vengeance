#include "graphics/TileMap.hpp"

#include <cmath>

namespace kurokiri {

bool TileMap::loadTileset(ResourceManager& resources, const std::string& path) {
    tileset_ = resources.loadTexture(path);
    return tileset_ != nullptr;
}

void TileMap::createEmpty(int widthTiles, int heightTiles) {
    width_ = widthTiles;
    height_ = heightTiles;
    cells_.assign(static_cast<std::size_t>(width_ * height_), TileCell{});
    props_.clear();
}

void TileMap::buildFromRows(const std::vector<std::string>& rows, ChapterTheme theme) {
    int h = static_cast<int>(rows.size());
    int w = 0;
    for (const auto& r : rows) {
        w = std::max(w, static_cast<int>(r.size()));
    }
    createEmpty(w, h);

    int themeRow = 0;
    switch (theme) {
        case ChapterTheme::Flashback: themeRow = 2; break;
        case ChapterTheme::Alley:
        case ChapterTheme::Ravine: themeRow = 0; break;
        case ChapterTheme::Docks:
        case ChapterTheme::Market: themeRow = 1; break;
        case ChapterTheme::Dojo: themeRow = 2; break;
        case ChapterTheme::Fortress:
        case ChapterTheme::Pagoda: themeRow = 3; break;
        case ChapterTheme::Sanctum: themeRow = 4; break;
    }

    for (int ty = 0; ty < h; ++ty) {
        const std::string& row = rows[ty];
        for (int tx = 0; tx < static_cast<int>(row.size()); ++tx) {
            char ch = row[tx];
            bool hasAboveSolid = (ty > 0 && tx < static_cast<int>(rows[ty - 1].size()) &&
                                  (rows[ty - 1][tx] == '#' || rows[ty - 1][tx] == '='));
            if (ch == '#') {
                int col = hasAboveSolid ? 1 : 0;
                if (!hasAboveSolid && theme == ChapterTheme::Alley && (tx % 5 == 2)) col = 2;
                if (!hasAboveSolid && theme == ChapterTheme::Market && (tx % 7 == 3 || tx % 7 == 4)) col = 2;
                setCell(tx, ty, {TileType::Solid, col, themeRow});
            } else if (ch == '=') {
                int col = (theme == ChapterTheme::Fortress || theme == ChapterTheme::Pagoda)
                    ? 4
                    : (theme == ChapterTheme::Sanctum ? 2 : 3);
                setCell(tx, ty, {TileType::OneWay, col, themeRow});
            } else if (ch == '^') {
                setCell(tx, ty, {TileType::HazardSpikes, 2, 3});
            } else if (ch == '~') {
                setCell(tx, ty, {TileType::HazardFire, 3, 3});
            } else if (ch == 'C') {
                // Decorative crate (solid)
                setCell(tx, ty, {TileType::Solid, 4, 0});
            } else if (ch == 'L') {
                props_.push_back({"lantern", {tx * TILE_SIZE + 8.0f, ty * TILE_SIZE + 8.0f}, false});
            } else if (ch == 'S') {
                props_.push_back({"shrine", {tx * TILE_SIZE + 8.0f, (ty + 1) * TILE_SIZE * 1.0f}, false});
            } else if (ch == 'B') {
                props_.push_back({"banner", {tx * TILE_SIZE + 8.0f, ty * TILE_SIZE + 8.0f}, false});
            } else if (ch == 'P') {
                props_.push_back({"pillar", {tx * TILE_SIZE + 8.0f, ty * TILE_SIZE + 8.0f}, false});
            } else if (ch == 'F') {
                props_.push_back({"brazier", {tx * TILE_SIZE + 8.0f, (ty + 1) * TILE_SIZE * 1.0f}, false});
            }
        }
    }
}

const TileCell& TileMap::cellAt(int tx, int ty) const {
    static const TileCell kEmpty{};
    if (tx < 0 || ty < 0 || tx >= width_ || ty >= height_) return kEmpty;
    return cells_[static_cast<std::size_t>(ty * width_ + tx)];
}

void TileMap::setCell(int tx, int ty, TileCell cell) {
    if (tx < 0 || ty < 0 || tx >= width_ || ty >= height_) return;
    cells_[static_cast<std::size_t>(ty * width_ + tx)] = cell;
}

bool TileMap::isSolidAt(int tx, int ty) const {
    if (tx < 0 || tx >= width_) return true; // Keep actors inside horizontal level bounds
    if (ty < 0) return false;
    if (ty >= height_) return true;
    return cellAt(tx, ty).type == TileType::Solid;
}

bool TileMap::isOneWayAt(int tx, int ty) const {
    if (tx < 0 || tx >= width_ || ty < 0 || ty >= height_) return false;
    return cellAt(tx, ty).type == TileType::OneWay;
}

TileType TileMap::tileTypeAtWorld(Vec2 worldPos) const {
    int tx = static_cast<int>(std::floor(worldPos.x / TILE_SIZE));
    int ty = static_cast<int>(std::floor(worldPos.y / TILE_SIZE));
    return cellAt(tx, ty).type;
}

void TileMap::resolveHorizontal(Rect& box, Vec2& vel) const {
    box.x += vel.x;
    int topTile = static_cast<int>(std::floor((box.y + 1.0f) / TILE_SIZE));
    int botTile = static_cast<int>(std::floor((box.bottom() - 1.0f) / TILE_SIZE));

    if (vel.x > 0.0f) {
        int rightTile = static_cast<int>(std::floor(box.right() / TILE_SIZE));
        for (int ty = topTile; ty <= botTile; ++ty) {
            if (isSolidAt(rightTile, ty)) {
                box.x = rightTile * TILE_SIZE - box.w - 0.01f;
                vel.x = 0.0f;
                break;
            }
        }
    } else if (vel.x < 0.0f) {
        int leftTile = static_cast<int>(std::floor(box.x / TILE_SIZE));
        for (int ty = topTile; ty <= botTile; ++ty) {
            if (isSolidAt(leftTile, ty)) {
                box.x = (leftTile + 1) * TILE_SIZE + 0.01f;
                vel.x = 0.0f;
                break;
            }
        }
    }
}

bool TileMap::resolveVertical(Rect& box, Vec2& vel, bool dropThroughOneWay) const {
    float prevBottom = box.bottom();
    box.y += vel.y;
    bool grounded = false;

    int leftTile = static_cast<int>(std::floor((box.x + 1.0f) / TILE_SIZE));
    int rightTile = static_cast<int>(std::floor((box.right() - 1.0f) / TILE_SIZE));

    if (vel.y >= 0.0f) {
        int botTile = static_cast<int>(std::floor(box.bottom() / TILE_SIZE));
        for (int tx = leftTile; tx <= rightTile; ++tx) {
            if (isSolidAt(tx, botTile)) {
                box.y = botTile * TILE_SIZE - box.h;
                vel.y = 0.0f;
                grounded = true;
                break;
            }
            if (!dropThroughOneWay && isOneWayAt(tx, botTile)) {
                float tileTop = static_cast<float>(botTile * TILE_SIZE);
                if (prevBottom <= tileTop + 3.0f) {
                    box.y = tileTop - box.h;
                    vel.y = 0.0f;
                    grounded = true;
                    break;
                }
            }
        }
    } else {
        int topTile = static_cast<int>(std::floor(box.y / TILE_SIZE));
        for (int tx = leftTile; tx <= rightTile; ++tx) {
            if (isSolidAt(tx, topTile)) {
                box.y = (topTile + 1) * TILE_SIZE + 0.01f;
                vel.y = 0.0f;
                break;
            }
        }
    }
    return grounded;
}

bool TileMap::overlapsHazard(const Rect& box, TileType* outHazardType, float* outHazardCenterX) const {
    int leftTile = static_cast<int>(std::floor((box.x + 2.0f) / TILE_SIZE));
    int rightTile = static_cast<int>(std::floor((box.right() - 2.0f) / TILE_SIZE));
    int topTile = static_cast<int>(std::floor((box.y + 4.0f) / TILE_SIZE));
    int botTile = static_cast<int>(std::floor((box.bottom() - 1.0f) / TILE_SIZE));
    bool found = false;
    float sumX = 0.0f;
    int count = 0;
    for (int ty = topTile; ty <= botTile; ++ty) {
        for (int tx = leftTile; tx <= rightTile; ++tx) {
            TileType tt = cellAt(tx, ty).type;
            if (tt == TileType::HazardSpikes || tt == TileType::HazardFire) {
                if (!found && outHazardType) *outHazardType = tt;
                found = true;
                sumX += (static_cast<float>(tx) + 0.5f) * TILE_SIZE;
                ++count;
                if (!outHazardCenterX) return true;
            }
        }
    }
    if (found && outHazardCenterX) {
        *outHazardCenterX = sumX / static_cast<float>(count);
    }
    return found;
}

void TileMap::update(float dt) {
    animTimer_ += dt;
}

void TileMap::render(SDL_Renderer* renderer, const Camera2D& camera) const {
    if (!renderer || !tileset_) return;
    Rect view = camera.visibleWorldRect();
    int minTx = std::max(0, static_cast<int>(std::floor(view.x / TILE_SIZE)) - 1);
    int maxTx = std::min(width_ - 1, static_cast<int>(std::ceil(view.right() / TILE_SIZE)) + 1);
    int minTy = std::max(0, static_cast<int>(std::floor(view.y / TILE_SIZE)) - 1);
    int maxTy = std::min(height_ - 1, static_cast<int>(std::ceil(view.bottom() / TILE_SIZE)) + 1);

    for (int ty = minTy; ty <= maxTy; ++ty) {
        for (int tx = minTx; tx <= maxTx; ++tx) {
            const TileCell& c = cellAt(tx, ty);
            if (c.type == TileType::Empty) continue;
            SDL_Rect src{c.atlasCol * TILE_SIZE, c.atlasRow * TILE_SIZE, TILE_SIZE, TILE_SIZE};
            Rect worldR{static_cast<float>(tx * TILE_SIZE), static_cast<float>(ty * TILE_SIZE),
                        static_cast<float>(TILE_SIZE), static_cast<float>(TILE_SIZE)};
            SDL_Rect dst = camera.worldRectToScreen(worldR);
            SDL_RenderCopy(renderer, tileset_.get(), &src, &dst);
        }
    }

    // Render decorative & interactive props with lantern sway and warm ambient glow
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    for (const auto& prop : props_) {
        if (prop.worldPos.x < view.x - 32.0f || prop.worldPos.x > view.right() + 32.0f) continue;

        if (prop.kind == "lantern") {
            float sway = std::sin(animTimer_ * 2.5f + prop.worldPos.x * 0.05f) * 1.5f;
            float flicker = 0.85f + 0.15f * std::sin(animTimer_ * 11.0f + prop.worldPos.x);
            Rect glowR{prop.worldPos.x - 16.0f, prop.worldPos.y - 16.0f, 32.0f, 32.0f};
            SDL_Rect gDst = camera.worldRectToScreen(glowR);
            SDL_SetRenderDrawColor(renderer, 255, 165, 65, static_cast<uint8_t>(38 * flicker));
            SDL_RenderFillRect(renderer, &gDst);

            SDL_Rect src{0 * TILE_SIZE, 5 * TILE_SIZE, TILE_SIZE, TILE_SIZE};
            Rect worldR{prop.worldPos.x - 8.0f + sway, prop.worldPos.y - 8.0f, 16.0f, 16.0f};
            SDL_Rect dst = camera.worldRectToScreen(worldR);
            SDL_RenderCopy(renderer, tileset_.get(), &src, &dst);
        } else if (prop.kind == "shrine") {
            SDL_Rect src{(prop.activated ? 2 : 1) * TILE_SIZE, 5 * TILE_SIZE, TILE_SIZE, TILE_SIZE};
            Rect worldR{prop.worldPos.x - 8.0f, prop.worldPos.y - 16.0f, 16.0f, 16.0f};
            SDL_Rect dst = camera.worldRectToScreen(worldR);
            SDL_RenderCopy(renderer, tileset_.get(), &src, &dst);
        } else if (prop.kind == "banner") {
            SDL_Rect src{3 * TILE_SIZE, 5 * TILE_SIZE, TILE_SIZE, TILE_SIZE};
            Rect worldR{prop.worldPos.x - 8.0f, prop.worldPos.y - 8.0f, 16.0f, 16.0f};
            SDL_Rect dst = camera.worldRectToScreen(worldR);
            SDL_RenderCopy(renderer, tileset_.get(), &src, &dst);
        } else if (prop.kind == "pillar") {
            SDL_Rect src{4 * TILE_SIZE, 5 * TILE_SIZE, TILE_SIZE, TILE_SIZE};
            Rect worldR{prop.worldPos.x - 8.0f, prop.worldPos.y - 8.0f, 16.0f, 16.0f};
            SDL_Rect dst = camera.worldRectToScreen(worldR);
            SDL_RenderCopy(renderer, tileset_.get(), &src, &dst);
        } else if (prop.kind == "brazier") {
            float flicker = 0.8f + 0.2f * std::sin(animTimer_ * 15.0f + prop.worldPos.x);
            Rect glowR{prop.worldPos.x - 18.0f, prop.worldPos.y - 24.0f, 36.0f, 28.0f};
            SDL_Rect gDst = camera.worldRectToScreen(glowR);
            SDL_SetRenderDrawColor(renderer, 255, 110, 35, static_cast<uint8_t>(45 * flicker));
            SDL_RenderFillRect(renderer, &gDst);

            SDL_Rect src{5 * TILE_SIZE, 5 * TILE_SIZE, TILE_SIZE, TILE_SIZE};
            Rect worldR{prop.worldPos.x - 8.0f, prop.worldPos.y - 16.0f, 16.0f, 16.0f};
            SDL_Rect dst = camera.worldRectToScreen(worldR);
            SDL_RenderCopy(renderer, tileset_.get(), &src, &dst);
        }
    }
}

} // namespace kurokiri
