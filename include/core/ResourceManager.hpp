#pragma once

#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include <memory>
#include <string>
#include <unordered_map>

namespace kurokiri {

struct TextureDeleter {
    void operator()(SDL_Texture* tex) const {
        if (tex) SDL_DestroyTexture(tex);
    }
};

struct ChunkDeleter {
    void operator()(Mix_Chunk* chunk) const {
        if (chunk) Mix_FreeChunk(chunk);
    }
};

struct MusicDeleter {
    void operator()(Mix_Music* music) const {
        if (music) Mix_FreeMusic(music);
    }
};

using TexturePtr = std::shared_ptr<SDL_Texture>;
using ChunkPtr = std::shared_ptr<Mix_Chunk>;
using MusicPtr = std::shared_ptr<Mix_Music>;

class ResourceManager {
public:
    explicit ResourceManager(SDL_Renderer* renderer);
    ~ResourceManager() = default;

    ResourceManager(const ResourceManager&) = delete;
    ResourceManager& operator=(const ResourceManager&) = delete;

    void setBasePath(const std::string& basePath);
    std::string resolvePath(const std::string& relativePath) const;

    TexturePtr loadTexture(const std::string& relativePath);
    ChunkPtr loadSound(const std::string& relativePath);
    MusicPtr loadMusic(const std::string& relativePath);

    void clear();

private:
    SDL_Renderer* renderer_ = nullptr;
    std::string basePath_;
    std::unordered_map<std::string, TexturePtr> textures_;
    std::unordered_map<std::string, ChunkPtr> sounds_;
    std::unordered_map<std::string, MusicPtr> music_;
};

} // namespace kurokiri
