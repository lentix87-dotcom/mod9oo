#include <Geode/Geode.hpp>
#include <Geode/modify/CCDirector.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <Geode/modify/GameManager.hpp>
#include <Geode/modify/GJGameLevel.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include "ModMenuPopup.hpp"
#include "Settings.hpp"

using namespace geode::prelude;

namespace {

constexpr float PI_F = 3.14159265f;

ccColor4F PM(ccColor3B c, float a) {
    return { (c.r / 255.f) * a, (c.g / 255.f) * a, (c.b / 255.f) * a, a };
}

void drawBtnRoundRect(CCDrawNode* n, CCPoint o, CCSize s, float r, ccColor4F fill, float bw, ccColor4F bc) {
    if (s.width < 1.f || s.height < 1.f) return;
    r = std::clamp(r, 0.f, std::min(s.width, s.height) * 0.5f - 0.1f);

    std::vector<CCPoint> pts;
    pts.reserve(44);
    auto pushUnique = [&](float x, float y) {
        CCPoint p = ccp(x, y);
        if (!pts.empty() && std::abs(pts.back().x - p.x) < 0.05f && std::abs(pts.back().y - p.y) < 0.05f) return;
        pts.push_back(p);
    };

    if (r < 0.5f) {
        pushUnique(o.x, o.y);
        pushUnique(o.x + s.width, o.y);
        pushUnique(o.x + s.width, o.y + s.height);
        pushUnique(o.x, o.y + s.height);
    } else {
        constexpr int SEG = 9;
        auto addCorner = [&](float cx, float cy, float startAngle) {
            for (int i = 0; i <= SEG; i++) {
                float a = startAngle + (PI_F * 0.5f) * (static_cast<float>(i) / SEG);
                pushUnique(cx + r * std::cos(a), cy + r * std::sin(a));
            }
        };
        addCorner(o.x + s.width - r, o.y + s.height - r, 0.f);
        addCorner(o.x + r,           o.y + s.height - r, PI_F * 0.5f);
        addCorner(o.x + r,           o.y + r,           PI_F);
        addCorner(o.x + s.width - r, o.y + r,           PI_F * 1.5f);
    }
    while (pts.size() > 3 && std::abs(pts.front().x - pts.back().x) < 0.05f && std::abs(pts.front().y - pts.back().y) < 0.05f) {
        pts.pop_back();
    }
    if (pts.size() >= 3) {
        n->drawPolygon(pts.data(), static_cast<unsigned int>(pts.size()), fill, bw, bc);
    }
}

void drawBtnCircle(CCDrawNode* n, CCPoint c, float r, ccColor4F col, int segs = 20) {
    std::vector<CCPoint> pts(segs);
    for (int i = 0; i < segs; i++) {
        float a = 2.f * PI_F * static_cast<float>(i) / static_cast<float>(segs);
        pts[i] = ccp(c.x + r * std::cos(a), c.y + r * std::sin(a));
    }
    n->drawPolygon(pts.data(), segs, col, 0.f, {0.f, 0.f, 0.f, 0.f});
}

// Плавающая кнопка "N" — FAB Nightmare Client с пружинным морфингом формы.
class FloatingNightmareButton : public CCLayer {
    CCDrawNode* m_bg = nullptr;
    CCLabelBMFont* m_lbl = nullptr;
    bool m_dragging = false;
    bool m_moved = false;
    CCPoint m_touchStart;
    CCPoint m_nodeStart;
    CCPoint m_targetPos;
    bool m_inPause = false;

    mm::Spring m_scaleSpring;
    mm::Spring m_radiusSpring;

    CCPoint toParentSpace(CCTouch* touch) {
        CCPoint loc = touch->getLocation();
        auto parent = this->getParent();
        return parent ? parent->convertToNodeSpace(loc) : loc;
    }

public:
    static FloatingNightmareButton* s_instance;

    static FloatingNightmareButton* get() { return s_instance; }

    static void ensureCreated() {
        if (s_instance) return;
        auto scene = CCDirector::get()->getRunningScene();
        if (!scene) return;

        auto btn = new FloatingNightmareButton();
        if (!btn->init()) {
            delete btn;
            return;
        }
        btn->retain();
        btn->setZOrder(5000);
        s_instance = btn;

        if (auto overlay = OverlayManager::get()) {
            overlay->addChild(btn);
        } else if (!btn->getParent()) {
            scene->addChild(btn);
        }
    }

    void setPausedState(bool paused) { m_inPause = paused; }

    bool init() override {
        if (!CCLayer::init()) return false;

        auto ws = CCDirector::get()->getWinSize();
        if (mm::state().btnX < 15.f || mm::state().btnY < 15.f ||
            mm::state().btnX > ws.width - 15.f || mm::state().btnY > ws.height - 15.f) {
            mm::state().btnX = 42.f;
            mm::state().btnY = ws.height - 64.f;
        }
        m_targetPos = ccp(mm::state().btnX, mm::state().btnY);

        this->ignoreAnchorPointForPosition(false);
        this->setAnchorPoint({0.5f, 0.5f});
        this->setContentSize({40.f, 40.f});
        this->setPosition(m_targetPos);

        m_scaleSpring.snap(1.f);
        m_radiusSpring.snap(std::clamp(mm::state().btnRadius, 0.f, 18.f));

        m_bg = CCDrawNode::create();
        this->addChild(m_bg, 1);

        m_lbl = CCLabelBMFont::create("N", "bigFont.fnt");
        m_lbl->setScale(0.50f);
        m_lbl->setPosition({20.f, 21.f});
        this->addChild(m_lbl, 2);

        this->setTouchMode(kCCTouchesOneByOne);
        this->setTouchEnabled(true);
        this->scheduleUpdate();
        return true;
    }

    void registerWithTouchDispatcher() override {
        CCDirector::get()->getTouchDispatcher()->addTargetedDelegate(this, -129, true);
    }

    bool shouldBeVisible() const {
        if (mm::state().menuOpen) return false;
        auto scene = CCDirector::get()->getRunningScene();
        if (scene && scene->getChildByType<FLAlertLayer>(0)) return false;

        auto pl = PlayLayer::get();
        if (!pl) return true;

        bool paused = m_inPause || pl->m_isPaused || (scene && scene->getChildByType<PauseLayer>(0) != nullptr);
        if (paused) return mm::on(mm::F::BtnShowInPause);
        return !mm::on(mm::F::BtnHideInGame);
    }

    void update(float dt) override {
        bool const vis = this->shouldBeVisible();
        this->setVisible(vis);
        if (!vis) {
            m_dragging = false;
            return;
        }

        float const realDt = std::clamp(dt / mm::timeScale(), 0.001f, 0.05f);
        auto const ms = mm::motion();
        auto const sm = mm::styleMetrics();

        CCPoint cur = this->getPosition();
        CCPoint next = ccp(
            cur.x + (m_targetPos.x - cur.x) * std::min(1.f, realDt * 20.f),
            cur.y + (m_targetPos.y - cur.y) * std::min(1.f, realDt * 20.f)
        );
        this->setPosition(next);

        float const styleRadOffset = (mm::state().designStyle == 2) ? -6.f : (mm::state().designStyle == 0 ? 2.f : 0.f);
        float const restRad = std::clamp(mm::state().btnRadius + styleRadOffset, 3.f, 18.f);
        float const pressedRad = (restRad > 6.f) ? std::max(4.f, restRad * 0.56f) : std::min(12.f, restRad + 3.f);
        m_radiusSpring.target = m_dragging ? pressedRad : restRad;
        m_scaleSpring.target = m_dragging ? sm.pressDip : 1.0f;
        m_radiusSpring.step(realDt, ms.fastSpatialStiffness, ms.fastSpatialDamping);
        m_scaleSpring.step(realDt, ms.fastSpatialStiffness, ms.fastSpatialDamping);

        float const a = std::clamp(mm::state().btnOpacity, 0.20f, 1.0f);
        float const rad = std::clamp(m_radiusSpring.value, 0.f, 18.f);
        float const baseSc = std::clamp(mm::state().btnScale, 0.55f, 1.60f);
        auto const cs = mm::colors();

        m_bg->clear();
        drawBtnRoundRect(m_bg, ccp(2.f, 0.5f), CCSize(36.f, 36.f), rad,
                         PM({0, 0, 0}, 0.28f * a), 0.f, {0.f, 0.f, 0.f, 0.f});
        drawBtnRoundRect(m_bg, ccp(2.f, 2.f), CCSize(36.f, 36.f), rad,
                         PM(cs.primaryContainer, a), 1.15f, PM(cs.primary, 0.78f * a));

        m_lbl->setColor(cs.onPrimaryContainer);
        m_lbl->setOpacity(static_cast<GLubyte>(255.f * a));
        this->setScale(std::max(0.35f, baseSc * m_scaleSpring.value));
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
        if (m_dragging || !touch || !this->shouldBeVisible()) return false;

        CCPoint touchPos = this->toParentSpace(touch);
        CCPoint center = this->getPosition();
        float halfHit = 23.f * std::clamp(mm::state().btnScale, 0.55f, 1.60f);

        if (std::abs(touchPos.x - center.x) > halfHit ||
            std::abs(touchPos.y - center.y) > halfHit) {
            return false;
        }

        m_dragging = true;
        m_moved = false;
        m_touchStart = touchPos;
        m_nodeStart = m_targetPos;
        return true;
    }

    void ccTouchMoved(CCTouch* touch, CCEvent*) override {
        if (!m_dragging || !touch) return;

        CCPoint cur = this->toParentSpace(touch);
        if (ccpDistance(cur, m_touchStart) > 5.f) {
            m_moved = true;
        }

        auto ws = CCDirector::get()->getWinSize();
        m_targetPos = ccp(
            std::clamp(m_nodeStart.x + (cur.x - m_touchStart.x), 22.f, ws.width - 22.f),
            std::clamp(m_nodeStart.y + (cur.y - m_touchStart.y), 22.f, ws.height - 22.f)
        );
        mm::state().btnX = m_targetPos.x;
        mm::state().btnY = m_targetPos.y;
    }

    void ccTouchEnded(CCTouch*, CCEvent*) override {
        if (!m_dragging) return;
        m_dragging = false;
        mm::saveAll();

        if (!m_moved) {
            if (auto p = ModMenuPopup::create()) {
                p->show();
            }
        }
    }

    void ccTouchCancelled(CCTouch*, CCEvent*) override {
        if (!m_dragging) return;
        m_dragging = false;
        mm::saveAll();
    }
};

FloatingNightmareButton* FloatingNightmareButton::s_instance = nullptr;
std::deque<std::chrono::steady_clock::time_point> g_clicks;

} // namespace

$on_mod(Loaded) {
    mm::load();
    mm::logInfo(fmt::format(
        "Loaded v2.3.0 | Style: {} | Stretch: {} ({:.2f}x/{:.2f}y) | Wallpaper: {}",
        mm::designStyleName(mm::state().designStyle),
        mm::on(mm::F::StretchScreen) ? "ON" : "OFF",
        mm::state().stretchX,
        mm::state().stretchY,
        mm::state().customBgPath.empty() ? "none" : mm::state().customBgPath
    ));
}

class $modify(MMNightmareDirector, CCDirector) {
    void drawScene() {
        FloatingNightmareButton::ensureCreated();
        mm::applySpeed(PlayLayer::get() != nullptr);
        mm::applyStretchScreen(this->getRunningScene());
        CCDirector::drawScene();
    }
};

class $modify(MMMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        static bool restored = false;
        if (!restored) {
            restored = true;
            mm::restoreGameVars();
        }
        return true;
    }
};

class $modify(MMPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        if (auto b = FloatingNightmareButton::get()) b->setPausedState(true);
    }
    void onResume(CCObject* sender) {
        if (auto b = FloatingNightmareButton::get()) b->setPausedState(false);
        PauseLayer::onResume(sender);
    }
    void onQuit(CCObject* sender) {
        if (auto b = FloatingNightmareButton::get()) b->setPausedState(false);
        PauseLayer::onQuit(sender);
    }
};

// ----- TPS Bypass, Хитбоксы, No Mirror и Hide Attempts -----
class $modify(MMFrameLayer, GJBaseGameLayer) {
    struct Fields {
        double tpsAccum = 0.0;
        bool inSubStep = false;
    };

    void update(float dt) {
        auto pl = PlayLayer::get();
        auto& f = m_fields;

        if (f->inSubStep || !pl || pl->m_isPaused) {
            GJBaseGameLayer::update(dt);
            return;
        }

        if (mm::on(mm::F::TpsBypass) && mm::state().customTps > 60) {
            float speedMult = mm::speed();
            double targetTps = static_cast<double>(std::clamp(mm::state().customTps, 60, 2400));
            double stepSize = (1.0 / targetTps) * static_cast<double>(speedMult);

            f->tpsAccum += static_cast<double>(dt);
            int steps = static_cast<int>(std::floor(f->tpsAccum / stepSize));
            if (steps > 20) {
                steps = 20;
                f->tpsAccum = 0.0;
            } else if (steps > 0) {
                f->tpsAccum -= steps * stepSize;
            }

            if (steps > 0) {
                f->inSubStep = true;
                float subDt = static_cast<float>(stepSize);
                for (int i = 0; i < steps; i++) {
                    GJBaseGameLayer::update(subDt);
                }
                f->inSubStep = false;
            }
        } else {
            f->tpsAccum = 0.0;
            GJBaseGameLayer::update(dt);
        }

        if (pl->m_attemptLabel) {
            pl->m_attemptLabel->setVisible(!mm::on(mm::F::HideAttempts));
        }
        if (mm::on(mm::F::Hitboxes)) {
            this->updateDebugDraw();
        }
    }

    void toggleFlipped(bool p0, bool p1) {
        if (mm::on(mm::F::NoMirror)) return;
        GJBaseGameLayer::toggleFlipped(p0, p1);
    }

    void updateDebugDraw() {
        if (!mm::on(mm::F::Hitboxes)) {
            GJBaseGameLayer::updateDebugDraw();
            return;
        }

        auto pl = PlayLayer::get();
        static unsigned int lastFrame = 0xFFFFFFFFu;
        unsigned int frame = CCDirector::get()->getTotalFrames();
        if (pl && frame == lastFrame) return;
        lastFrame = frame;

        bool wasPractice = pl ? pl->m_isPracticeMode : false;
        if (pl) pl->m_isPracticeMode = true;
        GJBaseGameLayer::updateDebugDraw();
        if (pl) pl->m_isPracticeMode = wasPractice;

        if (m_debugDrawNode) m_debugDrawNode->setVisible(true);
    }
};

class $modify(MMPlayLayer, PlayLayer) {
    struct Fields {
        CCNode* ovRoot = nullptr;
        CCDrawNode* ovBg = nullptr;
        CCLabelBMFont* ovLabel = nullptr;
        float hue = 0.f;

        std::chrono::steady_clock::time_point lastTime = std::chrono::steady_clock::now();
        int frameCount = 0;
        int stableFps = 60;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        mm::tainted() = false;
        mm::applyNoShake();

        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        auto root = CCNode::create();
        auto bg = CCDrawNode::create();
        auto label = CCLabelBMFont::create("", "chatFont.fnt");
        label->setAnchorPoint({0.f, 0.5f});

        root->addChild(bg, 1);
        root->addChild(label, 2);
        this->addChild(root, 1000);

        m_fields->ovRoot = root;
        m_fields->ovBg = bg;
        m_fields->ovLabel = label;
        m_fields->lastTime = std::chrono::steady_clock::now();

        mm::applySpeed(true);
        mm::applyHitboxes();
        if (auto b = FloatingNightmareButton::get()) b->setPausedState(false);
        return true;
    }

    void resetLevel() {
        if (!mm::cheating() && !m_startPosObject && (!m_isPracticeMode || !m_checkpointArray || m_checkpointArray->count() == 0)) {
            mm::tainted() = false;
        }
        PlayLayer::resetLevel();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        auto& f = m_fields;

        if (mm::cheating()) mm::tainted() = true;

        if (mm::on(mm::F::Jump)) {
            if (m_player1) m_player1->m_isOnGround = true;
            if (m_player2) m_player2->m_isOnGround = true;
        }

        f->frameCount++;
        auto now = std::chrono::steady_clock::now();
        double elapsed = std::chrono::duration<double>(now - f->lastTime).count();
        if (elapsed >= 0.40) {
            f->stableFps = static_cast<int>(std::lround(f->frameCount / elapsed));
            f->frameCount = 0;
            f->lastTime = now;
        }

        while (!g_clicks.empty() && std::chrono::duration<double>(now - g_clicks.front()).count() > 1.0) {
            g_clicks.pop_front();
        }

        bool rIcon = mm::on(mm::F::RainbowIcon);
        bool rBG = mm::on(mm::F::RainbowBG);
        if (rIcon || rBG) {
            f->hue += dt * mm::state().rainbowSpeed;
            if (f->hue > 1.f) f->hue -= 1.f;
        }
        if (rIcon) {
            auto c1 = mm::rainbow(f->hue);
            auto c2 = mm::rainbow(f->hue + 0.5f);
            if (m_player1) { m_player1->setColor(c1); m_player1->setSecondColor(c2); }
            if (m_player2) { m_player2->setColor(c2); m_player2->setSecondColor(c1); }
        }
        if (rBG && m_background) {
            m_background->setColor(mm::rainbow(f->hue + 0.3f));
        }
        if (m_player1) m_player1->setVisible(!mm::on(mm::F::HidePlayer));
        if (m_player2) m_player2->setVisible(!mm::on(mm::F::HidePlayer));

        if (!f->ovRoot || !f->ovLabel || !f->ovBg) return;
        bool show = mm::on(mm::F::Overlay);
        f->ovRoot->setVisible(show);
        if (!show) return;

        std::string text;
        auto append = [&](std::string const& part) {
            if (!text.empty()) text += "  •  ";
            text += part;
        };

        if (mm::on(mm::F::OvPercent)) append(fmt::format("{:.1f}%", this->getCurrentPercent()));
        if (mm::on(mm::F::ShowFPS))   append(fmt::format("{} FPS", f->stableFps));
        if (mm::on(mm::F::OvTps))     append(fmt::format("{} TPS", mm::on(mm::F::TpsBypass) ? mm::state().customTps : 240));
        if (mm::on(mm::F::OvCPS))     append(fmt::format("{} CPS", g_clicks.size()));
        if (mm::on(mm::F::OvAttempts)) append(fmt::format("Att {}", m_attempts));
        if (mm::on(mm::F::OvStatus)) {
            if (mm::safeActive()) append("SAFE");
            else if (mm::cheating()) append("UNSAFE");
        }
        if (text.empty()) text = "Nightmare Client";

        auto const cs = mm::colors();
        auto const sm = mm::styleMetrics();
        f->ovLabel->setString(text.c_str());
        float sc = mm::state().ovScale;
        f->ovLabel->setScale(sc);
        f->ovLabel->setOpacity(static_cast<GLubyte>(255.f * mm::state().ovOpacity));
        f->ovLabel->setColor(cs.onSurface);

        bool const showPill = mm::on(mm::F::OvBg);
        float const dotSpace = showPill ? 12.f * sc : 0.f;
        float const padX = 9.f * sc;
        float const tw = f->ovLabel->getContentSize().width * sc;
        float const th = 20.f * sc;
        float const pillW = tw + padX * 2.f + dotSpace;

        // Компенсируем Stretch Screen для Overlay HUD, чтобы текст оставался ровным и внутри экрана
        float const sx = mm::activeStretchX();
        float const sy = mm::activeStretchY();
        float const invSx = 1.f / sx;
        float const invSy = 1.f / sy;
        f->ovRoot->setScaleX(invSx);
        f->ovRoot->setScaleY(invSy);

        auto ws = CCDirector::get()->getWinSize();
        float const visMinX = std::max(0.f, ws.width * 0.5f * (1.f - invSx));
        float const visMaxX = std::min(ws.width, ws.width * 0.5f * (1.f + invSx));
        float const visMinY = std::max(0.f, ws.height * 0.5f * (1.f - invSy));
        float const visMaxY = std::min(ws.height, ws.height * 0.5f * (1.f + invSy));

        int corner = mm::state().ovCorner;
        float rx = (corner == 1 || corner == 3) ? (visMaxX - (pillW + 8.f) * invSx) : (visMinX + 8.f * invSx);
        float ry = (corner == 2 || corner == 3) ? (visMinY + 10.f * invSy) : (visMaxY - (th + 10.f) * invSy);

        f->ovRoot->setPosition({rx, ry});
        f->ovLabel->setPosition({padX + dotSpace, th * 0.5f});

        f->ovBg->clear();
        if (showPill) {
            float a = std::clamp(0.92f * mm::state().ovOpacity, 0.20f, 0.98f);
            float pillRad = th * sm.pillActiveRad;
            drawBtnRoundRect(f->ovBg, ccp(0.f, 0.f), CCSize(pillW, th), pillRad,
                             PM(cs.surfaceContainerHigh, a), sm.borderW, PM(cs.outlineVariant, a));
            ccColor3B dotCol = mm::safeActive() ? cs.safe : (mm::cheating() ? cs.error : cs.primary);
            drawBtnCircle(f->ovBg, ccp(padX + 3.5f * sc, th * 0.5f), 2.8f * sc, PM(dotCol, a), 16);
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (mm::on(mm::F::Noclip)) return;
        PlayLayer::destroyPlayer(player, object);
    }

    void levelComplete() {
        if (mm::safeActive()) {
            bool wasTest = m_isTestMode;
            m_isTestMode = true;
            PlayLayer::levelComplete();
            m_isTestMode = wasTest;
            return;
        }
        PlayLayer::levelComplete();
    }

    void onQuit() {
        mm::applySpeed(false);
        mm::tainted() = false;
        if (auto b = FloatingNightmareButton::get()) b->setPausedState(false);
        PlayLayer::onQuit();
    }
};

class $modify(MMPlayerObject, PlayerObject) {
    bool pushButton(PlayerButton btn) {
        g_clicks.push_back(std::chrono::steady_clock::now());
        if (mm::on(mm::F::Jump) && btn == PlayerButton::Jump) {
            m_isOnGround = true;
        }
        return PlayerObject::pushButton(btn);
    }
    void playDeathEffect() {
        if (mm::on(mm::F::NoDeath)) return;
        PlayerObject::playDeathEffect();
    }
};

class $modify(MMGJGameLevel, GJGameLevel) {
    void savePercentage(int percent, bool isPracticeMode, int clicks, int attempts, bool isChkValid) {
        if (mm::safeActive()) return;
        GJGameLevel::savePercentage(percent, isPracticeMode, clicks, attempts, isChkValid);
    }
};

class $modify(MMGameManager, GameManager) {
    bool isIconUnlocked(int id, IconType type) {
        if (mm::on(mm::F::UnlockAll)) return true;
        return GameManager::isIconUnlocked(id, type);
    }
    bool isColorUnlocked(int id, UnlockType type) {
        if (mm::on(mm::F::UnlockAll)) return true;
        return GameManager::isColorUnlocked(id, type);
    }
};
