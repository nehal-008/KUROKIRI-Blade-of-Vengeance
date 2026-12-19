#pragma once

#include "core/ResourceManager.hpp"
#include "core/Types.hpp"
#include <SDL2/SDL.h>
#include <string>
#include <vector>

namespace kurokiri {

enum class TextAlign {
    Left,
    Center,
    Right
};

class BitmapFont {
public:
    BitmapFont() = default;

    bool load(ResourceManager& resources, const std::string& path);

    int glyphAdvance(int scale = 1) const { return 6 * scale; }
    int lineHeight(int scale = 1) const { return 10 * scale; }
    int measureWidth(const std::string& text, int scale = 1) const;

    std::vector<std::string> wrapText(const std::string& text, int maxWidthPx, int scale = 1) const;

    void drawText(SDL_Renderer* renderer, const std::string& text, int x, int y,
                  Color color = {255, 255, 255, 255}, int scale = 1,
                  TextAlign align = TextAlign::Left, bool dropShadow = true) const;

    void drawWrapped(SDL_Renderer* renderer, const std::string& text, int x, int y,
                     int maxWidthPx, Color color = {255, 255, 255, 255},
                     int scale = 1, std::size_t maxChars = std::string::npos,
                     bool dropShadow = true) const;

private:
    void drawRawLine(SDL_Renderer* renderer, const std::string& line, int x, int y,
                     Color color, int scale) const;

    TexturePtr texture_;
    static constexpr int kCellW = 8;
    static constexpr int kCellH = 10;
    static constexpr int kCols = 16;
};

} // namespace kurokiri
