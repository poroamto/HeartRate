
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>

using namespace geode::prelude;

namespace {
    constexpr float kPanelWidth = 118.f;
    constexpr float kPanelHeight = 32.f;

    std::uint32_t makeSeed() {
        static std::uint32_t counter = 0;
        ++counter;

        std::random_device rd;
        const auto now = static_cast<std::uint64_t>(
            std::chrono::steady_clock::now().time_since_epoch().count()
        );

        return static_cast<std::uint32_t>(rd())
            ^ static_cast<std::uint32_t>(rd() << 1)
            ^ static_cast<std::uint32_t>(now)
            ^ (counter * 0x9E3779B9u);
    }
}

class $modify(HeartRatePlayLayer, PlayLayer) {
    struct Fields {
        CCScale9Sprite* outer = nullptr;
        CCScale9Sprite* inner = nullptr;
        CCLabelTTF* heart = nullptr;
        CCLabelBMFont* value = nullptr;

        std::mt19937 rng;

        float bpm = 100.f;
        float startBpm = 100.f;
        float targetBpm = 100.f;

        float holdElapsed = 0.f;
        float holdDuration = 5.f;

        float transitionElapsed = 0.f;
        float transitionDuration = 4.f;

        float maxBpm = 180.f;

        int displayedValue = -1;

        bool transitioning = false;
        bool frequentChanges = false;
        bool longHolds = false;
    };

    float randomFloat(float min, float max) {
        auto* f = m_fields.self();
        std::uniform_real_distribution<float> dist(min, max);
        return dist(f->rng);
    }

    bool randomChance(float probability) {
        auto* f = m_fields.self();
        std::bernoulli_distribution dist(probability);
        return dist(f->rng);
    }

    void makeNewAttempt() {
        auto* f = m_fields.self();

        f->rng.seed(makeSeed());

        // Different behavior for every attempt.
        f->frequentChanges = randomChance(0.35f);
        f->longHolds = randomChance(0.30f);

        // Rare attempts have a lower maximum.
        if (randomChance(0.10f)) {
            f->maxBpm = randomFloat(140.f, 150.f);
        }
        else {
            f->maxBpm = randomFloat(160.f, 180.f);
        }

        // Random starting BPM.
        f->bpm = randomFloat(90.f, 110.f);
        f->startBpm = f->bpm;
        f->targetBpm = f->bpm;

        f->holdElapsed = 0.f;
        f->holdDuration = randomFloat(1.f, 3.f);

        f->transitionElapsed = 0.f;
        f->transitionDuration = 5.f;

        f->transitioning = false;
        f->displayedValue = -1;
    }

    void chooseNextTarget(float percent) {
        auto* f = m_fields.self();

        const bool secondHalf = percent >= 50.f;

        float minimum = secondHalf ? 125.f : 90.f;
        float maximum = secondHalf ? f->maxBpm : 125.f;

        // Different holding times.
        if (secondHalf) {
            if (f->frequentChanges) {
                f->holdDuration = randomFloat(1.f, 3.f);
            }
            else if (f->longHolds) {
                f->holdDuration = randomFloat(7.f, 12.f);
            }
            else {
                f->holdDuration = randomFloat(2.f, 8.f);
            }
        }
        else {
            if (f->longHolds) {
                f->holdDuration = randomFloat(8.f, 12.f);
            }
            else {
                f->holdDuration = randomFloat(4.f, 10.f);
            }
        }

        float target = randomFloat(minimum, maximum);

        // Allow both rises and falls.
        // Avoid making every change just one BPM.
        if (std::abs(target - f->bpm) < 4.f) {
            float direction = randomChance(0.5f) ? 1.f : -1.f;
            target = f->bpm + direction * randomFloat(5.f, 14.f);
        }

        target = std::clamp(target, minimum, maximum);

        f->startBpm = f->bpm;
        f->targetBpm = target;

        if (secondHalf) {
            if (f->frequentChanges) {
                f->transitionDuration = randomFloat(1.f, 2.5f);
            }
            else {
                f->transitionDuration = randomFloat(1.5f, 5.f);
            }
        }
        else {
            f->transitionDuration = randomFloat(3.f, 10.f);
        }

        f->transitionElapsed = 0.f;
        f->transitioning = true;
        f->holdElapsed = 0.f;
    }

    void updateBpm(float dt, float percent) {
        auto* f = m_fields.self();

        percent = std::clamp(percent, 0.f, 100.f);

        // Do not jump immediately to 125 BPM at 50%.
        // The next target will gradually move into the second range.
        if (f->transitioning) {
            f->transitionElapsed += dt;

            float t = std::clamp(
                f->transitionElapsed / f->transitionDuration,
                0.f, 1.f
            );

            float smooth = t * t * (3.f - 2.f * t);

            f->bpm = f->startBpm
                + (f->targetBpm - f->startBpm) * smooth;

            if (t >= 1.f) {
                f->bpm = f->targetBpm;
                f->transitioning = false;
                f->holdElapsed = 0.f;
            }
        }
        else {
            f->holdElapsed += dt;

            if (f->holdElapsed >= f->holdDuration) {
                chooseNextTarget(percent);
            }
        }

        // Keep the displayed value within the attempt's limits.
        f->bpm = std::clamp(f->bpm, 90.f, f->maxBpm);
    }

    void updateValueColor(int bpm) {
        auto* f = m_fields.self();
        if (!f->value) return;

        if (bpm < 120) {
            f->value->setColor({35, 245, 65});
        }
        else if (bpm < 130) {
            f->value->setColor({255, 90, 35});
        }
        else {
            f->value->setColor({255, 35, 35});
        }
    }

    void createHud() {
        auto* f = m_fields.self();
        if (f->outer) return;

        auto win = CCDirector::get()->getWinSize();

        auto* parent = m_uiLayer
            ? static_cast<CCNode*>(m_uiLayer)
            : static_cast<CCNode*>(this);

        const float panelX = win.width + 24.f;
        const float panelY = win.height - 20.f;

        f->outer = CCScale9Sprite::create("GJ_button_01.png");
        f->inner = CCScale9Sprite::create("GJ_button_01.png");

        if (f->outer && f->inner) {
            f->outer->setContentSize({
                kPanelWidth, kPanelHeight
            });
            f->outer->setColor({255, 255, 255});
            f->outer->setOpacity(255);
            f->outer->setAnchorPoint({1.f, 0.5f});
            f->outer->setPosition({panelX, panelY});
            f->outer->setZOrder(9999);

            f->inner->setContentSize({
                kPanelWidth - 3.f,
                kPanelHeight - 3.f
            });
            f->inner->setColor({0, 0, 0});
            f->inner->setOpacity(255);
            f->inner->setAnchorPoint({1.f, 0.5f});
            f->inner->setPosition({
                panelX - 1.5f, panelY
            });
            f->inner->setZOrder(10000);

            parent->addChild(f->outer);
            parent->addChild(f->inner);
        }

        f->heart = CCLabelTTF::create("♥", "Arial", 23.f);

        if (f->heart) {
            f->heart->setColor({255, 20, 35});
            f->heart->setAnchorPoint({0.5f, 0.5f});
            f->heart->setPosition({
                win.width - 68.f, panelY
            });
            f->heart->setZOrder(10001);
            parent->addChild(f->heart);
        }

        f->value = CCLabelBMFont::create("100", "bigFont.fnt");

        if (f->value) {
            f->value->setScale(0.43f);
            f->value->setAnchorPoint({0.f, 0.5f});
            f->value->setPosition({
                win.width - 48.f, panelY
            });
            f->value->setZOrder(10001);
            parent->addChild(f->value);
            updateValueColor(100);
        }
    }

    bool init(
        GJGameLevel* level,
        bool useReplay,
        bool dontCreateObjects
    ) {
        if (!PlayLayer::init(
            level, useReplay, dontCreateObjects
        )) {
            return false;
        }

        makeNewAttempt();
        createHud();

        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        makeNewAttempt();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        auto* f = m_fields.self();
        if (!f->value) return;

        float percent = getCurrentPercent();

        updateBpm(dt, percent);

        int next = static_cast<int>(std::lround(f->bpm));

        if (next != f->displayedValue) {
            f->displayedValue = next;

            f->value->setString(
                std::to_string(next).c_str()
            );

            updateValueColor(next);
        }
    }
};

