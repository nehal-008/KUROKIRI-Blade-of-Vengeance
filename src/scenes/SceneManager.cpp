#include "scenes/SceneManager.hpp"

#include "core/Engine.hpp"

namespace kurokiri {

void SceneManager::pushState(std::unique_ptr<GameState> state) {
    pending_.push_back({PendingOpType::Push, std::move(state)});
}

void SceneManager::popState() {
    pending_.push_back({PendingOpType::Pop, nullptr});
}

void SceneManager::changeState(std::unique_ptr<GameState> state) {
    pending_.push_back({PendingOpType::ReplaceTop, std::move(state)});
}

void SceneManager::clearAndSet(std::unique_ptr<GameState> state) {
    pending_.push_back({PendingOpType::ClearAllAndSet, std::move(state)});
}

void SceneManager::applyPending(Engine& engine) {
    if (pending_.empty()) return;
    auto ops = std::move(pending_);
    pending_.clear();

    for (auto& op : ops) {
        switch (op.type) {
            case PendingOpType::Push:
                if (op.state) {
                    stack_.push_back(std::move(op.state));
                    stack_.back()->onEnter(engine);
                }
                break;

            case PendingOpType::Pop:
                if (!stack_.empty()) {
                    stack_.back()->onExit(engine);
                    stack_.pop_back();
                }
                break;

            case PendingOpType::ReplaceTop:
                if (!stack_.empty()) {
                    stack_.back()->onExit(engine);
                    stack_.pop_back();
                }
                if (op.state) {
                    stack_.push_back(std::move(op.state));
                    stack_.back()->onEnter(engine);
                }
                break;

            case PendingOpType::ClearAllAndSet:
                while (!stack_.empty()) {
                    stack_.back()->onExit(engine);
                    stack_.pop_back();
                }
                if (op.state) {
                    stack_.push_back(std::move(op.state));
                    stack_.back()->onEnter(engine);
                }
                break;
        }
    }
}

void SceneManager::handleInput(Engine& engine) {
    if (!stack_.empty()) {
        stack_.back()->handleInput(engine);
    }
}

void SceneManager::update(Engine& engine, float dt) {
    if (stack_.empty()) return;
    int firstToUpdate = static_cast<int>(stack_.size()) - 1;
    while (firstToUpdate > 0 && !stack_[firstToUpdate]->blocksUpdateBelow()) {
        --firstToUpdate;
    }
    for (int i = firstToUpdate; i < static_cast<int>(stack_.size()); ++i) {
        stack_[i]->update(engine, dt);
    }
}

void SceneManager::render(Engine& engine, SDL_Renderer* renderer) {
    if (stack_.empty()) return;
    int firstVisible = static_cast<int>(stack_.size()) - 1;
    while (firstVisible > 0 && stack_[firstVisible]->isTransparent()) {
        --firstVisible;
    }
    for (int i = firstVisible; i < static_cast<int>(stack_.size()); ++i) {
        stack_[i]->render(engine, renderer);
    }
}

} // namespace kurokiri
