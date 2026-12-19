#include "core/Engine.hpp"
#include "scenes/FlashbackState.hpp"
#include "scenes/GameplayState.hpp"
#include "scenes/SceneManager.hpp"
#include "scenes/TitleState.hpp"
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    bool smokeTest = false;
    std::string startChapter;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--smoke-test") {
            smokeTest = true;
        } else if (arg == "--chapter" && i + 1 < argc) {
            startChapter = argv[++i];
        }
    }

    kurokiri::Engine engine;
    if (!engine.init("KUROKIRI: Blade of Vengeance", 1280, 720, smokeTest)) {
        std::cerr << "Failed to initialize Kurokiri engine.\n";
        return 1;
    }

    if (!startChapter.empty()) {
        if (startChapter.find("prologue") != std::string::npos) {
            engine.scenes().pushState(std::make_unique<kurokiri::FlashbackState>(startChapter));
        } else {
            engine.scenes().pushState(std::make_unique<kurokiri::GameplayState>(startChapter));
        }
    } else {
        engine.scenes().pushState(std::make_unique<kurokiri::TitleState>());
    }
    engine.scenes().applyPending(engine);

    engine.run(smokeTest ? 90 : -1);
    engine.shutdown();
    return 0;
}
