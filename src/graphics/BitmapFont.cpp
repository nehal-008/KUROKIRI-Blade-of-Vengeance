#include "graphics/BitmapFont.hpp"

#include <sstream>

namespace kurokiri {

bool BitmapFont::load(ResourceManager& resources, const std::string& path) {
    texture_ = resources.loadTexture(path);
    return texture_ != nullptr;
}

int BitmapFont::measureWidth(const std::string& text, int scale) const {
    int maxW = 0;
    int curW = 0;
    for (char c : text) {
        if (c == '\n') {
            maxW = std::max(maxW, curW);
            curW = 0;
        } else {
            curW += glyphAdvance(scale);
        }
    }
    return std::max(maxW, curW);
}

std::vector<std::string> BitmapFont::wrapText(const std::string& text, int maxWidthPx, int scale) const {
    std::vector<std::string> lines;
    std::istringstream paraStream(text);
    std::string paragraph;
    while (std::getline(paraStream, paragraph, '\n')) {
        std::istringstream wordStream(paragraph);
        std::string word;
        std::string currentLine;
        while (wordStream >> word) {
            std::string candidate = currentLine.empty() ? word : (currentLine + " " + word);
            if (measureWidth(candidate, scale) <= maxWidthPx || currentLine.empty()) {
                currentLine = candidate;
            } else {
                lines.push_back(currentLine);
                currentLine = word;
            }
        }
        lines.push_back(currentLine);
    }
    if (lines.empty()) lines.push_back("");
    return lines;
}

void BitmapFont::drawRawLine(SDL_Renderer* renderer, const std::string& line, int x, int y,
                             Color color, int scale) const {
    if (!texture_ || !renderer) return;
    SDL_SetTextureColorMod(texture_.get(), color.r, color.g, color.b);
    SDL_SetTextureAlphaMod(texture_.get(), color.a);

    int cursorX = x;
    for (char ch : line) {
        unsigned char code = static_cast<unsigned char>(ch);
        if (code < 32 || code > 126) code = '?';
        int idx = code - 32;
        SDL_Rect src{(idx % kCols) * kCellW + 1, (idx / kCols) * kCellH + 1, 5, 7};
        SDL_Rect dst{cursorX, y, 5 * scale, 7 * scale};
        SDL_RenderCopy(renderer, texture_.get(), &src, &dst);
        cursorX += glyphAdvance(scale);
    }
}

void BitmapFont::drawText(SDL_Renderer* renderer, const std::string& text, int x, int y,
                          Color color, int scale, TextAlign align, bool dropShadow) const {
    if (!texture_ || !renderer) return;
    std::istringstream ss(text);
    std::string line;
    int curY = y;
    while (std::getline(ss, line, '\n')) {
        int lineW = measureWidth(line, scale);
        int drawX = x;
        if (align == TextAlign::Center) drawX = x - lineW / 2;
        else if (align == TextAlign::Right) drawX = x - lineW;

        if (dropShadow) {
            drawRawLine(renderer, line, drawX + scale, curY + scale, {10, 8, 16, color.a}, scale);
        }
        drawRawLine(renderer, line, drawX, curY, color, scale);
        curY += lineHeight(scale);
    }
}

void BitmapFont::drawWrapped(SDL_Renderer* renderer, const std::string& text, int x, int y,
                             int maxWidthPx, Color color, int scale,
                             std::size_t maxChars, bool dropShadow) const {
    std::string clipped = (maxChars < text.size()) ? text.substr(0, maxChars) : text;
    auto lines = wrapText(clipped, maxWidthPx, scale);
    int curY = y;
    for (const auto& line : lines) {
        if (dropShadow) {
            drawRawLine(renderer, line, x + scale, curY + scale, {10, 8, 16, color.a}, scale);
        }
        drawRawLine(renderer, line, x, curY, color, scale);
        curY += lineHeight(scale);
    }
}

} // namespace kurokiri
