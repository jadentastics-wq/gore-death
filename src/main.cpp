#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include "GoreBurst.hpp"

using namespace geode::prelude;

class $modify(GorePlayLayer, PlayLayer) {
    struct Fields {
        std::vector<Ref<CCNode>> bursts;
        Ref<CCDrawNode> stains;
        int stainCount = 0;
    };

    void spawnGore(PlayerObject* player) {
        auto parent = player->getParent();
        if (!parent) return;

        auto mod = Mod::get();
        auto blood = mod->getSettingValue<ccColor3B>("blood-color");
        auto amount = static_cast<float>(mod->getSettingValue<double>("gore-amount"));
        auto pos = player->getPosition();

        if (mod->getSettingValue<bool>("stains")) {
            if (!m_fields->stains) {
                m_fields->stains = gore::makeCanvas();
                parent->addChild(m_fields->stains, player->getZOrder() - 1);
            }
            // keeps long practice sessions from piling up geometry
            if (++m_fields->stainCount > 40) {
                m_fields->stains->clear();
                m_fields->stainCount = 1;
            }
            gore::splat(m_fields->stains, pos, blood, amount);
        }

        auto burst = gore::Burst::create(
            pos, blood, player->m_playerColor1, amount,
            mod->getSettingValue<bool>("chunks"),
            player->m_isUpsideDown ? -1.f : 1.f
        );
        if (burst) {
            parent->addChild(burst, player->getZOrder() + 100);
            m_fields->bursts.push_back(burst);
        }

        if (mod->getSettingValue<bool>("flash")) {
            auto flash = CCLayerColor::create({ 150, 0, 0, 90 });
            flash->runAction(CCSequence::create(
                CCFadeTo::create(.35f, 0), CCRemoveSelf::create(), nullptr
            ));
            this->addChild(flash, 1000);
        }
    }

    void resetLevel() {
        for (auto& burst : m_fields->bursts) burst->removeFromParent();
        m_fields->bursts.clear();
        if (m_fields->stains && !Mod::get()->getSettingValue<bool>("stains")) {
            m_fields->stains->clear();
        }
        PlayLayer::resetLevel();
    }
};

class $modify(GorePlayerObject, PlayerObject) {
    void playerDestroyed(bool p0) {
        PlayerObject::playerDestroyed(p0);

        if (!Mod::get()->getSettingValue<bool>("enabled")) return;
        auto layer = PlayLayer::get();
        if (!layer || (this != layer->m_player1 && this != layer->m_player2)) return;

        static_cast<GorePlayLayer*>(layer)->spawnGore(this);
    }
};
