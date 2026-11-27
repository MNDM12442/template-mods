#include <Geode/Geode.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/modify/EditorUI.hpp>

using namespace geode::prelude;

constexpr int BAR_TAG = 91001;
constexpr int GRID_TAG = 91002;
constexpr int SPAWN_TRIGGER_ID = 1268;

// x where the song is at level time t (seconds): bisect the game's own x->time function.
// A straight path is assumed, which is exactly what a tp loop breaks in the vanilla bar.
static float xForTime(LevelEditorLayer* l, float t) {
    float lo = 0.f, hi = 1000000.f;
    for (int i = 0; i < 32; ++i) {
        float mid = (lo + hi) * 0.5f;
        if (l->timeForXPos(mid) < t) lo = mid; // VERIFY: timeForXPos exists with this signature
        else hi = mid;
    }
    return lo;
}

static void buildGrid(LevelEditorLayer* l, CCNode* parent) {
    auto mod = Mod::get();
    float bpm = mod->getSettingValue<double>("bpm");
    float first = mod->getSettingValue<double>("first-beat");
    float offset = mod->getSettingValue<double>("song-offset");
    float len = FMODAudioEngine::sharedEngine()->getMusicLengthMS(0) / 1000.f; // VERIFY: getMusicLengthMS
    float step = 60.f / bpm;

    auto grid = CCDrawNode::create();
    grid->setTag(GRID_TAG);
    for (int i = 0; first + i * step < len; ++i) {
        float x = xForTime(l, first + i * step - offset);
        float a = (i % 4 == 0) ? 0.5f : 0.2f; // brighter every 4th beat
        grid->drawSegment({x, -1000.f}, {x, 3000.f}, 0.5f, {1.f, 1.f, 1.f, a});
    }
    parent->addChild(grid, 999);
}

class $modify(SyncLayer, LevelEditorLayer) {
    void update(float dt) {
        LevelEditorLayer::update(dt);

        auto layer = m_objectLayer;
        auto bar = layer->getChildByTag(BAR_TAG);

        if (m_playbackMode != PlaybackMode::Playing) {
            if (bar) {
                bar->removeFromParent();
                layer->removeChildByTag(GRID_TAG);
            }
            return;
        }

        if (!bar) {
            auto b = CCLayerColor::create({255, 140, 0, 255}, 2.f, 4000.f);
            b->setTag(BAR_TAG);
            b->setPositionY(-1000.f);
            layer->addChild(b, 1000);
            bar = b;
            buildGrid(this, layer);
        }

        float offset = Mod::get()->getSettingValue<double>("song-offset");
        float t = FMODAudioEngine::sharedEngine()->getMusicTimeMS(0) / 1000.f - offset;
        bar->setPositionX(xForTime(this, t));
    }
};

// After "create loop", put a tick-aligned delay on the last spawn trigger.
// 0.005s is 1.2 ticks at 240 TPS, so the teleport fires after 1 tick, then 2, uneven -> stutter.
class $modify(LoopUI, EditorUI) {
    void onCreateLoop(CCObject* sender) { // VERIFY: onCreateLoop exists
        EditorUI::onCreateLoop(sender);

        auto sel = this->getSelectedObjects();
        if (!sel) return;

        EffectGameObject* last = nullptr;
        for (auto obj : CCArrayExt<GameObject*>(sel)) {
            if (obj->m_objectID == SPAWN_TRIGGER_ID) last = static_cast<EffectGameObject*>(obj);
        }
        if (!last) return;

        auto ticks = Mod::get()->getSettingValue<int64_t>("loop-ticks");
        auto tps = Mod::get()->getSettingValue<int64_t>("tps");
        // minus a quarter tick so float error can't push it to ticks+1
        last->m_spawnDelay = (ticks - 0.25f) / tps; // VERIFY: field holding spawn trigger delay
    }
};