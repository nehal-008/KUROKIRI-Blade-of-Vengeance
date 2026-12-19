#pragma once

#include "entities/Entity.hpp"
#include <string>

namespace kurokiri {

class NPC : public Entity {
public:
    NPC(const std::string& entityId, const std::string& spritePath);
    void init(ResourceManager& resources);
    void update(float dt, WorldContext& world) override;

private:
    std::string spritePath_;
};

} // namespace kurokiri
