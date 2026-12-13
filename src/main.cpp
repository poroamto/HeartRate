
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <algorithm>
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
        float maxBpm = 180.f;
        float updateTimer = 0.f;

        int displayedValue = -1;

        bool lowProfile = false;
    };

    float randomFloat(float min, float max) {
        auto* f = m_fields.self();
        std::uniform_real_distribution<float> dist(min, max);
        return dist(f->rng);
    }

    int randomInt(int min, int max) {
        auto* f = m_fields.self();
        std::uniform_int_distribution<int> dist(min, max);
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

        f->lowProfile = randomChance(0.10f);

        if (f->lowProfile) {
            f->maxBpm = randomFloat(140.f, 150.f);
        }
        else {
            f->maxBpm = randomFloat(160.f, 180.f);
        }

        f->bpm = randomFloat(90.f, 110.f);
        f->startBpm = f->bpm;

        f->updateTimer = 0.f;
        f->displayedValue = -1;
    }

    void updateBpm(float percent) {
        auto* f = m_fields.self();

        const bool secondHalf = percent >= 50.f;

        if (!secondHalf) {
            // Случайные колебания первой половины.
            int change = randomInt(-2, 3);

            if (randomChance(0.20f)) {
                change = 0;
            }

            f->bpm += static_cast<float>(change);

            // Плавно повышающаяся нижняя граница.
            // В начале почти не влияет на пульс,
            // ближе к 50% постепенно поднимается к 120.
            float progress = std::clamp(percent / 50.f, 0.f, 1.f);

            // Квадратичная кривая: медленнее в начале,
            // активнее ближе к середине уровня.
            float smoothProgress = progress * progress;

            float minimum = f->startBpm
                + (120.f - f->startBpm) * smoothProgress;

            f->bpm = std::max(f->bpm, minimum);

            // Если случайное изменение превысило 125,
            // отражаем его обратно, а не обрезаем и не замораживаем.
            if (f->bpm > 125.f) {
                f->bpm = 125.f - (f->bpm - 125.f);
            }

            f->bpm = std::clamp(f->bpm, minimum, 125.f);

            // На 50% гарантируем минимум 120.
            if (percent >= 50.f) {
                f->bpm = std::max(f->bpm, 120.f);
            }
        }
        else {
            // Вторая половина: сохраняем прежнюю механику.
            int change = randomInt(-3, 4);

            if (randomChance(0.15f)) {
                change = 0;
            }

            if (f->bpm < 125.f) {
                change = randomInt(1, 3);
            }

            f->bpm += static_cast<float>(change);

            f->bpm = std::clamp(
                f->bpm,
                90.f,
                f->maxBpm
            );
        }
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

        f->updateTimer += dt;

        if (f->updateTimer < 1.f) {
            return;
        }

        f->updateTimer -= 1.f;

        float percent = getCurrentPercent();

        updateBpm(percent);

        int next = static_cast<int>(
            std::lround(f->bpm)
        );

        if (next != f->displayedValue) {
            f->displayedValue = next;

            f->value->setString(
                std::to_string(next).c_str()
            );

            updateValueColor(next);
        }
    }
};

