#include "ModMenuPopup.hpp"
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/GameManager.hpp>
#include <Geode/binding/SimplePlayer.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <thread>

namespace {

constexpr float PI = 3.14159265f;
constexpr float WIN_W = 480.f;
constexpr float WIN_H = 305.f;
constexpr float TOP_BAR_H = 42.f;
constexpr float DOCK_Y = 25.f;
constexpr float DOCK_H = 34.f;
constexpr float DOCK_W = 436.f;

constexpr char const* TAB_TITLES[5] = {"Player", "Level", "Visuals", "Themes", "Client"};
constexpr char const* TAB_ICON_FRAMES[5] = {
    "GJ_playBtn2_001.png",
    "GJ_practiceBtn_001.png",
    "GJ_infoIcon_001.png",
    "GJ_paintBtn_001.png",
    "GJ_optionsBtn_001.png"
};

ccColor4F P(ccColor3B c, float a) {
    return { (c.r / 255.f) * a, (c.g / 255.f) * a, (c.b / 255.f) * a, a };
}

float tabX(int idx) {
    return 66.f + static_cast<float>(idx) * 87.f;
}

bool wallpaperVisibleNow() {
    return mm::on(mm::F::CustomWallpaper) && !mm::state().customBgPath.empty();
}

float cardSurfaceAlpha() {
    return wallpaperVisibleNow() ? 0.91f : 1.0f;
}

void drawAsymRoundRect(CCDrawNode* n, CCPoint o, CCSize s,
                       float rTL, float rTR, float rBR, float rBL,
                       ccColor4F fill, float bw = 0.f, ccColor4F bc = {0.f, 0.f, 0.f, 0.f}) {
    if (s.width < 1.f || s.height < 1.f) return;
    float const maxR = std::min(s.width, s.height) * 0.5f - 0.1f;
    rTL = std::clamp(rTL, 0.f, maxR);
    rTR = std::clamp(rTR, 0.f, maxR);
    rBR = std::clamp(rBR, 0.f, maxR);
    rBL = std::clamp(rBL, 0.f, maxR);

    std::vector<CCPoint> pts;
    pts.reserve(48);
    auto pushUnique = [&](float x, float y) {
        CCPoint p = ccp(x, y);
        if (!pts.empty() && std::abs(pts.back().x - p.x) < 0.04f && std::abs(pts.back().y - p.y) < 0.04f) return;
        pts.push_back(p);
    };

    constexpr int SEG = 8;
    auto addCorner = [&](float cx, float cy, float r, float startAngle, float fx, float fy) {
        if (r < 0.4f) {
            pushUnique(fx, fy);
            return;
        }
        for (int i = 0; i <= SEG; i++) {
            float a = startAngle + (PI * 0.5f) * (static_cast<float>(i) / SEG);
            pushUnique(cx + r * std::cos(a), cy + r * std::sin(a));
        }
    };

    // Counter-clockwise starting at top-right
    addCorner(o.x + s.width - rTR, o.y + s.height - rTR, rTR, 0.f,        o.x + s.width, o.y + s.height);
    addCorner(o.x + rTL,           o.y + s.height - rTL, rTL, PI * 0.5f,  o.x,           o.y + s.height);
    addCorner(o.x + rBL,           o.y + rBL,            rBL, PI,         o.x,           o.y);
    addCorner(o.x + s.width - rBR, o.y + rBR,            rBR, PI * 1.5f,  o.x + s.width, o.y);

    while (pts.size() > 3 && std::abs(pts.front().x - pts.back().x) < 0.04f && std::abs(pts.front().y - pts.back().y) < 0.04f) {
        pts.pop_back();
    }
    if (pts.size() >= 3) {
        n->drawPolygon(pts.data(), static_cast<unsigned int>(pts.size()), fill, bw, bc);
    }
}

void drawRoundRect(CCDrawNode* n, CCPoint o, CCSize s, float r, ccColor4F fill,
                   float bw = 0.f, ccColor4F bc = {0.f, 0.f, 0.f, 0.f}) {
    drawAsymRoundRect(n, o, s, r, r, r, r, fill, bw, bc);
}

void drawSmoothCircle(CCDrawNode* n, CCPoint c, float r, ccColor4F col, int segs = 28) {
    if (r < 0.25f) return;
    std::vector<CCPoint> pts(segs);
    for (int i = 0; i < segs; i++) {
        float a = 2.f * PI * static_cast<float>(i) / static_cast<float>(segs);
        pts[i] = ccp(c.x + r * std::cos(a), c.y + r * std::sin(a));
    }
    n->drawPolygon(pts.data(), segs, col, 0.f, {0.f, 0.f, 0.f, 0.f});
}

void drawCheckmark(CCDrawNode* n, CCPoint c, float scale, float strokeR, ccColor4F col) {
    CCPoint p0 = ccp(c.x - 2.6f * scale, c.y + 0.1f * scale);
    CCPoint p1 = ccp(c.x - 0.6f * scale, c.y - 2.0f * scale);
    CCPoint p2 = ccp(c.x + 2.8f * scale, c.y + 2.0f * scale);
    n->drawSegment(p0, p1, strokeR, col);
    n->drawSegment(p1, p2, strokeR, col);
}

// Волнистая линия в стиле Material 3 Expressive LinearWavyProgressIndicator
void drawWavyLine(CCDrawNode* n, float xStart, float xEnd, float cy,
                  float amplitude, float wavelength, float phase,
                  float halfThickness, ccColor4F col) {
    float const len = xEnd - xStart;
    if (len < 1.5f) return;

    int const steps = std::clamp(static_cast<int>(len / 2.2f), 4, 140);
    float const omega = (2.f * PI) / std::max(8.f, wavelength);

    auto sampleY = [&](float x) -> float {
        float const distFromEnd = xEnd - x;
        float const distFromStart = x - xStart;
        float const edgeK = std::clamp(std::min(distFromEnd, distFromStart) / 6.f, 0.f, 1.f);
        return cy + amplitude * edgeK * std::sin(x * omega - phase);
    };

    CCPoint prev = ccp(xStart, sampleY(xStart));
    for (int i = 1; i <= steps; i++) {
        float const t = static_cast<float>(i) / static_cast<float>(steps);
        float const x = xStart + len * t;
        CCPoint cur = ccp(x, sampleY(x));
        n->drawSegment(prev, cur, halfThickness, col);
        prev = cur;
    }
}

} // namespace

ModMenuPopup* ModMenuPopup::create() {
    auto ret = new ModMenuPopup();
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

void ModMenuPopup::updateWallpaperClipMask() {
    if (!m_wallpaperStencil) return;
    m_wallpaperStencil->clear();
    float const menuRad = std::clamp(mm::state().menuRadius, 10.f, 28.f);
    drawRoundRect(m_wallpaperStencil, ccp(1.f, 1.f), CCSize(WIN_W - 2.f, WIN_H - 2.f),
                  std::max(2.f, menuRad - 1.f), {1.f, 1.f, 1.f, 1.f});
}

void ModMenuPopup::fitWallpaperSprite(CCTexture2D* tex) {
    if (!m_wallpaperSprite || !tex) return;
    m_wallpaperSprite->setTexture(tex);
    CCSize ts = tex->getContentSize();
    m_wallpaperSprite->setTextureRect(CCRect(0.f, 0.f, ts.width, ts.height));
    m_wallpaperSprite->setPosition({WIN_W * 0.5f, WIN_H * 0.5f});

    float scaleX = WIN_W / std::max(1.f, ts.width);
    float scaleY = WIN_H / std::max(1.f, ts.height);
    m_wallpaperSprite->setScale(std::max(scaleX, scaleY));
}

void ModMenuPopup::cancelGifJob() {
    if (m_gifJob) m_gifJob->cancel.store(true, std::memory_order_relaxed);
    m_gifJob.reset();
    m_gifUploadIdx = 0;
}

void ModMenuPopup::startGifDecode(std::string const& path, int quality) {
    auto job = std::make_shared<GifJob>();
    m_gifJob = job;
    m_gifUploadIdx = 0;

    int const maxW = (quality == 0) ? 360 : (quality == 1 ? 640 : 1080);
    size_t const budget = (quality == 0 ? 32u : (quality == 1 ? 64u : 96u)) * 1024u * 1024u;

    std::thread([job, path, maxW, budget]() {
        std::vector<uint8_t> data;
        {
            std::ifstream file(path, std::ios::binary | std::ios::ate);
            if (file) {
                auto fsize = file.tellg();
                if (fsize >= 14 && fsize <= 45 * 1024 * 1024) {
                    data.resize(static_cast<size_t>(fsize));
                    file.seekg(0, std::ios::beg);
                    if (!file.read(reinterpret_cast<char*>(data.data()), fsize)) data.clear();
                }
            }
        }
        if (!data.empty()) {
            job->ok = gif::decode(data, maxW, budget, job->result, &job->cancel);
        }
        job->done.store(true, std::memory_order_release);
    }).detach();
}

void ModMenuPopup::pollGifJob() {
    if (!m_gifJob || !m_gifJob->done.load(std::memory_order_acquire)) return;

    if (!m_gifJob->ok) {
        m_gifJob.reset();
        return;
    }

    auto& r = m_gifJob->result;
    int uploaded = 0;
    while (m_gifUploadIdx < r.frames.size() && uploaded < 6) {
        auto& fr = r.frames[m_gifUploadIdx];
        auto tex = new CCTexture2D();
        if (tex->initWithData(fr.rgba.data(), kCCTexture2DPixelFormat_RGBA8888, r.width, r.height,
                              CCSize(static_cast<float>(r.width), static_cast<float>(r.height)))) {
            m_gifFrames.push_back(tex);
            m_gifDelays.push_back(fr.delay);
            if (m_gifFrames.size() == 1) this->fitWallpaperSprite(m_gifFrames[0]);
        }
        tex->release();
        std::vector<uint8_t>().swap(fr.rgba);
        ++m_gifUploadIdx;
        ++uploaded;
    }

    if (m_gifUploadIdx >= r.frames.size()) m_gifJob.reset();
}

void ModMenuPopup::reloadCustomWallpaper() {
    this->cancelGifJob();
    m_gifFrames.clear();
    m_gifDelays.clear();
    m_gifCurFrame = 0;
    m_gifTimer = 0.f;

    std::string const& path = mm::state().customBgPath;
    m_loadedBgPath = path;
    m_loadedGifQuality = mm::state().gifQuality;

    if (path.empty()) {
        if (m_wallpaperClip) m_wallpaperClip->setVisible(false);
        return;
    }

    bool isGif = false;
    {
        std::ifstream f(path, std::ios::binary);
        if (!f.good()) {
            if (m_wallpaperClip) m_wallpaperClip->setVisible(false);
            return;
        }
        char magic[3] = {0, 0, 0};
        f.read(magic, 3);
        isGif = f.gcount() == 3 && magic[0] == 'G' && magic[1] == 'I' && magic[2] == 'F';
    }

    if (isGif) {
        this->startGifDecode(path, m_loadedGifQuality);
        return;
    }

    CCTextureCache::sharedTextureCache()->removeTextureForKey(path.c_str());
    if (auto tex = CCTextureCache::sharedTextureCache()->addImage(path.c_str(), false)) {
        m_gifFrames.push_back(tex);
        m_gifDelays.push_back(1.0f);
        if (m_wallpaperSprite) {
            this->fitWallpaperSprite(tex);
        }
    }
}

void ModMenuPopup::updateCustomWallpaper(float dt) {
    if (!m_wallpaperClip || !m_wallpaperSprite) return;

    this->pollGifJob();

    bool wpOn = wallpaperVisibleNow();
    if (!wpOn) {
        m_wallpaperClip->setVisible(false);
        return;
    }

    if (m_loadedBgPath != mm::state().customBgPath || m_loadedGifQuality != mm::state().gifQuality) {
        this->reloadCustomWallpaper();
    }

    if (m_gifFrames.empty()) {
        m_wallpaperClip->setVisible(false);
        return;
    }

    m_wallpaperClip->setVisible(true);
    m_wallpaperSprite->setOpacity(static_cast<GLubyte>(255.f * std::clamp(mm::state().gifOpacity, 0.15f, 1.f)));

    if (m_gifFrames.size() > 1) {
        float realDt = std::clamp(dt / mm::timeScale(), 0.002f, 0.05f);
        m_gifTimer += realDt;
        float curDelay = m_gifDelays[m_gifCurFrame];
        if (m_gifTimer >= curDelay) {
            m_gifTimer -= curDelay;
            m_gifCurFrame = (m_gifCurFrame + 1) % m_gifFrames.size();
            this->fitWallpaperSprite(m_gifFrames[m_gifCurFrame]);
        }
    }
}

bool ModMenuPopup::init() {
    if (!Popup::init(WIN_W, WIN_H)) return false;

    mm::state().menuOpen = true;

    m_bgSprite->setVisible(false);
    if (m_title) m_title->setVisible(false);
    if (m_closeBtn) {
        m_closeBtn->setVisible(false);
        m_closeBtn->setEnabled(false);
    }

    // Чистый M3 модальный scrim без размытия и RenderTexture (мгновенный старт на iPhone 7+)
    this->setOpacity(0);
    auto ws = CCDirector::get()->getWinSize();
    m_scrimNode = CCDrawNode::create();
    drawRoundRect(m_scrimNode, ccp(0.f, 0.f), ws, 0.f, P({8, 8, 12}, 0.56f));
    this->addChild(m_scrimNode, -20);

    // Адаптивный масштаб окна под любой экран (480x305 с аккуратными полями)
    m_baseScale = std::min(1.0f, std::min((ws.width - 20.f) / WIN_W, (ws.height - 14.f) / WIN_H));

    m_buttonMenu->setContentSize(m_size);
    m_buttonMenu->setAnchorPoint({0.f, 0.f});
    m_buttonMenu->setPosition({0.f, 0.f});

    m_mainLayer->setAnchorPoint({0.5f, 0.5f});
    m_mainLayer->ignoreAnchorPointForPosition(false);

    // Пружинный вход окна (Spatial Spring)
    m_popupScale.snap(0.90f);
    m_popupScale.target = 1.0f;
    m_popupOffsetY.snap(-10.f);
    m_popupOffsetY.target = 0.f;
    m_mainLayer->setScale(m_baseScale * m_popupScale.value);
    m_mainLayer->setPosition({ws.width * 0.5f, ws.height * 0.5f + m_popupOffsetY.value});

    m_bgNode = CCDrawNode::create();
    m_mainLayer->addChild(m_bgNode, -10);

    // Слой обоев / GIF с тональным скримом для читаемости
    m_wallpaperStencil = CCDrawNode::create();
    m_wallpaperClip = CCClippingNode::create(m_wallpaperStencil);
    m_wallpaperClip->setAlphaThreshold(0.05f);
    m_wallpaperClip->setPosition({0.f, 0.f});
    m_wallpaperClip->setVisible(false);

    m_wallpaperSprite = CCSprite::create();
    m_wallpaperSprite->setPosition({WIN_W * 0.5f, WIN_H * 0.5f});
    m_wallpaperClip->addChild(m_wallpaperSprite, 1);

    m_wallpaperScrim = CCDrawNode::create();
    m_wallpaperClip->addChild(m_wallpaperScrim, 2);

    m_mainLayer->addChild(m_wallpaperClip, -8);
    this->updateWallpaperClipMask();
    this->reloadCustomWallpaper();

    m_particleNode = CCDrawNode::create();
    m_mainLayer->addChild(m_particleNode, -5);

    // ---------------- Top App Bar (M3 Expressive with Subtitle) ----------------
    m_topBarDraw = CCDrawNode::create();
    m_mainLayer->addChild(m_topBarDraw, 2);

    m_logoLbl = CCLabelBMFont::create("L", "bigFont.fnt");
    m_logoLbl->setScale(0.42f);
    m_logoLbl->setPosition({29.f, WIN_H - 21.f});
    m_mainLayer->addChild(m_logoLbl, 5);

    m_brandLbl = CCLabelBMFont::create("LOON CLIENT", "chatFont.fnt");
    m_brandLbl->setScale(0.76f);
    m_brandLbl->setAnchorPoint({0.f, 0.5f});
    m_brandLbl->setPosition({48.f, WIN_H - 16.5f});
    m_mainLayer->addChild(m_brandLbl, 5);

    m_subtitleLbl = CCLabelBMFont::create("Player  •  M3 Expressive", "chatFont.fnt");
    m_subtitleLbl->setScale(0.54f);
    m_subtitleLbl->setAnchorPoint({0.f, 0.5f});
    m_subtitleLbl->setPosition({48.f, WIN_H - 28.5f});
    m_mainLayer->addChild(m_subtitleLbl, 5);

    // Тональный чип профиля игрока (открывает About)
    {
        auto gm = GameManager::get();
        std::string playerName = (gm && !gm->m_playerName.empty()) ? std::string(gm->m_playerName) : "Player";
        if (playerName.size() > 14) playerName = playerName.substr(0, 13) + "...";
        int cubeFrame = gm ? gm->getPlayerFrame() : 1;

        auto pNode = CCNode::create();
        pNode->setContentSize({124.f, 26.f});

        m_playerChipDraw = CCDrawNode::create();
        pNode->addChild(m_playerChipDraw, 1);

        auto playerIcon = SimplePlayer::create(cubeFrame);
        if (playerIcon && gm) {
            playerIcon->setColor(gm->colorForIdx(gm->getPlayerColor()));
            playerIcon->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
            if (gm->getPlayerGlow()) {
                playerIcon->setGlowOutline(gm->colorForIdx(gm->getPlayerGlowColor()));
            }
            playerIcon->setScale(0.48f);
            playerIcon->setPosition({15.f, 13.f});
            pNode->addChild(playerIcon, 2);
        }

        m_playerNameLbl = CCLabelBMFont::create(playerName.c_str(), "chatFont.fnt");
        m_playerNameLbl->setScale(0.62f);
        m_playerNameLbl->setAnchorPoint({0.f, 0.5f});
        m_playerNameLbl->setPosition({29.f, 13.f});
        pNode->addChild(m_playerNameLbl, 2);

        auto qBtn = CCMenuItemSpriteExtra::create(pNode, this, menu_selector(ModMenuPopup::onModInfo));
        qBtn->m_scaleMultiplier = 1.04f;
        qBtn->setPosition({242.f, WIN_H - 21.f});
        m_buttonMenu->addChild(qBtn, 15);
    }

    // Статус-бейдж SAFE / UNSAFE (обновляется на лету)
    m_safePillDraw = CCDrawNode::create();
    m_mainLayer->addChild(m_safePillDraw, 4);

    m_safePillLbl = CCLabelBMFont::create("SAFE", "chatFont.fnt");
    m_safePillLbl->setScale(0.60f);
    m_safePillLbl->setAnchorPoint({0.5f, 0.5f});
    m_safePillLbl->setPosition({378.f, WIN_H - 21.f});
    m_mainLayer->addChild(m_safePillLbl, 5);

    // Круглая M3 IconButton закрытия
    {
        auto cNode = CCNode::create();
        cNode->setContentSize({28.f, 28.f});
        m_closeBtnDraw = CCDrawNode::create();
        cNode->addChild(m_closeBtnDraw, 1);

        auto cBtn = CCMenuItemSpriteExtra::create(cNode, this, menu_selector(ModMenuPopup::onClosePopup));
        cBtn->m_scaleMultiplier = 1.06f;
        cBtn->setPosition({WIN_W - 24.f, WIN_H - 21.f});
        m_buttonMenu->addChild(cBtn, 15);
    }

    // ---------------- Floating Navigation Dock (M3 Expressive Pill Bar) ----------------
    m_dockBgNode = CCDrawNode::create();
    m_mainLayer->addChild(m_dockBgNode, 3);

    m_dockX.snap(tabX(0));
    m_dockStretch.snap(0.f);
    m_contentSlideY.snap(0.f);
    m_subSheetY.snap(0.f);

    m_tabSlider = CCDrawNode::create();
    m_tabSlider->setPosition({m_dockX.value, DOCK_Y});
    m_mainLayer->addChild(m_tabSlider, 4);

    auto bottomMenu = CCMenu::create();
    bottomMenu->setPosition({0.f, 0.f});
    for (int i = 0; i < TAB_COUNT; i++) {
        m_tabIconScale[i].snap(i == 0 ? 1.08f : 1.0f);

        auto bNode = CCNode::create();
        bNode->setContentSize({82.f, 30.f});

        auto icon = CCSprite::createWithSpriteFrameName(TAB_ICON_FRAMES[i]);
        if (!icon) icon = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png");
        if (icon) {
            float maxDim = std::max(icon->getContentSize().width, icon->getContentSize().height);
            icon->setScale(14.f / std::max(1.f, maxDim));
            icon->setPosition({17.f, 15.f});
            bNode->addChild(icon, 2);
            m_tabIcons[i] = icon;
        }

        auto bLbl = CCLabelBMFont::create(TAB_TITLES[i], "chatFont.fnt");
        bLbl->setScale(0.66f);
        bLbl->setAnchorPoint({0.f, 0.5f});
        bLbl->setPosition({30.f, 15.f});
        bNode->addChild(bLbl, 2);
        m_tabLabels[i] = bLbl;

        auto btn = CCMenuItemSpriteExtra::create(bNode, this, menu_selector(ModMenuPopup::onTab));
        btn->m_scaleMultiplier = 1.04f;
        btn->setTag(i);
        btn->setPosition({tabX(i), DOCK_Y});
        bottomMenu->addChild(btn);
    }
    m_mainLayer->addChild(bottomMenu, 12);

    m_contentHost = CCNode::create();
    m_contentHost->setContentSize(m_size);
    m_mainLayer->addChild(m_contentHost, 6);

    m_subPopupHost = CCNode::create();
    m_subPopupHost->setContentSize(m_size);
    m_mainLayer->addChild(m_subPopupHost, 50);

    this->initParticles();
    this->redrawFrame();
    this->redrawTopBar();
    this->redrawTabSlider();
    this->rebuildContent(false);
    this->scheduleUpdate();
    return true;
}

void ModMenuPopup::onExit() {
    mm::state().menuOpen = false;
    mm::saveAll();
    this->cancelGifJob();
    m_gifFrames.clear();
    Popup::onExit();
}

void ModMenuPopup::initParticles() {
    m_particles.clear();
    m_particles.resize(22);
    for (int i = 0; i < 22; i++) {
        m_particles[i] = {
            ccp(std::rand() % static_cast<int>(WIN_W), std::rand() % static_cast<int>(WIN_H)),
            ccp(((std::rand() % 100) / 100.f - 0.5f) * 14.f, -15.f - (std::rand() % 18)),
            2.1f + (std::rand() % 22) / 10.f,
            static_cast<float>(std::rand() % 360),
            ((std::rand() % 100) / 100.f - 0.5f) * 2.5f,
            0.35f + (std::rand() % 40) / 100.f
        };
    }
}

void ModMenuPopup::update(float dt) {
    float const realDt = std::clamp(dt / mm::timeScale(), 0.001f, 0.05f);
    auto const ms = mm::motion();

    // 1. Пружина входа окна
    bool const winMoved = m_popupScale.step(realDt, ms.spatialStiffness, ms.spatialDamping)
                        | m_popupOffsetY.step(realDt, ms.spatialStiffness, ms.spatialDamping);
    if (winMoved || std::abs(m_mainLayer->getScale() - m_baseScale * m_popupScale.value) > 0.0005f) {
        auto ws = CCDirector::get()->getWinSize();
        m_mainLayer->setScale(std::max(0.2f, m_baseScale * m_popupScale.value));
        m_mainLayer->setPosition({ws.width * 0.5f, ws.height * 0.5f + m_popupOffsetY.value});
    }

    // 2. Пружина перехода контента вкладки и суб-шита
    if (m_contentSlideY.step(realDt, ms.spatialStiffness, ms.spatialDamping)) {
        if (m_contentHost) m_contentHost->setPosition({0.f, m_contentSlideY.value});
    }
    if (m_subSheetY.step(realDt, ms.spatialStiffness, ms.spatialDamping)) {
        if (m_subPopupHost) m_subPopupHost->setPosition({0.f, m_subSheetY.value});
    }

    // 3. Пружина плавающей капсулы навигационного дока (с морфингом растяжения в полёте)
    bool const dockMoving = m_dockX.step(realDt, ms.spatialStiffness, ms.spatialDamping);
    float const speedStretch = std::clamp(std::abs(m_dockX.velocity) / 950.f, 0.f, 0.22f);
    m_dockStretch.target = speedStretch;
    bool const stretchMoving = m_dockStretch.step(realDt, ms.fastSpatialStiffness, ms.fastSpatialDamping);
    if (dockMoving || stretchMoving) {
        m_tabSlider->setPosition({m_dockX.value, DOCK_Y});
        this->redrawTabSlider();
    }

    for (int i = 0; i < TAB_COUNT; i++) {
        if (m_tabIconScale[i].step(realDt, ms.fastSpatialStiffness, ms.fastSpatialDamping) && m_tabIcons[i]) {
            float maxDim = std::max(m_tabIcons[i]->getContentSize().width, m_tabIcons[i]->getContentSize().height);
            float baseIconSc = 14.f / std::max(1.f, maxDim);
            m_tabIcons[i]->setScale(baseIconSc * m_tabIconScale[i].value);
        }
    }

    // 4. Живые пружинные M3-переключатели
    for (auto& sw : m_switches) {
        bool const pStep = sw.posSpring.step(realDt, ms.fastSpatialStiffness, ms.fastSpatialDamping);
        bool const cStep = sw.colorSpring.step(realDt, ms.effectsStiffness, ms.effectsDamping);
        bool const sStep = sw.squishSpring.step(realDt, ms.fastSpatialStiffness, ms.fastSpatialDamping);
        if (sw.squishSpring.target > 0.5f && sw.squishSpring.value > 0.72f) {
            sw.squishSpring.target = 0.f;
        }
        if (pStep || cStep || sStep) {
            this->redrawSwitchWidget(sw);
        }
    }

    // 5. Анимированные волнистые M3 Expressive слайдеры (LinearWavyProgressIndicator)
    if (!m_sliders.empty()) {
        float const waveSpeed = (m_touchMode == TouchMode::Slider) ? 6.2f : 3.2f;
        m_wavePhase += realDt * waveSpeed;
        if (m_wavePhase > 2.f * PI * 100.f) m_wavePhase -= 2.f * PI * 100.f;

        for (size_t i = 0; i < m_sliders.size(); i++) {
            auto& sl = m_sliders[i];
            sl.activeSpring.target = (m_touchMode == TouchMode::Slider && m_activeSliderIdx == static_cast<int>(i)) ? 1.f : 0.f;
            sl.activeSpring.step(realDt, ms.fastSpatialStiffness, ms.fastSpatialDamping);
            this->refreshSliderVisual(sl);
        }
    }

    // 6. Обои / GIF
    this->updateCustomWallpaper(dt);

    // 7. Декоративные частицы (если включены)
    m_particleNode->clear();
    int const pType = mm::state().particleType;
    if (pType <= 0) return;

    for (auto& p : m_particles) {
        p.pos.x += p.vel.x * realDt;
        p.pos.y += p.vel.y * realDt;
        p.angle += p.spin * realDt;

        if (p.pos.y < 14.f) {
            p.pos.y = WIN_H - 14.f;
            p.pos.x = 14.f + (std::rand() % static_cast<int>(WIN_W - 28.f));
        }
        if (p.pos.x < 14.f) p.pos.x = WIN_W - 16.f;
        if (p.pos.x > WIN_W - 14.f) p.pos.x = 16.f;

        if (pType == 1) {
            drawSmoothCircle(m_particleNode, p.pos, p.size * 0.85f, P({245, 248, 255}, p.alpha), 18);
        } else if (pType == 2) {
            ccColor3B leafCol = (static_cast<int>(p.size * 10) % 2 == 0) ? ccColor3B{240, 145, 70} : ccColor3B{225, 95, 65};
            float c = std::cos(p.angle), s = std::sin(p.angle);
            float rx = p.size * 1.25f, ry = p.size * 0.65f;
            CCPoint pts[4] = {
                ccp(p.pos.x + c * rx, p.pos.y + s * rx),
                ccp(p.pos.x - s * ry, p.pos.y + c * ry),
                ccp(p.pos.x - c * rx, p.pos.y - s * rx),
                ccp(p.pos.x + s * ry, p.pos.y - c * ry)
            };
            m_particleNode->drawPolygon(pts, 4, P(leafCol, p.alpha), 0.f, {0, 0, 0, 0});
        } else if (pType == 3) {
            ccColor3B sakCol = {255, 176, 212};
            float c = std::cos(p.angle), s = std::sin(p.angle);
            float rx = p.size * 1.15f, ry = p.size * 0.60f;
            CCPoint pts[4] = {
                ccp(p.pos.x + c * rx, p.pos.y + s * rx),
                ccp(p.pos.x - s * ry, p.pos.y + c * ry),
                ccp(p.pos.x - c * rx, p.pos.y - s * rx),
                ccp(p.pos.x + s * ry, p.pos.y - c * ry)
            };
            m_particleNode->drawPolygon(pts, 4, P(sakCol, p.alpha), 0.f, {0, 0, 0, 0});
        }
    }
}

void ModMenuPopup::redrawFrame() {
    m_bgNode->clear();
    auto const cs = mm::colors();
    float const menuRad = std::clamp(mm::state().menuRadius, 10.f, 28.f);

    // Плотная матовая тональная поверхность Material 3 Expressive (без стекла, блюра и глоу)
    drawRoundRect(m_bgNode, ccp(0.f, 0.f), CCSize(WIN_W, WIN_H), menuRad,
                  P(cs.surface, 1.0f), 1.0f, P(cs.outlineVariant, 0.90f));

    if (m_wallpaperScrim) {
        m_wallpaperScrim->clear();
        drawRoundRect(m_wallpaperScrim, ccp(0.f, 0.f), CCSize(WIN_W, WIN_H), 0.f, P(cs.surface, 0.42f));
    }

    // Плавающий нижний навигационный док (капсула M3 Expressive)
    if (m_dockBgNode) {
        m_dockBgNode->clear();
        float const dockX0 = (WIN_W - DOCK_W) * 0.5f;
        float const dockY0 = DOCK_Y - DOCK_H * 0.5f;
        drawRoundRect(m_dockBgNode, ccp(dockX0, dockY0), CCSize(DOCK_W, DOCK_H), DOCK_H * 0.5f,
                      P(cs.surfaceContainerHigh, cardSurfaceAlpha()), 0.9f, P(cs.outlineVariant, 0.85f));
    }

    this->updateWallpaperClipMask();
}

void ModMenuPopup::redrawTopBar() {
    auto const cs = mm::colors();
    if (m_topBarDraw) {
        m_topBarDraw->clear();
        m_topBarDraw->drawSegment(ccp(16.f, WIN_H - TOP_BAR_H), ccp(WIN_W - 16.f, WIN_H - TOP_BAR_H),
                                  0.55f, P(cs.outlineVariant, 0.65f));
        drawRoundRect(m_topBarDraw, ccp(16.f, WIN_H - 34.f), CCSize(26.f, 26.f), 9.f,
                      P(cs.primaryContainer, 1.0f), 0.9f, P(cs.primary, 0.45f));
    }

    if (m_logoLbl) m_logoLbl->setColor(cs.onPrimaryContainer);
    if (m_brandLbl) m_brandLbl->setColor(cs.onSurface);
    if (m_subtitleLbl) {
        std::string sub = fmt::format("{}  •  M3 Expressive", TAB_TITLES[std::clamp(m_currentTab, 0, TAB_COUNT - 1)]);
        m_subtitleLbl->setString(sub.c_str());
        m_subtitleLbl->setColor(cs.onSurfaceVariant);
    }

    if (m_playerChipDraw) {
        m_playerChipDraw->clear();
        drawRoundRect(m_playerChipDraw, ccp(0.f, 0.f), CCSize(124.f, 26.f), 13.f,
                      P(cs.surfaceContainerHigh, cardSurfaceAlpha()), 0.85f, P(cs.outlineVariant, 0.75f));
    }
    if (m_playerNameLbl) m_playerNameLbl->setColor(cs.onSurface);

    if (m_closeBtnDraw) {
        m_closeBtnDraw->clear();
        drawRoundRect(m_closeBtnDraw, ccp(1.f, 1.f), CCSize(26.f, 26.f), 13.f,
                      P(cs.surfaceContainerHigh, cardSurfaceAlpha()), 0.85f, P(cs.outlineVariant, 0.75f));
        m_closeBtnDraw->drawSegment(ccp(10.f, 10.f), ccp(18.f, 18.f), 1.0f, P(cs.onSurface, 1.f));
        m_closeBtnDraw->drawSegment(ccp(10.f, 18.f), ccp(18.f, 10.f), 1.0f, P(cs.onSurface, 1.f));
    }

    this->redrawSafePill();
}

void ModMenuPopup::redrawSafePill() {
    auto const cs = mm::colors();
    bool const safe = mm::safeActive();
    bool const cheat = mm::cheating();

    ccColor3B bgCol  = safe ? cs.safeContainer   : (cheat ? cs.errorContainer   : cs.surfaceContainerHigh);
    ccColor3B dotCol = safe ? cs.safe            : (cheat ? cs.error            : cs.primary);
    ccColor3B txtCol = safe ? cs.onSafeContainer : (cheat ? cs.onErrorContainer : cs.onSurfaceVariant);
    char const* txt  = safe ? "SAFE ON"          : (cheat ? "UNSAFE"            : "SAFE");

    float const pillW = 72.f;
    float const pillH = 22.f;
    float const px = 342.f;
    float const py = WIN_H - 32.f;

    if (m_safePillDraw) {
        m_safePillDraw->clear();
        drawRoundRect(m_safePillDraw, ccp(px, py), CCSize(pillW, pillH), pillH * 0.5f,
                      P(bgCol, 1.0f), 0.85f, P(dotCol, 0.55f));
        drawSmoothCircle(m_safePillDraw, ccp(px + 11.f, py + pillH * 0.5f), 3.0f, P(dotCol, 1.f), 18);
    }
    if (m_safePillLbl) {
        m_safePillLbl->setString(txt);
        m_safePillLbl->setColor(txtCol);
        m_safePillLbl->setPosition({px + 42.f, py + pillH * 0.5f});
    }
}

void ModMenuPopup::redrawTabSlider() {
    if (!m_tabSlider) return;
    m_tabSlider->clear();
    auto const cs = mm::colors();

    float const stretch = std::clamp(m_dockStretch.value, 0.f, 0.25f);
    float const w = 80.f * (1.0f + stretch * 0.55f);
    float const h = 26.f * (1.0f - stretch * 0.14f);
    float const r = h * 0.5f;
    CCPoint o = ccp(-w * 0.5f, -h * 0.5f);

    drawRoundRect(m_tabSlider, o, CCSize(w, h), r, P(cs.primaryContainer, 1.0f), 0.9f, P(cs.primary, 0.48f));

    for (int i = 0; i < TAB_COUNT; i++) {
        bool const act = (i == m_currentTab);
        if (m_tabLabels[i]) {
            m_tabLabels[i]->setColor(act ? cs.onPrimaryContainer : cs.onSurfaceVariant);
        }
        if (m_tabIcons[i]) {
            m_tabIcons[i]->setOpacity(act ? 255 : 175);
        }
    }
}

void ModMenuPopup::redrawLButtonPreview() {
    if (!m_previewBtnRoot || !m_previewBtnBg || !m_previewBtnLbl) return;
    m_previewBtnBg->clear();

    float const a = std::clamp(mm::state().btnOpacity, 0.20f, 1.0f);
    float const rad = std::clamp(mm::state().btnRadius, 0.f, 18.f);
    auto const cs = mm::colors();

    drawRoundRect(m_previewBtnBg, ccp(2.f, 0.5f), CCSize(36.f, 36.f), rad, P({0, 0, 0}, 0.28f * a));
    drawRoundRect(m_previewBtnBg, ccp(2.f, 2.f), CCSize(36.f, 36.f), rad,
                  P(cs.primaryContainer, a), 1.15f, P(cs.primary, 0.72f * a));
    m_previewBtnLbl->setColor(cs.onPrimaryContainer);
    m_previewBtnLbl->setOpacity(static_cast<GLubyte>(255.f * a));
    m_previewBtnRoot->setScale(std::clamp(mm::state().btnScale * 0.85f, 0.48f, 1.18f));
}

void ModMenuPopup::drawSectionBox(CCNode* parent, float x, float yTop, float w, float totalH, char const* sectionTitle) {
    auto const cs = mm::colors();
    float const yBot = yTop - totalH;
    float const boxRad = std::clamp(mm::state().menuRadius * 0.65f, 10.f, 18.f);

    auto d = CCDrawNode::create();
    drawRoundRect(d, ccp(x, yBot), CCSize(w, totalH), boxRad,
                  P(cs.surfaceContainer, cardSurfaceAlpha()), 0.85f, P(cs.outlineVariant, 0.55f));

    if (sectionTitle && sectionTitle[0] != '\0') {
        drawRoundRect(d, ccp(x + 11.f, yTop - 16.5f), CCSize(3.2f, 10.f), 1.6f, P(cs.primary, 0.95f));
        d->drawSegment(ccp(x + 10.f, yTop - 23.f), ccp(x + w - 10.f, yTop - 23.f),
                       0.5f, P(cs.outlineVariant, 0.50f));
    }
    parent->addChild(d, 1);

    if (sectionTitle && sectionTitle[0] != '\0') {
        auto lbl = CCLabelBMFont::create(sectionTitle, "chatFont.fnt");
        lbl->setScale(0.68f);
        lbl->setAnchorPoint({0.f, 0.5f});
        lbl->setPosition({x + 19.f, yTop - 11.5f});
        lbl->setColor(cs.primary);
        parent->addChild(lbl, 2);
    }
}

void ModMenuPopup::redrawSwitchWidget(SwitchWidget& sw) {
    if (!sw.drawNode) return;
    sw.drawNode->clear();

    auto const cs = mm::colors();
    float const p = std::clamp(sw.posSpring.value, -0.15f, 1.15f);
    float const c = std::clamp(sw.colorSpring.value, 0.f, 1.f);
    float const sq = std::clamp(sw.squishSpring.value, 0.f, 1.f);

    float const tx = 5.f;
    float const ty = 3.5f;
    float const tw = 34.f;
    float const th = 19.f;
    float const cy = ty + th * 0.5f;

    ccColor3B const onTrack = sw.isRisky ? cs.error   : cs.primary;
    ccColor3B const onThumb = sw.isRisky ? cs.onError : cs.onPrimary;
    ccColor3B const trackCol = mm::mixColor(cs.surfaceContainerHighest, onTrack, c);
    ccColor3B const borderCol = mm::mixColor(cs.outline, onTrack, c);
    float const borderW = 1.25f * (1.0f - c * 0.65f);

    drawRoundRect(sw.drawNode, ccp(tx, ty), CCSize(tw, th), th * 0.5f, P(trackCol, 1.0f), borderW, P(borderCol, 1.0f));

    float const thumbR = 5.0f + 2.2f * c;
    float const extraW = 3.0f * sq;
    float const minCx = tx + 9.5f;
    float const maxCx = tx + tw - 9.5f;
    float const cx = minCx + (maxCx - minCx) * std::clamp(p, -0.08f, 1.08f);

    ccColor3B const thumbCol = mm::mixColor(cs.outline, onThumb, c);
    drawRoundRect(sw.drawNode, ccp(cx - thumbR - extraW * 0.5f, cy - thumbR),
                  CCSize(thumbR * 2.f + extraW, thumbR * 2.f), thumbR, P(thumbCol, 1.0f));

    if (c > 0.35f) {
        float const chkA = std::clamp((c - 0.35f) / 0.65f, 0.f, 1.f);
        drawCheckmark(sw.drawNode, ccp(cx, cy), 1.05f, 0.85f, P(onTrack, chkA));
    }

    if (sw.titleLabel) {
        if (sw.isRisky) {
            sw.titleLabel->setColor(mm::mixColor(cs.error, cs.onErrorContainer, c * 0.65f));
        } else {
            sw.titleLabel->setColor(mm::mixColor(cs.onSurfaceVariant, cs.onSurface, 0.35f + 0.65f * c));
        }
    }
}

void ModMenuPopup::addModuleRow(float x, float yRowTop, float w, float rowH, mm::F flag, SubPage subPage, bool drawBottomLine) {
    float const cy = yRowTop - rowH * 0.5f;
    bool const enabled = mm::on(flag);
    bool const risky = mm::isRisky(flag);
    auto const cs = mm::colors();

    if (drawBottomLine) {
        auto line = CCDrawNode::create();
        line->drawSegment(ccp(x + 10.f, yRowTop - rowH), ccp(x + w - 10.f, yRowTop - rowH),
                          0.5f, P(cs.outlineVariant, 0.42f));
        m_contentHost->addChild(line, 2);
    }

    if (risky) {
        auto dot = CCDrawNode::create();
        drawSmoothCircle(dot, ccp(x + 12.f, cy), 2.3f, P(cs.error, 0.90f), 14);
        m_contentHost->addChild(dot, 3);
    }

    auto tLbl = CCLabelBMFont::create(mm::title(flag), "chatFont.fnt");
    tLbl->setScale(0.68f);
    tLbl->setAnchorPoint({0.f, 0.5f});
    tLbl->setPosition({x + (risky ? 19.f : 11.f), cy});
    m_contentHost->addChild(tLbl, 3);

    auto swNode = CCNode::create();
    swNode->setContentSize({44.f, 26.f});
    auto swDraw = CCDrawNode::create();
    swNode->addChild(swDraw, 1);

    auto swBtn = CCMenuItemSpriteExtra::create(swNode, this, menu_selector(ModMenuPopup::onToggle));
    swBtn->m_scaleMultiplier = 1.04f;
    swBtn->setTag(static_cast<int>(flag));
    swBtn->setPosition({x + w - 26.f, cy});
    m_mainCardsMenu->addChild(swBtn);

    SwitchWidget sw{};
    sw.flag = flag;
    sw.isRisky = risky;
    sw.drawNode = swDraw;
    sw.titleLabel = tLbl;
    sw.posSpring.snap(enabled ? 1.f : 0.f);
    sw.colorSpring.snap(enabled ? 1.f : 0.f);
    sw.squishSpring.snap(0.f);
    this->redrawSwitchWidget(sw);
    m_switches.push_back(sw);

    if (subPage != SubPage::None) {
        auto dotsNode = CCNode::create();
        dotsNode->setContentSize({26.f, 20.f});
        auto dotsDraw = CCDrawNode::create();
        drawRoundRect(dotsDraw, ccp(1.f, 1.f), CCSize(24.f, 18.f), 9.f,
                      P(cs.surfaceContainerHighest, 1.0f), 0.7f, P(cs.outlineVariant, 0.65f));
        for (int i = 0; i < 3; i++) {
            drawSmoothCircle(dotsDraw, ccp(8.f + i * 5.f, 10.f), 1.3f, P(cs.onSurfaceVariant, 1.f), 14);
        }
        dotsNode->addChild(dotsDraw);

        auto dotsBtn = CCMenuItemSpriteExtra::create(dotsNode, this, menu_selector(ModMenuPopup::onOpenSubPage));
        dotsBtn->m_scaleMultiplier = 1.08f;
        dotsBtn->setTag(static_cast<int>(subPage));
        dotsBtn->setPosition({x + w - 62.f, cy});
        m_mainCardsMenu->addChild(dotsBtn);
    }
}

void ModMenuPopup::addSegmentedRow(CCNode* host, CCMenu* menu, float x, float yCenter, float totalW, float h,
                                   std::vector<std::string> const& labels, int selectedIdx,
                                   SEL_MenuHandler handler, bool highlightRisky, int normalIdx) {
    int const count = static_cast<int>(labels.size());
    if (count <= 0) return;

    auto const cs = mm::colors();
    float const gap = 2.5f;
    float const segW = (totalW - gap * static_cast<float>(count - 1)) / static_cast<float>(count);
    float const outerR = h * 0.48f;
    float const innerR = 4.0f;

    for (int i = 0; i < count; i++) {
        bool const sel = (i == selectedIdx);
        bool const isRiskySel = sel && highlightRisky && (normalIdx >= 0 && i != normalIdx);

        float const rTL = sel ? outerR : (i == 0 ? outerR : innerR);
        float const rBL = sel ? outerR : (i == 0 ? outerR : innerR);
        float const rTR = sel ? outerR : (i == count - 1 ? outerR : innerR);
        float const rBR = sel ? outerR : (i == count - 1 ? outerR : innerR);

        ccColor3B const fillCol = sel
            ? (isRiskySel ? cs.errorContainer : cs.primaryContainer)
            : cs.surfaceContainerHigh;
        ccColor3B const borderCol = sel
            ? (isRiskySel ? cs.error : cs.primary)
            : cs.outlineVariant;
        ccColor3B const txtCol = sel
            ? (isRiskySel ? cs.onErrorContainer : cs.onPrimaryContainer)
            : cs.onSurfaceVariant;

        auto node = CCNode::create();
        node->setContentSize({segW, h});
        auto d = CCDrawNode::create();
        drawAsymRoundRect(d, ccp(0.f, 0.f), CCSize(segW, h), rTL, rTR, rBR, rBL,
                          P(fillCol, 1.0f), sel ? 1.05f : 0.75f, P(borderCol, sel ? 0.85f : 0.65f));
        node->addChild(d, 1);

        auto lbl = CCLabelBMFont::create(labels[i].c_str(), "chatFont.fnt");
        lbl->setScale(count >= 6 ? 0.62f : 0.64f);
        lbl->setPosition({segW * 0.5f, h * 0.5f});
        lbl->setColor(txtCol);
        node->addChild(lbl, 2);

        auto btn = CCMenuItemSpriteExtra::create(node, this, handler);
        btn->m_scaleMultiplier = 1.03f;
        btn->setTag(i);
        btn->setPosition({x + static_cast<float>(i) * (segW + gap) + segW * 0.5f, yCenter});
        menu->addChild(btn);
    }
    (void)host;
}

void ModMenuPopup::addSliderControl(CCNode* host, float x, float y, float w, char const* title, char const* suffix,
                                    float minV, float maxV, bool isInt,
                                    std::function<float()> getter, std::function<void(float)> setter) {
    auto const cs = mm::colors();
    auto d = CCDrawNode::create();
    host->addChild(d, 3);

    auto tLbl = CCLabelBMFont::create(title, "chatFont.fnt");
    tLbl->setScale(0.62f);
    tLbl->setAnchorPoint({0.f, 0.5f});
    tLbl->setPosition({x, y + 11.f});
    tLbl->setColor(cs.onSurface);
    host->addChild(tLbl, 4);

    auto pillDraw = CCDrawNode::create();
    host->addChild(pillDraw, 3);

    auto vLbl = CCLabelBMFont::create("", "chatFont.fnt");
    vLbl->setScale(0.58f);
    vLbl->setAnchorPoint({1.f, 0.5f});
    vLbl->setPosition({x + w - 5.f, y + 11.f});
    vLbl->setColor(cs.onPrimaryContainer);
    host->addChild(vLbl, 5);

    SliderTrack tr{};
    tr.rect = CCRect(x, y - 8.f, w, 16.f);
    tr.minVal = minV;
    tr.maxVal = maxV;
    tr.getter = std::move(getter);
    tr.setter = std::move(setter);
    tr.drawNode = d;
    tr.valPillDraw = pillDraw;
    tr.valLabel = vLbl;
    tr.title = title;
    tr.suffix = suffix;
    tr.isInt = isInt;
    tr.activeSpring.snap(0.f);
    tr.dirty = true;

    this->refreshSliderVisual(tr);
    m_sliders.push_back(std::move(tr));
}

void ModMenuPopup::refreshSliderVisual(SliderTrack& sl) {
    if (!sl.drawNode || !sl.valLabel) return;
    sl.drawNode->clear();

    auto const cs = mm::colors();
    float const val = std::clamp(sl.getter(), sl.minVal, sl.maxVal);
    float const t = (val - sl.minVal) / std::max(0.0001f, sl.maxVal - sl.minVal);
    float const x = sl.rect.origin.x;
    float const cy = sl.rect.origin.y + 8.f;
    float const w = sl.rect.size.width;
    float const kx = x + w * t;
    float const act = std::clamp(sl.activeSpring.value, 0.f, 1.2f);

    float const gap = 4.6f + 0.8f * act;

    float const waveEnd = kx - gap;
    if (waveEnd - x > 2.5f) {
        float const amp = 1.65f + 0.80f * act;
        float const halfThick = 2.05f + 0.35f * act;
        drawWavyLine(sl.drawNode, x + 2.f, waveEnd, cy, amp, 18.f, m_wavePhase, halfThick, P(cs.primary, 1.0f));
    }

    float const rightStart = kx + gap;
    float const rightEnd = x + w;
    if (rightEnd - rightStart > 3.0f) {
        drawRoundRect(sl.drawNode, ccp(rightStart, cy - 2.3f), CCSize(rightEnd - rightStart, 4.6f), 2.3f,
                      P(cs.surfaceContainerHighest, 1.0f));
        if (rightEnd - rightStart > 8.f) {
            drawSmoothCircle(sl.drawNode, ccp(rightEnd - 3.0f, cy), 1.6f, P(cs.primary, 0.85f), 12);
        }
    }

    float const handleW = std::max(2.8f, 3.8f - 0.6f * act);
    float const handleH = 15.0f + 3.2f * act;
    drawRoundRect(sl.drawNode, ccp(kx - handleW * 0.5f, cy - handleH * 0.5f),
                  CCSize(handleW, handleH), handleW * 0.5f, P(cs.primary, 1.0f));

    if (sl.dirty || std::abs(val - sl.lastVal) > 0.05f) {
        sl.dirty = false;
        sl.lastVal = val;
        std::string txt = fmt::format("{:.0f}{}", val, sl.suffix);
        sl.valLabel->setString(txt.c_str());
        sl.valLabel->setColor(cs.onPrimaryContainer);

        if (sl.valPillDraw) {
            sl.valPillDraw->clear();
            float const txtW = sl.valLabel->getContentSize().width * sl.valLabel->getScale();
            float const pillW = std::max(26.f, txtW + 10.f);
            float const pillH = 13.f;
            float const pillX = x + w - pillW;
            float const pillY = cy + 11.f - pillH * 0.5f;
            drawRoundRect(sl.valPillDraw, ccp(pillX, pillY), CCSize(pillW, pillH), pillH * 0.5f,
                          P(cs.primaryContainer, 1.0f));
        }
    }
}

void ModMenuPopup::buildVisualPalette(CCNode* host, float x, float y) {
    m_hasPalette = true;
    float const svW = 266.f;
    float const svH = 104.f;
    float const hueH = 16.f;

    m_svRect = CCRect(x, y + 24.f, svW, svH);
    m_hueRect = CCRect(x, y, svW, hueH);

    int const sl = mm::state().editSlot;
    auto baseHueCol = mm::hsv(mm::state().customH[sl], 1.f, 1.f);

    m_svBase = CCLayerColor::create(ccc4(baseHueCol.r, baseHueCol.g, baseHueCol.b, 255), svW, svH);
    m_svBase->setPosition(m_svRect.origin);
    host->addChild(m_svBase, 2);

    auto satGrad = CCLayerGradient::create(ccc4(255, 255, 255, 255), ccc4(255, 255, 255, 0), ccp(1.f, 0.f));
    satGrad->setContentSize({svW, svH});
    satGrad->setPosition(m_svRect.origin);
    host->addChild(satGrad, 3);

    auto valGrad = CCLayerGradient::create(ccc4(0, 0, 0, 0), ccc4(0, 0, 0, 245), ccp(0.f, -1.f));
    valGrad->setContentSize({svW, svH});
    valGrad->setPosition(m_svRect.origin);
    host->addChild(valGrad, 4);

    float const segW = svW / 6.f;
    for (int i = 0; i < 6; i++) {
        auto c1 = mm::hsv(i / 6.f, 1.f, 1.f);
        auto c2 = mm::hsv((i + 1) / 6.f, 1.f, 1.f);
        auto g = CCLayerGradient::create(ccc4(c1.r, c1.g, c1.b, 255), ccc4(c2.r, c2.g, c2.b, 255), ccp(1.f, 0.f));
        g->setContentSize({segW + 0.5f, hueH});
        g->setPosition({x + i * segW, y});
        host->addChild(g, 3);
    }

    auto frame = CCDrawNode::create();
    auto const cs = mm::colors();
    drawRoundRect(frame, ccp(m_svRect.origin.x - 1.f, m_svRect.origin.y - 1.f),
                  CCSize(svW + 2.f, svH + 2.f), 2.f, {0, 0, 0, 0}, 1.0f, P(cs.outlineVariant, 0.9f));
    drawRoundRect(frame, ccp(m_hueRect.origin.x - 1.f, m_hueRect.origin.y - 1.f),
                  CCSize(svW + 2.f, hueH + 2.f), 2.f, {0, 0, 0, 0}, 1.0f, P(cs.outlineVariant, 0.9f));
    host->addChild(frame, 5);

    m_svCursor = CCDrawNode::create();
    host->addChild(m_svCursor, 6);
    m_hueCursor = CCDrawNode::create();
    host->addChild(m_hueCursor, 6);

    this->refreshPaletteVisual();
}

void ModMenuPopup::refreshPaletteVisual() {
    if (!m_hasPalette || !m_svBase || !m_svCursor || !m_hueCursor) return;
    int const sl = mm::state().editSlot;
    float const h = mm::state().customH[sl];
    float const s = mm::state().customS[sl];
    float const v = mm::state().customV[sl];

    auto const pureHue = mm::hsv(h, 1.f, 1.f);
    auto const picked = mm::hsv(h, s, v);
    m_svBase->setColor(pureHue);

    m_svCursor->clear();
    CCPoint svPt = ccp(m_svRect.origin.x + s * m_svRect.size.width,
                       m_svRect.origin.y + v * m_svRect.size.height);
    drawSmoothCircle(m_svCursor, svPt, 6.2f, P({255, 255, 255}, 1.f), 24);
    drawSmoothCircle(m_svCursor, svPt, 4.4f, P(picked, 1.f), 24);

    m_hueCursor->clear();
    CCPoint hPt = ccp(m_hueRect.origin.x + h * m_hueRect.size.width,
                      m_hueRect.origin.y + m_hueRect.size.height * 0.5f);
    drawSmoothCircle(m_hueCursor, hPt, 6.8f, P({255, 255, 255}, 1.f), 24);
    drawSmoothCircle(m_hueCursor, hPt, 4.8f, P(pureHue, 1.f), 24);

    if (m_palettePreviewDraw && m_palettePreviewLbl) {
        auto const cs = mm::colors();
        m_palettePreviewDraw->clear();
        drawRoundRect(m_palettePreviewDraw, ccp(312.f, 58.f), CCSize(134.f, 34.f), 11.f,
                      P(cs.surfaceContainer, 1.0f), 0.9f, P(cs.outlineVariant, 0.85f));
        drawRoundRect(m_palettePreviewDraw, ccp(319.f, 64.f), CCSize(120.f, 22.f), 11.f,
                      P(cs.primary, 1.0f));
        m_palettePreviewLbl->setColor(cs.onPrimary);
    }
}

void ModMenuPopup::animatePress(CCNode* target) {
    if (!target) return;
    int const scheme = mm::state().motionScheme;
    float const dip = (scheme == 0) ? 0.90f : (scheme == 1 ? 0.93f : 0.96f);
    target->stopAllActions();
    target->setScale(1.f);
    if (scheme == 2) {
        target->runAction(CCSequence::create(
            CCScaleTo::create(0.04f, dip),
            CCEaseExponentialOut::create(CCScaleTo::create(0.09f, 1.0f)),
            nullptr
        ));
    } else {
        target->runAction(CCSequence::create(
            CCEaseSineOut::create(CCScaleTo::create(0.045f, dip)),
            CCEaseBackOut::create(CCScaleTo::create(0.13f, 1.0f)),
            nullptr
        ));
    }
}

void ModMenuPopup::rebuildContent(bool animateTransition) {
    m_contentHost->removeAllChildren();
    m_sliders.clear();
    m_switches.clear();
    m_hasPalette = false;
    m_previewBtnRoot = nullptr;
    m_previewBtnBg = nullptr;
    m_previewBtnLbl = nullptr;
    m_palettePreviewDraw = nullptr;
    m_palettePreviewLbl = nullptr;

    this->redrawFrame();
    this->redrawTopBar();
    this->redrawTabSlider();

    m_mainCardsMenu = CCMenu::create();
    m_mainCardsMenu->setPosition({0.f, 0.f});
    m_contentHost->addChild(m_mainCardsMenu, 10);

    auto const cs = mm::colors();

    float const col0X = 14.f;
    float const col1X = 244.f;
    float const boxW  = 222.f;
    float const fullW = WIN_W - 28.f;
    float const topY  = WIN_H - TOP_BAR_H - 6.f; // 257.f

    if (m_currentTab == 0) {
        // ==================== PLAYER ====================
        float const rowH = 31.f;
        float const topBoxH = 24.f + 2.f * rowH + 6.f; // 92.f

        this->drawSectionBox(m_contentHost, col0X, topY, boxW, topBoxH, "Movement");
        this->addModuleRow(col0X, topY - 24.f,        boxW, rowH, mm::F::Noclip, SubPage::None, true);
        this->addModuleRow(col0X, topY - 24.f - rowH, boxW, rowH, mm::F::Jump,   SubPage::None, false);

        this->drawSectionBox(m_contentHost, col1X, topY, boxW, topBoxH, "Protection");
        this->addModuleRow(col1X, topY - 24.f,        boxW, rowH, mm::F::Safe,     SubPage::None, true);
        this->addModuleRow(col1X, topY - 24.f - rowH, boxW, rowH, mm::F::AutoSafe, SubPage::None, false);

        float const spTop = topY - topBoxH - 10.f; // 155.f
        float const spH = 100.f;
        this->drawSectionBox(m_contentHost, col0X, spTop, fullW, spH, "Speedhack Multiplier");

        bool const spdCustom = (mm::state().speedIdx != 3);
        std::string spdStatus = fmt::format("x{} {}", mm::SPEEDS[mm::state().speedIdx], spdCustom ? "(Active)" : "(Normal)");
        auto spdLbl = CCLabelBMFont::create(spdStatus.c_str(), "chatFont.fnt");
        spdLbl->setScale(0.60f);
        spdLbl->setAnchorPoint({1.f, 0.5f});
        spdLbl->setPosition({col0X + fullW - 12.f, spTop - 11.5f});
        spdLbl->setColor(spdCustom ? cs.error : cs.onSurfaceVariant);
        m_contentHost->addChild(spdLbl, 4);

        std::vector<std::string> speedLabels;
        speedLabels.reserve(mm::SPEEDS.size());
        for (float v : mm::SPEEDS) speedLabels.push_back(fmt::format("x{}", v));

        this->addSegmentedRow(m_contentHost, m_mainCardsMenu,
                              col0X + 10.f, spTop - 50.f, fullW - 20.f, 30.f,
                              speedLabels, mm::state().speedIdx,
                              menu_selector(ModMenuPopup::onSpeedPill), true, 3);

        auto hintLbl = CCLabelBMFont::create("Applies only inside levels  •  Auto-resets to x1 on exit", "chatFont.fnt");
        hintLbl->setScale(0.56f);
        hintLbl->setColor(cs.onSurfaceVariant);
        hintLbl->setPosition({WIN_W * 0.5f, spTop - 82.f});
        m_contentHost->addChild(hintLbl, 4);
    }
    else if (m_currentTab == 1) {
        // ==================== LEVEL ====================
        float const rowH = 33.f;
        float const topBoxH = 24.f + 3.f * rowH + 8.f; // 131.f

        this->drawSectionBox(m_contentHost, col0X, topY, boxW, topBoxH, "Level & Physics");
        this->addModuleRow(col0X, topY - 24.f,            boxW, rowH, mm::F::TpsBypass, SubPage::None, true);
        this->addModuleRow(col0X, topY - 24.f - rowH,     boxW, rowH, mm::F::Hitboxes,  SubPage::None, true);
        this->addModuleRow(col0X, topY - 24.f - rowH * 2, boxW, rowH, mm::F::NoDeath,   SubPage::None, false);

        this->drawSectionBox(m_contentHost, col1X, topY, boxW, topBoxH, "Custom Physics TPS");

        auto infoLbl = CCLabelBMFont::create("Physics ticks per second (60 – 2400)", "chatFont.fnt");
        infoLbl->setScale(0.58f);
        infoLbl->setColor(cs.onSurfaceVariant);
        infoLbl->setPosition({col1X + boxW * 0.5f, topY - 37.f});
        m_contentHost->addChild(infoLbl, 4);

        auto input = geode::TextInput::create(168.f, "e.g. 240", "chatFont.fnt");
        input->setCommonFilter(geode::CommonFilter::Uint);
        input->setMaxCharCount(4);
        input->setString(fmt::format("{}", mm::state().customTps));
        input->setPosition({col1X + boxW * 0.5f, topY - 68.f});
        input->setCallback([](std::string const& str) {
            if (str.empty()) return;
            if (auto res = geode::utils::numFromString<int>(str)) {
                mm::state().customTps = std::clamp(res.unwrap(), 60, 2400);
                mm::saveAll();
            }
        });
        m_contentHost->addChild(input, 15);

        constexpr int PRESETS[4] = {60, 120, 240, 360};
        int selPreset = -1;
        for (int i = 0; i < 4; i++) {
            if (mm::state().customTps == PRESETS[i]) selPreset = i;
        }
        this->addSegmentedRow(m_contentHost, m_mainCardsMenu,
                              col1X + 10.f, topY - 106.f, boxW - 20.f, 24.f,
                              {"60", "120", "240", "360"}, selPreset,
                              menu_selector(ModMenuPopup::onTpsPreset));

        float const botTop = topY - topBoxH - 10.f; // 116.f
        float const botH = 62.f;
        this->drawSectionBox(m_contentHost, col0X, botTop, fullW, botH, "Physics & Safety Status");

        std::string stLine = fmt::format(
            "Target TPS: {}   •   Bypass: {}   •   Protection: {}",
            mm::state().customTps,
            mm::on(mm::F::TpsBypass) ? "ON" : "OFF",
            mm::safeActive() ? "Safe Active" : "Standard"
        );
        auto stLbl = CCLabelBMFont::create(stLine.c_str(), "chatFont.fnt");
        stLbl->setScale(0.62f);
        stLbl->setColor(cs.onSurface);
        stLbl->setPosition({WIN_W * 0.5f, botTop - 42.f});
        m_contentHost->addChild(stLbl, 4);
    }
    else if (m_currentTab == 2) {
        // ==================== VISUALS ====================
        float const rowH = 31.f;
        float const leftH  = 24.f + 4.f * rowH + 6.f; // 154.f
        float const rightH = 24.f + 5.f * rowH + 6.f; // 185.f

        this->drawSectionBox(m_contentHost, col0X, topY, boxW, leftH, "Interface");
        this->addModuleRow(col0X, topY - 24.f,            boxW, rowH, mm::F::Overlay,      SubPage::Overlay, true);
        this->addModuleRow(col0X, topY - 24.f - rowH,     boxW, rowH, mm::F::ShowFPS,      SubPage::None,    true);
        this->addModuleRow(col0X, topY - 24.f - rowH * 2, boxW, rowH, mm::F::HideAttempts, SubPage::None,    true);
        this->addModuleRow(col0X, topY - 24.f - rowH * 3, boxW, rowH, mm::F::UnlockAll,    SubPage::None,    false);

        {
            float const btnY = topY - leftH - 25.f;
            auto oNode = CCNode::create();
            oNode->setContentSize({boxW, 30.f});
            auto oDraw = CCDrawNode::create();
            drawRoundRect(oDraw, ccp(0.f, 0.f), CCSize(boxW, 30.f), 15.f,
                          P(cs.primaryContainer, 1.0f), 0.9f, P(cs.primary, 0.55f));
            oNode->addChild(oDraw, 1);

            auto oLbl = CCLabelBMFont::create("Customize Overlay HUD...", "chatFont.fnt");
            oLbl->setScale(0.64f);
            oLbl->setColor(cs.onPrimaryContainer);
            oLbl->setPosition({boxW * 0.5f, 15.f});
            oNode->addChild(oLbl, 2);

            auto oBtn = CCMenuItemSpriteExtra::create(oNode, this, menu_selector(ModMenuPopup::onOpenSubPage));
            oBtn->m_scaleMultiplier = 1.03f;
            oBtn->setTag(static_cast<int>(SubPage::Overlay));
            oBtn->setPosition({col0X + boxW * 0.5f, btnY});
            m_mainCardsMenu->addChild(oBtn);
        }

        this->drawSectionBox(m_contentHost, col1X, topY, boxW, rightH, "World & FX");
        this->addModuleRow(col1X, topY - 24.f,            boxW, rowH, mm::F::NoShake,     SubPage::None, true);
        this->addModuleRow(col1X, topY - 24.f - rowH,     boxW, rowH, mm::F::NoMirror,    SubPage::None, true);
        this->addModuleRow(col1X, topY - 24.f - rowH * 2, boxW, rowH, mm::F::HidePlayer,  SubPage::None, true);
        this->addModuleRow(col1X, topY - 24.f - rowH * 3, boxW, rowH, mm::F::RainbowIcon, SubPage::None, true);
        this->addModuleRow(col1X, topY - 24.f - rowH * 4, boxW, rowH, mm::F::RainbowBG,   SubPage::None, false);
    }
    else if (m_currentTab == 3) {
        // ==================== THEMES (Чистый M3 Expressive без стекла/блюра/глоу) ====================
        float const topBoxH = 60.f;

        this->drawSectionBox(m_contentHost, col0X, topY, boxW, topBoxH, "Background Media");
        this->addModuleRow(col0X, topY - 24.f, boxW, 32.f, mm::F::CustomWallpaper, SubPage::Wallpaper, false);

        this->drawSectionBox(m_contentHost, col1X, topY, boxW, topBoxH, "Window Shape");
        this->addSliderControl(m_contentHost, col1X + 12.f, topY - 46.f, boxW - 24.f,
                               "Corner Radius", " px", 10.f, 28.f, true,
                               [] { return mm::state().menuRadius; },
                               [this](float v) {
                                   mm::state().menuRadius = v;
                                   this->redrawFrame();
                               });

        float const palTop = topY - topBoxH - 8.f; // 189.f
        float const palH = 138.f;
        this->drawSectionBox(m_contentHost, col0X, palTop, fullW, palH, "Material 3 Expressive Themes");

        {
            auto eNode = CCNode::create();
            eNode->setContentSize({96.f, 18.f});
            auto eDraw = CCDrawNode::create();
            drawRoundRect(eDraw, ccp(0.f, 0.f), CCSize(96.f, 18.f), 9.f,
                          P(cs.primaryContainer, 1.0f), 0.8f, P(cs.primary, 0.6f));
            eNode->addChild(eDraw, 1);

            auto eLbl = CCLabelBMFont::create("Custom Palette", "chatFont.fnt");
            eLbl->setScale(0.54f);
            eLbl->setColor(cs.onPrimaryContainer);
            eLbl->setPosition({48.f, 9.f});
            eNode->addChild(eLbl, 2);

            auto eBtn = CCMenuItemSpriteExtra::create(eNode, this, menu_selector(ModMenuPopup::onOpenSubPage));
            eBtn->m_scaleMultiplier = 1.04f;
            eBtn->setTag(static_cast<int>(SubPage::Palette));
            eBtn->setPosition({col0X + fullW - 58.f, palTop - 11.5f});
            m_mainCardsMenu->addChild(eBtn);
        }

        float const cardW = 212.f;
        float const cardH = 24.f;
        float const gapY = 4.f;
        float const startY = palTop - 30.f - cardH;

        for (int i = 0; i < 8; i++) {
            int const col = i % 2;
            int const row = i / 2;
            float const cx = (col == 0) ? (col0X + 10.f) : (col0X + 10.f + cardW + 8.f);
            float const cy = startY - static_cast<float>(row) * (cardH + gapY);

            bool const sel = (mm::state().themeIdx == i);
            auto node = CCNode::create();
            node->setContentSize({cardW, cardH});
            auto d = CCDrawNode::create();

            ccColor3B const swSurf = (i == 7) ? mm::hsv(mm::state().customH[1], mm::state().customS[1], std::clamp(mm::state().customV[1], 0.03f, 0.92f))
                                              : mm::THEMES[i].surface;
            ccColor3B const swCard = (i == 7) ? mm::hsv(mm::state().customH[2], mm::state().customS[2], std::clamp(mm::state().customV[2], 0.06f, 0.96f))
                                              : mm::THEMES[i].card;
            ccColor3B const swPrim = (i == 7) ? mm::hsv(mm::state().customH[0], mm::state().customS[0], std::clamp(mm::state().customV[0], 0.35f, 1.0f))
                                              : mm::THEMES[i].primary;

            float const r = sel ? (cardH * 0.5f) : 8.f;
            drawRoundRect(d, ccp(0.f, 0.f), CCSize(cardW, cardH), r,
                          P(sel ? cs.primaryContainer : cs.surfaceContainerHigh, 1.0f),
                          sel ? 1.1f : 0.75f, P(sel ? cs.primary : cs.outlineVariant, sel ? 0.95f : 0.65f));

            drawSmoothCircle(d, ccp(cardW - 38.f, cardH * 0.5f), 5.5f, P(swSurf, 1.f), 18);
            drawSmoothCircle(d, ccp(cardW - 26.f, cardH * 0.5f), 5.5f, P(swCard, 1.f), 18);
            drawSmoothCircle(d, ccp(cardW - 14.f, cardH * 0.5f), 6.2f, P(swPrim, 1.f), 20);

            if (sel) {
                drawCheckmark(d, ccp(13.f, cardH * 0.5f), 1.05f, 0.9f, P(cs.onPrimaryContainer, 1.f));
            }
            node->addChild(d, 1);

            auto lbl = CCLabelBMFont::create(mm::THEMES[i].name, "chatFont.fnt");
            lbl->setScale(0.62f);
            lbl->setAnchorPoint({0.f, 0.5f});
            lbl->setPosition({sel ? 23.f : 11.f, cardH * 0.5f});
            lbl->setColor(sel ? cs.onPrimaryContainer : cs.onSurface);
            node->addChild(lbl, 2);

            auto btn = CCMenuItemSpriteExtra::create(node, this, menu_selector(ModMenuPopup::onThemeSelect));
            btn->m_scaleMultiplier = 1.03f;
            btn->setTag(i);
            btn->setPosition({cx + cardW * 0.5f, cy + cardH * 0.5f});
            m_mainCardsMenu->addChild(btn);
        }
    }
    else if (m_currentTab == 4) {
        // ==================== CLIENT ====================
        float const visH = 88.f;
        this->drawSectionBox(m_contentHost, col0X, topY, boxW, visH, "Floating L-Button");
        this->addModuleRow(col0X, topY - 24.f,        boxW, 30.f, mm::F::BtnHideInGame,  SubPage::None, true);
        this->addModuleRow(col0X, topY - 24.f - 30.f, boxW, 30.f, mm::F::BtnShowInPause, SubPage::None, false);

        float const motTop = topY - visH - 7.f;
        float const motH = 54.f;
        this->drawSectionBox(m_contentHost, col0X, motTop, boxW, motH, "M3 Motion Scheme");
        this->addSegmentedRow(m_contentHost, m_mainCardsMenu,
                              col0X + 8.f, motTop - 38.f, boxW - 16.f, 23.f,
                              {"Expressive", "Balanced", "Standard"}, mm::state().motionScheme,
                              menu_selector(ModMenuPopup::onMotionSchemeSelect));

        float const partTop = motTop - motH - 7.f;
        float const partH = 52.f;
        this->drawSectionBox(m_contentHost, col0X, partTop, boxW, partH, "Menu Particles");
        this->addSegmentedRow(m_contentHost, m_mainCardsMenu,
                              col0X + 8.f, partTop - 37.f, boxW - 16.f, 22.f,
                              {"Off", "Snow", "Leaves", "Sakura"}, mm::state().particleType,
                              menu_selector(ModMenuPopup::onParticleSelect));

        float const slBoxH = 126.f;
        this->drawSectionBox(m_contentHost, col1X, topY, boxW, slBoxH, "FAB Button Style");
        this->addSliderControl(m_contentHost, col1X + 12.f, topY - 45.f, boxW - 24.f,
                               "Button Size", "%", 55.f, 150.f, true,
                               [] { return mm::state().btnScale * 100.f; },
                               [this](float v) {
                                   mm::state().btnScale = v / 100.f;
                                   this->redrawLButtonPreview();
                               });

        this->addSliderControl(m_contentHost, col1X + 12.f, topY - 77.f, boxW - 24.f,
                               "Opacity", "%", 20.f, 100.f, true,
                               [] { return mm::state().btnOpacity * 100.f; },
                               [this](float v) {
                                   mm::state().btnOpacity = v / 100.f;
                                   this->redrawLButtonPreview();
                               });

        this->addSliderControl(m_contentHost, col1X + 12.f, topY - 109.f, boxW - 24.f,
                               "Corner Radius", " px", 0.f, 18.f, true,
                               [] { return mm::state().btnRadius; },
                               [this](float v) {
                                   mm::state().btnRadius = v;
                                   this->redrawLButtonPreview();
                               });

        float const prevTop = topY - slBoxH - 7.f;
        float const prevH = 75.f;
        this->drawSectionBox(m_contentHost, col1X, prevTop, boxW, prevH, "Live FAB Preview");

        auto grid = CCDrawNode::create();
        for (int gx = 0; gx < 7; gx++) {
            for (int gy = 0; gy < 2; gy++) {
                drawSmoothCircle(grid, ccp(col1X + 36.f + gx * 25.f, prevTop - 37.f - gy * 24.f),
                                 1.1f, P(cs.outlineVariant, 0.55f), 8);
            }
        }
        m_contentHost->addChild(grid, 2);

        m_previewBtnRoot = CCNode::create();
        m_previewBtnRoot->ignoreAnchorPointForPosition(false);
        m_previewBtnRoot->setAnchorPoint({0.5f, 0.5f});
        m_previewBtnRoot->setContentSize({40.f, 40.f});
        m_previewBtnRoot->setPosition({col1X + boxW * 0.5f, prevTop - 49.f});

        m_previewBtnBg = CCDrawNode::create();
        m_previewBtnRoot->addChild(m_previewBtnBg, 1);

        m_previewBtnLbl = CCLabelBMFont::create("L", "bigFont.fnt");
        m_previewBtnLbl->setScale(0.50f);
        m_previewBtnLbl->setPosition({20.f, 21.f});
        m_previewBtnRoot->addChild(m_previewBtnLbl, 2);

        m_contentHost->addChild(m_previewBtnRoot, 8);
        this->redrawLButtonPreview();
    }

    if (animateTransition) {
        m_contentSlideY.snap(-8.f);
        m_contentSlideY.target = 0.f;
        m_contentHost->setPosition({0.f, m_contentSlideY.value});
    } else {
        m_contentSlideY.snap(0.f);
        m_contentHost->setPosition({0.f, 0.f});
    }

    this->rebuildSubPopup(false);
}

void ModMenuPopup::rebuildSubPopup(bool animateOpen) {
    m_subPopupHost->removeAllChildren();
    bool const open = (m_subPage != SubPage::None);
    if (m_mainCardsMenu) {
        m_mainCardsMenu->setEnabled(!open);
    }
    if (!open) return;

    m_sliders.clear();
    m_hasPalette = false;
    m_palettePreviewDraw = nullptr;
    m_palettePreviewLbl = nullptr;

    auto const cs = mm::colors();

    float const shX = 14.f;
    float const shY = 48.f;
    float const shW = WIN_W - 28.f;
    float const shH = WIN_H - TOP_BAR_H - 54.f;
    float const shRad = std::clamp(mm::state().menuRadius * 0.72f, 12.f, 20.f);

    auto d = CCDrawNode::create();
    drawRoundRect(d, ccp(shX - 2.f, shY - 2.f), CCSize(shW + 4.f, shH + 4.f), shRad + 2.f, P({0, 0, 0}, 0.25f));
    drawRoundRect(d, ccp(shX, shY), CCSize(shW, shH), shRad,
                  P(cs.surfaceContainerLow, 1.0f), 1.0f, P(cs.primary, 0.55f));
    drawRoundRect(d, ccp(WIN_W * 0.5f - 18.f, shY + shH - 8.f), CCSize(36.f, 3.4f), 1.7f, P(cs.outlineVariant, 0.9f));
    d->drawSegment(ccp(shX + 12.f, shY + shH - 38.f), ccp(shX + shW - 12.f, shY + shH - 38.f),
                   0.55f, P(cs.outlineVariant, 0.55f));
    m_subPopupHost->addChild(d, 1);

    auto subMenu = CCMenu::create();
    subMenu->setPosition({0.f, 0.f});

    auto backNode = CCNode::create();
    backNode->setContentSize({64.f, 24.f});
    auto backDraw = CCDrawNode::create();
    drawRoundRect(backDraw, ccp(0.f, 0.f), CCSize(64.f, 24.f), 12.f,
                  P(cs.primaryContainer, 1.0f), 0.85f, P(cs.primary, 0.55f));
    backNode->addChild(backDraw, 1);
    auto backLbl = CCLabelBMFont::create("< Back", "chatFont.fnt");
    backLbl->setScale(0.64f);
    backLbl->setColor(cs.onPrimaryContainer);
    backLbl->setPosition({32.f, 12.f});
    backNode->addChild(backLbl, 2);

    auto backBtn = CCMenuItemSpriteExtra::create(backNode, this, menu_selector(ModMenuPopup::onCloseSub));
    backBtn->m_scaleMultiplier = 1.04f;
    backBtn->setPosition({shX + 44.f, shY + shH - 22.f});
    subMenu->addChild(backBtn);

    if (m_subPage == SubPage::Wallpaper) {
        auto hdr = CCLabelBMFont::create("Wallpaper & GIF Importer", "chatFont.fnt");
        hdr->setScale(0.74f);
        hdr->setColor(cs.onSurface);
        hdr->setPosition({WIN_W * 0.5f + 22.f, shY + shH - 22.f});
        m_subPopupHost->addChild(hdr, 2);

        {
            auto impNode = CCNode::create();
            impNode->setContentSize({200.f, 30.f});
            auto impDraw = CCDrawNode::create();
            drawRoundRect(impDraw, ccp(0.f, 0.f), CCSize(200.f, 30.f), 15.f, P(cs.primary, 1.0f));
            impNode->addChild(impDraw, 1);
            auto impLbl = CCLabelBMFont::create("Import Image / GIF...", "chatFont.fnt");
            impLbl->setScale(0.66f);
            impLbl->setColor(cs.onPrimary);
            impLbl->setPosition({100.f, 15.f});
            impNode->addChild(impLbl, 2);

            auto impBtn = CCMenuItemSpriteExtra::create(impNode, this, menu_selector(ModMenuPopup::onImportWallpaper));
            impBtn->m_scaleMultiplier = 1.03f;
            impBtn->setPosition({134.f, shY + 144.f});
            subMenu->addChild(impBtn);
        }

        {
            auto clrNode = CCNode::create();
            clrNode->setContentSize({188.f, 30.f});
            auto clrDraw = CCDrawNode::create();
            drawRoundRect(clrDraw, ccp(0.f, 0.f), CCSize(188.f, 30.f), 15.f,
                          P(cs.errorContainer, 1.0f), 0.9f, P(cs.error, 0.65f));
            clrNode->addChild(clrDraw, 1);
            auto clrLbl = CCLabelBMFont::create("Clear Wallpaper", "chatFont.fnt");
            clrLbl->setScale(0.66f);
            clrLbl->setColor(cs.onErrorContainer);
            clrLbl->setPosition({94.f, 15.f});
            clrNode->addChild(clrLbl, 2);

            auto clrBtn = CCMenuItemSpriteExtra::create(clrNode, this, menu_selector(ModMenuPopup::onClearWallpaper));
            clrBtn->m_scaleMultiplier = 1.03f;
            clrBtn->setPosition({350.f, shY + 144.f});
            subMenu->addChild(clrBtn);
        }

        auto qTitle = CCLabelBMFont::create("GIF Decode Quality (Memory & FPS)", "chatFont.fnt");
        qTitle->setScale(0.60f);
        qTitle->setAnchorPoint({0.f, 0.5f});
        qTitle->setColor(cs.onSurfaceVariant);
        qTitle->setPosition({34.f, shY + 114.f});
        m_subPopupHost->addChild(qTitle, 2);

        this->addSegmentedRow(m_subPopupHost, subMenu,
                              34.f, shY + 90.f, WIN_W - 68.f, 26.f,
                              {"360p (Fast)", "640p (Balanced)", "1080p (Full)"},
                              mm::state().gifQuality,
                              menu_selector(ModMenuPopup::onGifQualitySelect));

        this->addSliderControl(m_subPopupHost, 34.f, shY + 42.f, WIN_W - 68.f,
                               "Wallpaper / GIF Opacity", "%", 15.f, 100.f, true,
                               [] { return mm::state().gifOpacity * 100.f; },
                               [](float v) { mm::state().gifOpacity = v / 100.f; });

        std::string wpInfo = mm::state().customBgPath.empty()
            ? "No wallpaper selected"
            : fmt::format("Loaded: {}", std::filesystem::path(mm::state().customBgPath).filename().string());
        auto wpLbl = CCLabelBMFont::create(wpInfo.c_str(), "chatFont.fnt");
        wpLbl->setScale(0.54f);
        wpLbl->setColor(cs.onSurfaceVariant);
        wpLbl->setPosition({WIN_W * 0.5f, shY + 14.f});
        m_subPopupHost->addChild(wpLbl, 2);
    }
    else if (m_subPage == SubPage::Overlay) {
        auto hdr = CCLabelBMFont::create("Overlay HUD Settings", "chatFont.fnt");
        hdr->setScale(0.74f);
        hdr->setColor(cs.onSurface);
        hdr->setPosition({WIN_W * 0.5f + 22.f, shY + shH - 22.f});
        m_subPopupHost->addChild(hdr, 2);

        mm::F ovFlags[6] = {mm::F::OvPercent, mm::F::OvCPS, mm::F::OvTps, mm::F::OvAttempts, mm::F::OvStatus, mm::F::OvBg};
        char const* ovNames[6] = {"Percent %", "CPS", "TPS", "Attempts", "Safe Status", "Tonal Pill"};

        for (int i = 0; i < 6; i++) {
            int const c = i % 3;
            int const r = i / 3;
            float const chipW = 132.f;
            float const chipH = 26.f;
            float const bx = 34.f + static_cast<float>(c) * (chipW + 8.f);
            float const by = shY + 132.f - static_cast<float>(r) * 32.f;
            bool const onFlag = mm::on(ovFlags[i]);

            auto n = CCNode::create();
            n->setContentSize({chipW, chipH});
            auto dr = CCDrawNode::create();
            float const rad = onFlag ? (chipH * 0.5f) : 8.f;
            drawRoundRect(dr, ccp(0.f, 0.f), CCSize(chipW, chipH), rad,
                          P(onFlag ? cs.primaryContainer : cs.surfaceContainerHigh, 1.0f),
                          onFlag ? 1.05f : 0.75f, P(onFlag ? cs.primary : cs.outlineVariant, 0.85f));
            if (onFlag) {
                drawCheckmark(dr, ccp(14.f, chipH * 0.5f), 1.0f, 0.85f, P(cs.onPrimaryContainer, 1.f));
            }
            n->addChild(dr, 1);

            auto lb = CCLabelBMFont::create(ovNames[i], "chatFont.fnt");
            lb->setScale(0.62f);
            lb->setPosition({chipW * 0.5f + (onFlag ? 5.f : 0.f), chipH * 0.5f});
            lb->setColor(onFlag ? cs.onPrimaryContainer : cs.onSurfaceVariant);
            n->addChild(lb, 2);

            auto b = CCMenuItemSpriteExtra::create(n, this, menu_selector(ModMenuPopup::onToggle));
            b->m_scaleMultiplier = 1.03f;
            b->setTag(static_cast<int>(ovFlags[i]));
            b->setPosition({bx + chipW * 0.5f, by + chipH * 0.5f});
            subMenu->addChild(b);
        }

        this->addSliderControl(m_subPopupHost, 34.f, shY + 70.f, 196.f,
                               "Overlay Scale", "%", 50.f, 130.f, true,
                               [] { return mm::state().ovScale * 100.f; },
                               [](float v) { mm::state().ovScale = v / 100.f; });

        this->addSliderControl(m_subPopupHost, 250.f, shY + 70.f, 196.f,
                               "Overlay Alpha", "%", 20.f, 100.f, true,
                               [] { return mm::state().ovOpacity * 100.f; },
                               [](float v) { mm::state().ovOpacity = v / 100.f; });

        this->addSegmentedRow(m_subPopupHost, subMenu,
                              34.f, shY + 26.f, WIN_W - 68.f, 24.f,
                              {"Top-Left", "Top-Right", "Bot-Left", "Bot-Right"},
                              mm::state().ovCorner,
                              menu_selector(ModMenuPopup::onOvCornerSelect));
    }
    else if (m_subPage == SubPage::Palette) {
        auto hdr = CCLabelBMFont::create("Custom M3 Color Palette", "chatFont.fnt");
        hdr->setScale(0.74f);
        hdr->setColor(cs.onSurface);
        hdr->setPosition({WIN_W * 0.5f + 22.f, shY + shH - 22.f});
        m_subPopupHost->addChild(hdr, 2);

        char const* slots[3] = {"Primary Accent", "Surface BG", "Card Surface"};
        for (int i = 0; i < 3; i++) {
            bool const sel = (mm::state().editSlot == i);
            auto n = CCNode::create();
            n->setContentSize({134.f, 26.f});
            auto dr = CCDrawNode::create();
            drawRoundRect(dr, ccp(0.f, 0.f), CCSize(134.f, 26.f), sel ? 13.f : 8.f,
                          P(sel ? cs.primaryContainer : cs.surfaceContainerHigh, 1.0f),
                          sel ? 1.05f : 0.75f, P(sel ? cs.primary : cs.outlineVariant, 0.85f));
            auto dotCol = mm::hsv(mm::state().customH[i], mm::state().customS[i], std::max(0.10f, mm::state().customV[i]));
            drawSmoothCircle(dr, ccp(15.f, 13.f), 5.5f, P(dotCol, 1.f), 18);
            n->addChild(dr, 1);

            auto lb = CCLabelBMFont::create(slots[i], "chatFont.fnt");
            lb->setScale(0.60f);
            lb->setAnchorPoint({0.f, 0.5f});
            lb->setPosition({27.f, 13.f});
            lb->setColor(sel ? cs.onPrimaryContainer : cs.onSurface);
            n->addChild(lb, 2);

            auto b = CCMenuItemSpriteExtra::create(n, this, menu_selector(ModMenuPopup::onColorSlotSelect));
            b->m_scaleMultiplier = 1.03f;
            b->setTag(i);
            b->setPosition({379.f, shY + 144.f - static_cast<float>(i) * 32.f});
            subMenu->addChild(b);
        }

        m_palettePreviewDraw = CCDrawNode::create();
        m_subPopupHost->addChild(m_palettePreviewDraw, 2);
        m_palettePreviewLbl = CCLabelBMFont::create("Primary Preview", "chatFont.fnt");
        m_palettePreviewLbl->setScale(0.58f);
        m_palettePreviewLbl->setPosition({379.f, 75.f});
        m_subPopupHost->addChild(m_palettePreviewLbl, 3);

        this->buildVisualPalette(m_subPopupHost, 32.f, shY + 16.f);
    }

    m_subPopupHost->addChild(subMenu, 10);

    if (animateOpen) {
        m_subSheetY.snap(-18.f);
        m_subSheetY.target = 0.f;
        m_subPopupHost->setPosition({0.f, m_subSheetY.value});
    } else {
        m_subSheetY.snap(0.f);
        m_subPopupHost->setPosition({0.f, 0.f});
    }
}

bool ModMenuPopup::ccTouchBegan(CCTouch* touch, CCEvent* event) {
    CCPoint lp = m_mainLayer->convertToNodeSpace(touch->getLocation());

    if (m_hasPalette) {
        if (m_svRect.containsPoint(lp)) {
            m_touchMode = TouchMode::PaletteSV;
            this->ccTouchMoved(touch, event);
            return true;
        }
        if (CCRect(m_hueRect.origin.x - 4.f, m_hueRect.origin.y - 4.f,
                   m_hueRect.size.width + 8.f, m_hueRect.size.height + 8.f).containsPoint(lp)) {
            m_touchMode = TouchMode::PaletteHue;
            this->ccTouchMoved(touch, event);
            return true;
        }
    }

    for (int i = 0; i < static_cast<int>(m_sliders.size()); i++) {
        CCRect hit = m_sliders[i].rect;
        hit.origin.y -= 6.f;
        hit.size.height += 12.f;
        if (hit.containsPoint(lp)) {
            m_touchMode = TouchMode::Slider;
            m_activeSliderIdx = i;
            this->ccTouchMoved(touch, event);
            return true;
        }
    }

    m_touchMode = TouchMode::None;
    return Popup::ccTouchBegan(touch, event);
}

void ModMenuPopup::ccTouchMoved(CCTouch* touch, CCEvent* event) {
    if (m_touchMode == TouchMode::None) {
        Popup::ccTouchMoved(touch, event);
        return;
    }

    CCPoint lp = m_mainLayer->convertToNodeSpace(touch->getLocation());

    if (m_touchMode == TouchMode::Slider && m_activeSliderIdx >= 0 && m_activeSliderIdx < static_cast<int>(m_sliders.size())) {
        auto& sl = m_sliders[m_activeSliderIdx];
        float t = std::clamp((lp.x - sl.rect.origin.x) / std::max(1.f, sl.rect.size.width), 0.f, 1.f);
        float newVal = sl.minVal + t * (sl.maxVal - sl.minVal);
        if (sl.isInt) newVal = std::round(newVal);
        sl.setter(newVal);
        sl.dirty = true;
        this->refreshSliderVisual(sl);
    }
    else if (m_touchMode == TouchMode::PaletteSV && m_hasPalette) {
        int const slot = mm::state().editSlot;
        mm::state().themeIdx = 7;
        mm::state().customS[slot] = std::clamp((lp.x - m_svRect.origin.x) / m_svRect.size.width, 0.f, 1.f);
        mm::state().customV[slot] = std::clamp((lp.y - m_svRect.origin.y) / m_svRect.size.height, 0.04f, 1.f);
        this->refreshPaletteVisual();
        this->redrawFrame();
        this->redrawTopBar();
        this->redrawTabSlider();
    }
    else if (m_touchMode == TouchMode::PaletteHue && m_hasPalette) {
        int const slot = mm::state().editSlot;
        mm::state().themeIdx = 7;
        mm::state().customH[slot] = std::clamp((lp.x - m_hueRect.origin.x) / m_hueRect.size.width, 0.f, 0.999f);
        this->refreshPaletteVisual();
        this->redrawFrame();
        this->redrawTopBar();
        this->redrawTabSlider();
    }
}

void ModMenuPopup::ccTouchEnded(CCTouch* touch, CCEvent* event) {
    if (m_touchMode != TouchMode::None) {
        mm::saveAll();
        m_touchMode = TouchMode::None;
        m_activeSliderIdx = -1;
        return;
    }
    Popup::ccTouchEnded(touch, event);
}

void ModMenuPopup::ccTouchCancelled(CCTouch* touch, CCEvent* event) {
    if (m_touchMode != TouchMode::None) {
        mm::saveAll();
        m_touchMode = TouchMode::None;
        m_activeSliderIdx = -1;
        return;
    }
    Popup::ccTouchCancelled(touch, event);
}

// ============================ Колбэки ============================

void ModMenuPopup::onTab(CCObject* sender) {
    auto node = static_cast<CCNode*>(sender);
    this->animatePress(node);
    int const newTab = node->getTag();
    if (newTab == m_currentTab && m_subPage == SubPage::None) return;

    m_currentTab = newTab;
    m_subPage = SubPage::None;

    m_dockX.target = tabX(m_currentTab);
    for (int i = 0; i < TAB_COUNT; i++) {
        m_tabIconScale[i].target = (i == m_currentTab) ? 1.12f : 1.0f;
    }

    this->rebuildContent(true);
}

void ModMenuPopup::onToggle(CCObject* sender) {
    auto node = static_cast<CCNode*>(sender);
    this->animatePress(node);
    auto const flag = static_cast<mm::F>(node->getTag());
    bool const nextVal = !mm::on(flag);
    mm::set(flag, nextVal);
    mm::save(flag);

    if (flag == mm::F::Hitboxes) mm::applyHitboxes();
    if (flag == mm::F::NoShake) mm::applyNoShake();
    if (flag == mm::F::CustomWallpaper) this->redrawFrame();

    this->redrawSafePill();

    if (m_subPage != SubPage::None) {
        this->rebuildSubPopup(false);
        return;
    }

    bool foundSwitch = false;
    for (auto& sw : m_switches) {
        if (sw.flag == flag) {
            sw.posSpring.target = nextVal ? 1.f : 0.f;
            sw.colorSpring.target = nextVal ? 1.f : 0.f;
            sw.squishSpring.target = 1.f;
            foundSwitch = true;
            break;
        }
    }

    if (!foundSwitch || (m_currentTab == 1 && flag == mm::F::TpsBypass)) {
        this->rebuildContent(false);
    }
}

void ModMenuPopup::onOpenSubPage(CCObject* sender) {
    auto node = static_cast<CCNode*>(sender);
    this->animatePress(node);
    m_subPage = static_cast<SubPage>(node->getTag());
    this->rebuildSubPopup(true);
}

void ModMenuPopup::onCloseSub(CCObject*) {
    m_subPage = SubPage::None;
    this->rebuildContent(false);
}

void ModMenuPopup::onModInfo(CCObject* sender) {
    this->animatePress(static_cast<CCNode*>(sender));
    FLAlertLayer::create(
        "About Loon Client (M3 Expressive)",
        "<cy>Loon Client v2.2</c> — Material 3 Expressive Menu for iOS & Android (GD 2.2091).\n"
        "<cg>Expressive Motion:</c> Spring physics, shape morphing, wavy sliders & tonal surfaces.\n"
        "<cg>Wallpaper & GIF Importer:</c> Import .png, .jpg or animated .gif with 360p/640p/1080p modes.",
        "Got It"
    )->show();
}

void ModMenuPopup::onClosePopup(CCObject*) {
    mm::state().menuOpen = false;
    mm::saveAll();
    this->onClose(nullptr);
}

void ModMenuPopup::onSpeedPill(CCObject* sender) {
    mm::state().speedIdx = static_cast<CCNode*>(sender)->getTag();
    mm::applySpeed(PlayLayer::get() != nullptr);
    this->redrawSafePill();
    this->rebuildContent(false);
}

void ModMenuPopup::onTpsPreset(CCObject* sender) {
    constexpr int PRESETS[4] = {60, 120, 240, 360};
    int const idx = std::clamp(static_cast<CCNode*>(sender)->getTag(), 0, 3);
    mm::state().customTps = PRESETS[idx];
    mm::saveAll();
    this->rebuildContent(false);
}

void ModMenuPopup::onMotionSchemeSelect(CCObject* sender) {
    mm::state().motionScheme = std::clamp(static_cast<CCNode*>(sender)->getTag(), 0, 2);
    mm::saveAll();
    this->rebuildContent(false);
}

void ModMenuPopup::onParticleSelect(CCObject* sender) {
    mm::state().particleType = std::clamp(static_cast<CCNode*>(sender)->getTag(), 0, 3);
    mm::saveAll();
    this->rebuildContent(false);
}

void ModMenuPopup::onThemeSelect(CCObject* sender) {
    int const idx = std::clamp(static_cast<CCNode*>(sender)->getTag(), 0, 7);
    mm::state().themeIdx = idx;
    mm::saveAll();
    if (idx == 7) {
        m_subPage = SubPage::Palette;
        this->rebuildContent(false);
        this->rebuildSubPopup(true);
        return;
    }
    this->rebuildContent(false);
}

void ModMenuPopup::onOvCornerSelect(CCObject* sender) {
    mm::state().ovCorner = std::clamp(static_cast<CCNode*>(sender)->getTag(), 0, 3);
    mm::saveAll();
    this->rebuildSubPopup(false);
}

void ModMenuPopup::onColorSlotSelect(CCObject* sender) {
    mm::state().editSlot = std::clamp(static_cast<CCNode*>(sender)->getTag(), 0, 2);
    mm::state().themeIdx = 7;
    this->rebuildSubPopup(false);
}

void ModMenuPopup::onGifQualitySelect(CCObject* sender) {
    mm::state().gifQuality = std::clamp(static_cast<CCNode*>(sender)->getTag(), 0, 2);
    mm::saveAll();
    this->reloadCustomWallpaper();
    this->rebuildSubPopup(false);
}

void ModMenuPopup::onImportWallpaper(CCObject*) {
    file::FilePickOptions opts;
    opts.filters.push_back({"Images & GIFs", {"*.gif", "*.png", "*.jpg", "*.jpeg"}});

    async::spawn(
        file::pick(file::PickMode::OpenFile, opts),
        [self = Ref<ModMenuPopup>(this)](auto res) {
            if (!res.isOk()) return;
            auto optPath = res.unwrap();
            if (!optPath.has_value()) return;

            std::string srcPath = optPath.value().string();
            if (srcPath.empty()) return;

            std::string ext = ".png";
            {
                std::string e = std::filesystem::path(srcPath).extension().string();
                for (auto& c : e) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (e == ".gif") ext = ".gif";
                else if (e == ".jpg" || e == ".jpeg") ext = ".jpg";
            }

            std::filesystem::path const cfgDir(Mod::get()->getConfigDir().string());
            std::filesystem::path const savedFile = cfgDir / ("loon_wallpaper" + ext);
            std::string dstPath = savedFile.string();

            std::error_code ec;
            bool const sameFile = std::filesystem::equivalent(std::filesystem::path(srcPath), savedFile, ec) && !ec;
            if (!sameFile) {
                std::ifstream in(srcPath, std::ios::binary);
                std::ofstream out(dstPath, std::ios::binary | std::ios::trunc);
                if (in && out) {
                    out << in.rdbuf();
                } else {
                    dstPath = srcPath;
                }
            }

            if (dstPath == savedFile.string()) {
                for (char const* old : {".png", ".gif", ".jpg", ".jpeg"}) {
                    if (ext == old) continue;
                    std::error_code rmEc;
                    std::filesystem::remove(cfgDir / (std::string("loon_wallpaper") + old), rmEc);
                }
            }

            mm::state().customBgPath = dstPath;
            mm::set(mm::F::CustomWallpaper, true);
            mm::save(mm::F::CustomWallpaper);
            mm::saveAll();

            if (self) {
                self->reloadCustomWallpaper();
                self->redrawFrame();
                self->rebuildSubPopup(false);
            }
        }
    );
}

void ModMenuPopup::onClearWallpaper(CCObject*) {
    mm::state().customBgPath.clear();
    mm::set(mm::F::CustomWallpaper, false);
    mm::save(mm::F::CustomWallpaper);
    mm::saveAll();
    this->reloadCustomWallpaper();
    this->redrawFrame();
    this->rebuildSubPopup(false);
}
