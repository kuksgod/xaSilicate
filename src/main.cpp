#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <vector>
#include <string>

using namespace geode::prelude;

struct MacroStep {
    int frame;
    bool down;
    int button;
    bool isPlayer1;
    float x;
    float y;
    double yVel;
};

class SilicateEngine {
public:
    std::vector<MacroStep> steps;
    int currentFrame = 0;
    size_t playIndex = 0;
    int loadedLevelId = -1;

    static SilicateEngine& get() {
        static SilicateEngine instance;
        return instance;
    }

    std::string getMode() {
        return Mod::get()->getSettingValue<std::string>("mode");
    }

    void rollbackToFrame(int frame) {
        while (!steps.empty() && steps.back().frame >= frame) {
            steps.pop_back();
        }
    }
};

class $modify(SilicateBaseLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);

        auto& eng = SilicateEngine::get();
        if (eng.getMode() == "Record") {
            PlayerObject* target = isPlayer1 ? m_player1 : m_player2;
            if (!target && m_player1) target = m_player1;
            if (target) {
                eng.steps.push_back({
                    eng.currentFrame,
                    down,
                    button,
                    isPlayer1,
                    target->getPositionX(),
                    target->getPositionY(),
                    target->m_yVelocity
                });
            }
        }
    }
};

class $modify(SilicatePlayLayer, PlayLayer) {
    struct Fields {
        std::vector<int> checkpointFrames;
    };

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();

        auto& eng = SilicateEngine::get();
        int id = m_level ? m_level->m_levelID.value() : -1;
        if (eng.loadedLevelId != id) {
            eng.steps.clear();
            eng.loadedLevelId = id;
        }
        eng.currentFrame = 0;
        eng.playIndex = 0;
        m_fields->checkpointFrames.clear();
    }

    void storeCheckpoint(CheckpointObject* cp) {
        PlayLayer::storeCheckpoint(cp);
        m_fields->checkpointFrames.push_back(SilicateEngine::get().currentFrame);
    }

    void removeLastCheckpoint() {
        PlayLayer::removeLastCheckpoint();
        if (!m_fields->checkpointFrames.empty()) {
            m_fields->checkpointFrames.pop_back();
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        auto& eng = SilicateEngine::get();

        int restoreFrame = 0;
        if (m_isPracticeMode && !m_fields->checkpointFrames.empty()) {
            restoreFrame = m_fields->checkpointFrames.back();
        } else {
            m_fields->checkpointFrames.clear();
        }

        eng.currentFrame = restoreFrame;

        if (eng.getMode() == "Record") {
            eng.rollbackToFrame(restoreFrame);
        } else if (eng.getMode() == "Playback") {
            eng.playIndex = 0;
            while (eng.playIndex < eng.steps.size() && eng.steps[eng.playIndex].frame < restoreFrame) {
                eng.playIndex++;
            }
        }
    }

    void postUpdate(float dt) {
        auto& eng = SilicateEngine::get();
        std::string mode = eng.getMode();

        if (mode != "Off" && Mod::get()->getSettingValue<bool>("safe-mode")) {
            m_isTestMode = true;
        }

        if (mode == "Playback") {
            bool useFix = Mod::get()->getSettingValue<bool>("frame-fix");
            while (eng.playIndex < eng.steps.size() && eng.steps[eng.playIndex].frame <= eng.currentFrame) {
                const auto& step = eng.steps[eng.playIndex];
                if (useFix) {
                    PlayerObject* target = step.isPlayer1 ? m_player1 : m_player2;
                    if (target) {
                        target->setPosition({step.x, step.y});
                        target->m_yVelocity = step.yVel;
                    }
                }
                this->handleButton(step.down, step.button, step.isPlayer1);
                eng.playIndex++;
            }
        }

        PlayLayer::postUpdate(dt);

        if (!m_player1 || !m_player1->m_isDead) {
            eng.currentFrame++;
        }
    }
};
