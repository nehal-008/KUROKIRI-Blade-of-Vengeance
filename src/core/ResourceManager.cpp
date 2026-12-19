#include "core/ResourceManager.hpp"

#include <SDL2/SDL_image.h>
#include <filesystem>
#include <iostream>
#include <vector>

namespace fs = std::filesystem;

namespace kurokiri {

ResourceManager::ResourceManager(SDL_Renderer* renderer) : renderer_(renderer) {
    // Detect base path containing assets/ and data/
    std::vector<fs::path> candidates;
    candidates.push_back(fs::current_path());

    char* sdlBase = SDL_GetBasePath();
    if (sdlBase) {
        fs::path exeDir(sdlBase);
        SDL_free(sdlBase);
        candidates.push_back(exeDir);
        candidates.push_back(exeDir.parent_path());
    }

    for (const auto& cand : candidates) {
        if (fs::exists(cand / "assets") && fs::exists(cand / "data")) {
            basePath_ = cand.string();
            break;
        }
    }
    if (basePath_.empty()) {
        basePath_ = fs::current_path().string();
    }
}

void ResourceManager::setBasePath(const std::string& basePath) {
    basePath_ = basePath;
}

std::string ResourceManager::resolvePath(const std::string& relativePath) const {
    fs::path p(relativePath);
    if (p.is_absolute() || fs::exists(p)) {
        return p.string();
    }
    fs::path joined = fs::path(basePath_) / p;
    return joined.string();
}

TexturePtr ResourceManager::loadTexture(const std::string& relativePath) {
    auto it = textures_.find(relativePath);
    if (it != textures_.end()) {
        return it->second;
    }
    if (!renderer_) {
        return nullptr;
    }
    std::string fullPath = resolvePath(relativePath);
    SDL_Surface* surf = IMG_Load(fullPath.c_str());
    if (!surf) {
        std::cerr << "[ResourceManager] Failed to load image '" << fullPath
                  << "': " << IMG_GetError() << "\n";
        return nullptr;
    }
    SDL_Texture* rawTex = SDL_CreateTextureFromSurface(renderer_, surf);
    SDL_FreeSurface(surf);
    if (!rawTex) {
        std::cerr << "[ResourceManager] Failed to create texture '" << fullPath
                  << "': " << SDL_GetError() << "\n";
        return nullptr;
    }
    SDL_SetTextureBlendMode(rawTex, SDL_BLENDMODE_BLEND);
    TexturePtr tex(rawTex, TextureDeleter{});
    textures_[relativePath] = tex;
    return tex;
}

ChunkPtr ResourceManager::loadSound(const std::string& relativePath) {
    auto it = sounds_.find(relativePath);
    if (it != sounds_.end()) {
        return it->second;
    }
    std::string fullPath = resolvePath(relativePath);
    Mix_Chunk* rawChunk = Mix_LoadWAV(fullPath.c_str());
    if (!rawChunk) {
        std::cerr << "[ResourceManager] Failed to load SFX '" << fullPath
                  << "': " << Mix_GetError() << "\n";
        return nullptr;
    }
    ChunkPtr chunk(rawChunk, ChunkDeleter{});
    sounds_[relativePath] = chunk;
    return chunk;
}

MusicPtr ResourceManager::loadMusic(const std::string& relativePath) {
    auto it = music_.find(relativePath);
    if (it != music_.end()) {
        return it->second;
    }
    std::string fullPath = resolvePath(relativePath);
    Mix_Music* rawMusic = Mix_LoadMUS(fullPath.c_str());
    if (!rawMusic) {
        std::cerr << "[ResourceManager] Failed to load BGM '" << fullPath
                  << "': " << Mix_GetError() << "\n";
        return nullptr;
    }
    MusicPtr mus(rawMusic, MusicDeleter{});
    music_[relativePath] = mus;
    return mus;
}

void ResourceManager::clear() {
    textures_.clear();
    sounds_.clear();
    music_.clear();
}

} // namespace kurokiri
