#include "graphics/BitmapFont.hpp"

#include <sstream>

namespace kurokiri {

namespace {

std::string normalizeAscii(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        unsigned char b0 = static_cast<unsigned char>(text[i]);
        if (b0 == 0xE2 && i + 2 < text.size()) {
            unsigned char b1 = static_cast<unsigned char>(text[i + 1]);
            unsigned char b2 = static_cast<unsigned char>(text[i + 2]);
            if (b1 == 0x80 && (b2 == 0x94 || b2 == 0x93)) { // em-dash / en-dash
                out.push_back('-');
                i += 2;
                continue;
            }
            if (b1 == 0x80 && (b2 == 0x98 || b2 == 0x99)) { // smart single quotes
                out.push_back('\'');
                i += 2;
                continue;
            }
            if (b1 == 0x80 && (b2 == 0x9C || b2 == 0x9D)) { // smart double quotes
                out.push_back('"');
                i += 2;
                continue;
            }
            if (b1 == 0x80 && b2 == 0xA6) { // ellipsis
                out.append("...");
                i += 2;
                continue;
            }
        }
        out.push_back(text[i]);
    }
    return out;
}

} // namespace

bool BitmapFont::load(ResourceManager& resources, const std::string& path) {
    texture_ = resources.loadTexture(path);
    return texture_ != nullptr;
}

int BitmapFont::measureWidth(const std::string& text, int scale) const {
    std::string norm = normalizeAscii(text);
    int maxW = 0;
    int curW = 0;
    for (char c : norm) {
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
    std::string norm = normalizeAscii(text);
    std::vector<std::string> lines;
    std::istringstream paraStream(norm);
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

    std::string norm = normalizeAscii(line);
    int cursorX = x;
    for (char ch : norm) {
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
    std::istringstream ss(normalizeAscii(text));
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
    auto lines = wrapText(text, maxWidthPx, scale);
    std::size_t remaining = maxChars;
    int curY = y;
    for (const auto& line : lines) {
        if (remaining == 0) break;
        std::size_t take = std::min(remaining, line.size());
        std::string visible = line.substr(0, take);
        if (dropShadow) {
            drawRawLine(renderer, visible, x + scale, curY + scale, {10, 8, 16, color.a}, scale);
        }
        drawRawLine(renderer, visible, x, curY, color, scale);
        remaining -= take;
        curY += lineHeight(scale);
    }
}

} // namespace kurokiri
