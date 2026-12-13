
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
    // Compact HUD dimensions.
    constexpr float kPanelWidth = 145.f;
    constexpr float kPanelHeight = 44.f;

    constexpr std::array<float, 11> kBase = {
        105.f, 107.f, 110.f, 120.f, 130.f,
        137.f, 145.f, 155.f, 165.f, 169.f, 172.f
    };

    float clampPercent(float p) {
        return std::clamp(p, 0.f, 100.f);
    }

    std::uint32_t makeSeed() {
        static std::uint32_t attemptCounter = 0;
        ++attemptCounter;

        std::random_device rd;
        const auto now = static_cast<std::uint64_t>(
            std::chrono::steady_clock::now().time_since_epoch().count()
        );

        return static_cast<std::uint32_t>(rd())
            ^ static_cast<std::uint32_t>(rd() << 1)
            ^ static_cast<std::uint32_t>(now)
            ^ (attemptCounter * 0x9E3779B9u);
    }
}

class $modify(HeartRatePlayLayer, PlayLayer) {
    struct Fields {
        CCScale9Sprite* outer = nullptr;
        CCScale9Sprite* inner = nullptr;
        CCLabelTTF* heart = nullptr;
        CCLabelBMFont* value = nullptr;

        std::array<float, 11> knots{};
        int displayedValue = -1;
        bool curveReady = false;
    };

    void makeNewAttemptCurve() {
        auto* f = m_fields.self();

        std::mt19937 rng(makeSeed());
        std::uniform_real_distribution<float> jitter(-4.5f, 4.5f);

        for (size_t i = 0; i < f->knots.size(); ++i) {
            f->knots[i] = kBase[i] + jitter(rng);
        }

        // Beginning: 90–110 BPM.
        f->knots[0] = std::clamp(f->knots[0], 90.f, 110.f);
        f->knots[1] = std::clamp(f->knots[1], 95.f, 115.f);

        // Middle: approximately 130–150 BPM.
        f->knots[4] = std::clamp(f->knots[4], 125.f, 145.f);
        f->knots[5] = std::clamp(f->knots[5], 130.f, 150.f);
        f->knots[6] = std::clamp(f->knots[6], 135.f, 155.f);

        // End: 160–180 BPM.
        f->knots[9] = std::clamp(f->knots[9], 158.f, 178.f);
        f->knots[10] = std::clamp(f->knots[10], 160.f, 180.f);

        // Prevent the curve from going backwards.
        for (size_t i = 1; i < f->knots.size(); ++i) {
            f->knots[i] = std::max(f->knots[i], f->knots[i - 1] + 0.5f);
        }

        f->curveReady = true;
        f->displayedValue = -1;
    }

    float valueAt(float percent) {
        auto* f = m_fields.self();

        if (!f->curveReady) {
            makeNewAttemptCurve();
        }

        const float scaled = clampPercent(percent) / 10.f;
        const int index = std::min(static_cast<int>(scaled), 9);
        const float t = scaled - static_cast<float>(index);

        const float smooth = t * t * (3.f - 2.f * t);

        return f->knots[index]
            + (f->knots[index + 1] - f->knots[index]) * smooth;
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

        // Rounded outer frame.
        f->outer = CCScale9Sprite::create("GJ_button_01.png");
        f->inner = CCScale9Sprite::create("GJ_button_01.png");

        if (f->outer && f->inner) {
            f->outer->setContentSize({kPanelWidth, kPanelHeight});
            f->outer->setColor({255, 255, 255});
            f->outer->setOpacity(255);
            f->outer->setAnchorPoint({1.f, 0.5f});
            f->outer->setPosition({win.width + 36.f, win.height - 55.f});
            f->outer->setZOrder(9999);

            f->inner->setContentSize({
                kPanelWidth - 4.f,
                kPanelHeight - 4.f
            });
            f->inner->setColor({0, 0, 0});
            f->inner->setOpacity(255);
            f->inner->setAnchorPoint({1.f, 0.5f});
            f->inner->setPosition({
                win.width + 34.f,
                win.height - 55.f
            });
            f->inner->setZOrder(10000);

            parent->addChild(f->outer);
            parent->addChild(f->inner);
        }

        // Red heart.
        f->heart = CCLabelTTF::create("♥", "Arial", 31.f);

        if (f->heart) {
            f->heart->setColor({255, 20, 35});
            f->heart->setAnchorPoint({0.5f, 0.5f});
            f->heart->setPosition({
                win.width - 78.f,
                win.height - 55.f
            });
            f->heart->setZOrder(10001);
            parent->addChild(f->heart);
        }

        // BPM number.
        f->value = CCLabelBMFont::create("90", "bigFont.fnt");

        if (f->value) {
            f->value->setScale(0.58f);
            f->value->setAnchorPoint({0.f, 0.5f});
            f->value->setPosition({
                win.width - 55.f,
                win.height - 55.f
            });
            f->value->setZOrder(10001);
            parent->addChild(f->value);
            updateValueColor(90);
        }
    }

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) {
            return false;
        }

        makeNewAttemptCurve();
        createHud();

        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        makeNewAttemptCurve();
    }

    void update(float dt) {
        PlayLayer::update(dt);

        auto* f = m_fields.self();
        if (!f->value) return;

        const float percent = static_cast<float>(getCurrentPercent());
        const int next = static_cast<int>(
            std::lround(valueAt(percent))
        );

        if (next != f->displayedValue) {
            f->displayedValue = next;

            f->value->setString(std::to_string(next).c_str());
            updateValueColor(next);
        }
    }
};

