#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

using namespace geode::prelude;

// Track bounce mode state per play session
struct BounceState {
    bool active = false;
    bool wasOnGround = false;
    float lastYVel = 0.f;
    bool gravityFlipped = false;

    static BounceState& get() {
        static BounceState s;
        return s;
    }

    void reset() {
        active = true;
        wasOnGround = false;
        lastYVel = 0.f;
        gravityFlipped = false;
    }
};

// ============ PlayLayer hooks ============

class $modify(BouncePlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;

        if (Mod::get()->getSettingValue<bool>("enabled")) {
            BounceState::get().reset();
            geode::log::info("Bounce Mode activated!");
        }

        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();

        if (Mod::get()->getSettingValue<bool>("enabled")) {
            BounceState::get().reset();

            // Reset gravity to normal
            if (m_player1) {
                m_player1->m_isUpsideDown = false;
            }
        }
    }

    void update(float dt) {
        PlayLayer::update(dt);

        auto& state = BounceState::get();
        if (!state.active || !m_player1) return;
        if (!Mod::get()->getSettingValue<bool>("enabled")) return;

        auto* player = m_player1;
        float yVel = player->m_yVelocity;
        bool onGround = player->m_isOnGround;
        float bounceStr = static_cast<float>(
            Mod::get()->getSettingValue<double>("bounce-strength")
        );

        // Detect landing: was not on ground, now is on ground
        if (onGround && !state.wasOnGround) {
            // Bounce! Apply upward velocity proportional to impact speed
            float impactSpeed = std::abs(state.lastYVel);
            float bounceVel = impactSpeed * bounceStr;

            // Minimum bounce so it's always visible
            if (bounceVel < 5.f) bounceVel = 5.f;
            // Cap it so we don't fly to space
            if (bounceVel > 25.f) bounceVel = 25.f;

            // Bounce direction depends on gravity
            if (player->m_isUpsideDown) {
                player->m_yVelocity = -bounceVel;
            } else {
                player->m_yVelocity = bounceVel;
            }

            // Push player slightly off ground so onGround resets
            float nudge = player->m_isUpsideDown ? -2.f : 2.f;
            player->setPositionY(player->getPositionY() + nudge);
        }

        state.wasOnGround = onGround;
        state.lastYVel = yVel;
    }

    void onQuit() {
        BounceState::get().active = false;
        PlayLayer::onQuit();
    }
};

// ============ PlayerObject hooks - gravity flip on click ============

class $modify(BouncePlayerObject, PlayerObject) {
    void pushButton(PlayerButton btn) {
        auto& state = BounceState::get();

        if (state.active && btn == PlayerButton::Jump
            && Mod::get()->getSettingValue<bool>("enabled")) {

            // Flip gravity instead of normal jump
            m_isUpsideDown = !m_isUpsideDown;
            state.gravityFlipped = m_isUpsideDown;

            // Give a small velocity kick in the new gravity direction
            if (m_isUpsideDown) {
                m_yVelocity = -8.f;
            } else {
                m_yVelocity = 8.f;
            }

            // Don't call original pushButton — we override the jump entirely
            return;
        }

        PlayerObject::pushButton(btn);
    }
};
