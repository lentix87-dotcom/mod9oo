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
constexpr float TOP_BAR_H = 40.f;
constexpr float DOCK_Y = 24.f;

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
    return wallpaperVisibleNow() ? 0.80f : 1.0f;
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

void ModMenuPopup::syncMainLayerTransform() {
    if (!m_mainLayer) return;
    auto const ws = CCDirector::get()->getWinSize();
    float const sx = mm::activeStretchX();
    float const sy = mm::activeStretchY();
    float const sc = std::max(0.2f, m_baseScale * m_popupScale.value);

    // Компенсируем масштаб CCScene от Stretch Screen, чтобы само меню всегда оставалось ровным
    m_mainLayer->setScaleX(sc / sx);
    m_mainLayer->setScaleY(sc / sy);
    m_mainLayer->setPosition({
        ws.width * 0.5f,
        ws.height * 0.5f + (m_popupOffsetY.value / sy)
    });
}

void ModMenuPopup::commitAllSliders() {
    for (auto& sl : m_sliders) {
        if (!sl.setter) continue;
        float const target = std::clamp(sl.displaySpring.target, sl.minVal, sl.maxVal);
        float const commitVal = sl.isInt ? std::round(target) : target;
        if (std::abs(commitVal - sl.lastAppliedVal) > 0.0001f) {
            sl.setter(commitVal);
            sl.lastAppliedVal = commitVal;
        }
    }
}

void ModMenuPopup::updateWallpaperClipMask() {
    if (!m_wallpaperStencil) return;
    m_wallpaperStencil->clear();
    float const menuRad = mm::effectiveWindowRadius();
    drawRoundRect(m_wallpaperStencil, ccp(1.f, 1.f), CCSize(WIN_W - 2.f, WIN_H - 2.f),
                  std::max(2.f, menuRad - 1.f), {1.f, 1.f, 1.f, 1.f});
}

void ModMenuPopup::updateWallpaperStatusLabel() {
    if (m_wallpaperStatusLbl) {
        m_wallpaperStatusLbl->setString(m_wallpaperStatus.c_str());
    }
}

void ModMenuPopup::fitWallpaperSprite(CCTexture2D* tex) {
    if (!m_wallpaperSprite || !tex) return;
    ccTexParams params = {GL_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE};
    tex->setTexParameters(&params);
    m_wallpaperSprite->setTexture(tex);
    CCSize ts = tex->getContentSize();
    if (ts.width < 1.f || ts.height < 1.f) return;
    m_wallpaperSprite->setTextureRect(CCRect(0.f, 0.f, ts.width, ts.height));
    m_wallpaperSprite->setBlendFunc({GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA});
    m_wallpaperSprite->setPosition({WIN_W * 0.5f, WIN_H * 0.5f});

    float const scaleX = WIN_W / ts.width;
    float const scaleY = WIN_H / ts.height;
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

    int const maxDim = (quality == 0) ? 360 : (quality == 1 ? 640 : 960);
    // Безопасный лимит памяти под iOS (включая iPhone 7+ с 3 ГБ ОЗУ)
    size_t const budget = (quality == 0 ? 20u : (quality == 1 ? 38u : 60u)) * 1024u * 1024u;

    m_wallpaperStatus = "Decoding GIF...";
    this->updateWallpaperStatusLabel();
    mm::logInfo(fmt::format("Starting GIF decode (maxDim={}, budget={}MB): {}", maxDim, budget / (1024u * 1024u), path));

    std::thread([job, path, maxDim, budget]() {
        std::vector<uint8_t> data;
        {
            std::ifstream file(path, std::ios::binary | std::ios::ate);
            if (!file) {
                job->error = "Cannot open GIF file";
            } else {
                auto const fsize = file.tellg();
                if (fsize < 14) {
                    job->error = "GIF file is empty or too small";
                } else if (fsize > 45 * 1024 * 1024) {
                    job->error = "GIF file exceeds 45 MB limit";
                } else {
                    data.resize(static_cast<size_t>(fsize));
                    file.seekg(0, std::ios::beg);
                    if (!file.read(reinterpret_cast<char*>(data.data()), fsize)) {
                        data.clear();
                        job->error = "Failed to read GIF bytes";
                    }
                }
            }
        }
        if (!data.empty()) {
            job->ok = gif::decode(data, maxDim, budget, job->result, &job->cancel, &job->error);
        }
        job->done.store(true, std::memory_order_release);
    }).detach();
}

void ModMenuPopup::pollGifJob() {
    if (!m_gifJob || !m_gifJob->done.load(std::memory_order_acquire)) return;

    if (!m_gifJob->ok) {
        std::string const err = m_gifJob->error.empty() ? "Unknown GIF decode error" : m_gifJob->error;
        mm::logError(fmt::format("GIF decode failed: {}", err));
        m_wallpaperStatus = "GIF error: " + err;
        this->updateWallpaperStatusLabel();
        m_gifJob.reset();
        return;
    }

    auto& r = m_gifJob->result;
    int uploaded = 0;
    while (m_gifUploadIdx < r.frames.size() && uploaded < 4) {
        auto& fr = r.frames[m_gifUploadIdx];
        auto tex = new CCTexture2D();
        if (tex->initWithData(fr.rgba.data(), kCCTexture2DPixelFormat_RGBA8888,
                              static_cast<unsigned int>(r.width), static_cast<unsigned int>(r.height),
                              CCSize(static_cast<float>(r.width), static_cast<float>(r.height)))) {
            ccTexParams params = {GL_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE};
            tex->setTexParameters(&params);
            m_gifFrames.push_back(tex);
            m_gifDelays.push_back(std::max(0.02f, fr.delay));
            if (m_gifFrames.size() == 1) {
                this->fitWallpaperSprite(m_gifFrames[0]);
            }
        } else {
            mm::logError(fmt::format("CCTexture2D::initWithData failed for frame {} ({}x{})", m_gifUploadIdx, r.width, r.height));
        }
        tex->release();
        std::vector<uint8_t>().swap(fr.rgba);
        ++m_gifUploadIdx;
        ++uploaded;
    }

    if (m_gifUploadIdx >= r.frames.size()) {
        int const w = r.width;
        int const h = r.height;
        size_t const fc = m_gifFrames.size();
        m_gifJob.reset();
        if (fc > 0) {
            mm::logInfo(fmt::format("GIF ready: {} frames ({}x{})", fc, w, h));
            m_wallpaperStatus = fmt::format("GIF active: {} frames ({}x{})", fc, w, h);
        } else {
            mm::logError("GIF upload produced 0 valid GPU textures");
            m_wallpaperStatus = "Error: GPU texture upload failed";
        }
        this->updateWallpaperStatusLabel();
    } else {
        m_wallpaperStatus = fmt::format("Uploading GIF frames: {}/{}", m_gifUploadIdx, r.frames.size());
        this->updateWallpaperStatusLabel();
    }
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
        m_wallpaperStatus = "No wallpaper selected";
        this->updateWallpaperStatusLabel();
        if (m_wallpaperClip) m_wallpaperClip->setVisible(false);
        return;
    }

    std::vector<uint8_t> bytes;
    {
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        if (!f.good()) {
            mm::logError(fmt::format("Wallpaper file missing or unreadable: {}", path));
            m_wallpaperStatus = "Error: file not found";
            this->updateWallpaperStatusLabel();
            if (m_wallpaperClip) m_wallpaperClip->setVisible(false);
            return;
        }
        auto const fsize = f.tellg();
        if (fsize < 8 || fsize > 45 * 1024 * 1024) {
            mm::logError(fmt::format("Wallpaper invalid file size ({} bytes): {}", static_cast<long long>(fsize), path));
            m_wallpaperStatus = "Error: invalid file size";
            this->updateWallpaperStatusLabel();
            if (m_wallpaperClip) m_wallpaperClip->setVisible(false);
            return;
        }
        bytes.resize(static_cast<size_t>(fsize));
        f.seekg(0, std::ios::beg);
        if (!f.read(reinterpret_cast<char*>(bytes.data()), fsize)) {
            mm::logError(fmt::format("Failed reading wallpaper file: {}", path));
            m_wallpaperStatus = "Error: failed reading file";
            this->updateWallpaperStatusLabel();
            if (m_wallpaperClip) m_wallpaperClip->setVisible(false);
            return;
        }
    }

    bool const isGif = bytes.size() >= 6 && bytes[0] == 'G' && bytes[1] == 'I' && bytes[2] == 'F';
    if (isGif) {
        this->startGifDecode(path, m_loadedGifQuality);
        return;
    }

    // Статичное изображение (PNG/JPG): загружаем напрямую из памяти через CCImage -> CCTexture2D
    bool loaded = false;
    {
        CCImage img;
        if (img.initWithImageData(bytes.data(), static_cast<int>(bytes.size()))) {
            auto tex = new CCTexture2D();
            if (tex->initWithImage(&img)) {
                ccTexParams params = {GL_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE};
                tex->setTexParameters(&params);
                m_gifFrames.push_back(tex);
                m_gifDelays.push_back(1.0f);
                if (m_wallpaperSprite) this->fitWallpaperSprite(tex);
                loaded = true;
                mm::logInfo(fmt::format("Image wallpaper loaded via CCImage ({}x{})", img.getWidth(), img.getHeight()));
                m_wallpaperStatus = fmt::format("Image active ({}x{})", img.getWidth(), img.getHeight());
            }
            tex->release();
        }
    }

    if (!loaded) {
        CCTextureCache::sharedTextureCache()->removeTextureForKey(path.c_str());
        if (auto tex = CCTextureCache::sharedTextureCache()->addImage(path.c_str(), false)) {
            m_gifFrames.push_back(tex);
            m_gifDelays.push_back(1.0f);
            if (m_wallpaperSprite) this->fitWallpaperSprite(tex);
            loaded = true;
            mm::logInfo(fmt::format("Image wallpaper loaded via TextureCache: {}", path));
            m_wallpaperStatus = "Image active";
        } else {
            mm::logError(fmt::format("Failed to decode image wallpaper: {}", path));
            m_wallpaperStatus = "Error: unsupported image format";
        }
    }
    this->updateWallpaperStatusLabel();
}

void ModMenuPopup::updateCustomWallpaper(float dt) {
    if (!m_wallpaperClip || !m_wallpaperSprite) return;

    this->pollGifJob();

    bool const wpOn = wallpaperVisibleNow();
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
        if (m_gifCurFrame >= m_gifFrames.size()) m_gifCurFrame = 0;
        float const realDt = std::clamp(dt / mm::timeScale(), 0.002f, 0.05f);
        m_gifTimer += realDt;
        float const curDelay = std::max(0.02f, m_gifDelays[m_gifCurFrame]);
        if (m_gifTimer >= curDelay) {
            m_gifTimer = std::fmod(m_gifTimer, curDelay);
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

    // Затемнение с запасом по краям — закрывает экран даже при сжатии Stretch Screen до 50%
    this->setOpacity(0);
    auto ws = CCDirector::get()->getWinSize();
    m_scrimNode = CCDrawNode::create();
    drawRoundRect(m_scrimNode, ccp(-ws.width * 2.f, -ws.height * 2.f),
                  CCSize(ws.width * 5.f, ws.height * 5.f), 0.f, P({8, 8, 12}, 0.56f));
    this->addChild(m_scrimNode, -20);

    m_baseScale = std::min(1.0f, std::min((ws.width - 20.f) / WIN_W, (ws.height - 14.f) / WIN_H));

    m_buttonMenu->setContentSize(m_size);
    m_buttonMenu->setAnchorPoint({0.f, 0.f});
    m_buttonMenu->setPosition({0.f, 0.f});

    m_mainLayer->setAnchorPoint({0.5f, 0.5f});
    m_mainLayer->ignoreAnchorPointForPosition(false);

    m_popupScale.snap(0.90f);
    m_popupScale.target = 1.0f;
    m_popupOffsetY.snap(-10.f);
    m_popupOffsetY.target = 0.f;
    this->syncMainLayerTransform();

    m_bgNode = CCDrawNode::create();
    m_mainLayer->addChild(m_bgNode, -10);

    // Слой обоев / GIF
    // Важно: для CCDrawNode-трафарета оставляем стандартный alphaThreshold = 1.0f!
    // При < 1.0f Cocos2d-x ставит шейдер AlphaTest на CCDrawNode без текстуры и обрезает всё в ноль на iOS.
    m_wallpaperStencil = CCDrawNode::create();
    m_wallpaperClip = CCClippingNode::create(m_wallpaperStencil);
    m_wallpaperClip->setInverted(false);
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

    // ---------------- Верхняя панель (только название клиента) ----------------
    m_topBarDraw = CCDrawNode::create();
    m_mainLayer->addChild(m_topBarDraw, 2);

    m_logoLbl = CCLabelBMFont::create("N", "bigFont.fnt");
    m_logoLbl->setScale(0.42f);
    m_logoLbl->setPosition({29.f, WIN_H - 20.f});
    m_mainLayer->addChild(m_logoLbl, 5);

    m_brandLbl = CCLabelBMFont::create("NIGHTMARE CLIENT", "chatFont.fnt");
    m_brandLbl->setScale(0.70f);
    m_brandLbl->setAnchorPoint({0.f, 0.5f});
    m_brandLbl->setPosition({48.f, WIN_H - 20.f});
    m_mainLayer->addChild(m_brandLbl, 5);

    // Чип профиля игрока (открывает About)
    {
        auto gm = GameManager::get();
        std::string playerName = (gm && !gm->m_playerName.empty()) ? std::string(gm->m_playerName) : "Player";
        if (playerName.size() > 9) playerName = playerName.substr(0, 8) + "..";
        int cubeFrame = gm ? gm->getPlayerFrame() : 1;

        auto pNode = CCNode::create();
        pNode->setContentSize({94.f, 24.f});

        m_playerChipDraw = CCDrawNode::create();
        pNode->addChild(m_playerChipDraw, 1);

        auto playerIcon = SimplePlayer::create(cubeFrame);
        if (playerIcon && gm) {
            playerIcon->setColor(gm->colorForIdx(gm->getPlayerColor()));
            playerIcon->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
            if (gm->getPlayerGlow()) {
                playerIcon->setGlowOutline(gm->colorForIdx(gm->getPlayerGlowColor()));
            }
            playerIcon->setScale(0.44f);
            playerIcon->setPosition({13.f, 12.f});
            pNode->addChild(playerIcon, 2);
        }

        m_playerNameLbl = CCLabelBMFont::create(playerName.c_str(), "chatFont.fnt");
        m_playerNameLbl->setScale(0.56f);
        m_playerNameLbl->setAnchorPoint({0.f, 0.5f});
        m_playerNameLbl->setPosition({26.f, 12.f});
        pNode->addChild(m_playerNameLbl, 2);

        auto qBtn = CCMenuItemSpriteExtra::create(pNode, this, menu_selector(ModMenuPopup::onModInfo));
        qBtn->m_scaleMultiplier = 1.04f;
        qBtn->setPosition({231.f, WIN_H - 20.f});
        m_buttonMenu->addChild(qBtn, 15);
    }

    // Кнопка "Logs" в верхней панели (1 тап с любой вкладки)
    {
        auto lNode = CCNode::create();
        lNode->setContentSize({50.f, 24.f});

        m_logsBtnDraw = CCDrawNode::create();
        lNode->addChild(m_logsBtnDraw, 1);

        m_logsBtnLbl = CCLabelBMFont::create("Logs", "chatFont.fnt");
        m_logsBtnLbl->setScale(0.58f);
        m_logsBtnLbl->setPosition({25.f, 12.f});
        lNode->addChild(m_logsBtnLbl, 2);

        auto lBtn = CCMenuItemSpriteExtra::create(lNode, this, menu_selector(ModMenuPopup::onOpenSubPage));
        lBtn->m_scaleMultiplier = 1.05f;
        lBtn->setTag(static_cast<int>(SubPage::Logs));
        lBtn->setPosition({310.f, WIN_H - 20.f});
        m_buttonMenu->addChild(lBtn, 15);
    }

    // Статус-бейдж SAFE / UNSAFE
    m_safePillDraw = CCDrawNode::create();
    m_mainLayer->addChild(m_safePillDraw, 4);

    m_safePillLbl = CCLabelBMFont::create("SAFE", "chatFont.fnt");
    m_safePillLbl->setScale(0.58f);
    m_safePillLbl->setAnchorPoint({0.5f, 0.5f});
    m_safePillLbl->setPosition({380.f, WIN_H - 20.f});
    m_mainLayer->addChild(m_safePillLbl, 5);

    // Кнопка закрытия
    {
        auto cNode = CCNode::create();
        cNode->setContentSize({28.f, 28.f});
        m_closeBtnDraw = CCDrawNode::create();
        cNode->addChild(m_closeBtnDraw, 1);

        auto cBtn = CCMenuItemSpriteExtra::create(cNode, this, menu_selector(ModMenuPopup::onClosePopup));
        cBtn->m_scaleMultiplier = 1.06f;
        cBtn->setPosition({WIN_W - 24.f, WIN_H - 20.f});
        m_buttonMenu->addChild(cBtn, 15);
    }

    // ---------------- Нижний навигационный док ----------------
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

    // Постоянные контейнеры контента и суб-шита (создаются 1 раз в init -> приоритет касаний всегда корректен)
    m_contentHost = CCNode::create();
    m_contentHost->setContentSize(m_size);
    m_contentVisuals = CCNode::create();
    m_contentVisuals->setContentSize(m_size);
    m_mainCardsMenu = CCMenu::create();
    m_mainCardsMenu->setPosition({0.f, 0.f});
    m_contentHost->addChild(m_contentVisuals, 1);
    m_contentHost->addChild(m_mainCardsMenu, 10);
    m_mainLayer->addChild(m_contentHost, 6);

    m_subPopupHost = CCNode::create();
    m_subPopupHost->setContentSize(m_size);
    m_subVisuals = CCNode::create();
    m_subVisuals->setContentSize(m_size);
    m_subMenu = CCMenu::create();
    m_subMenu->setPosition({0.f, 0.f});
    m_subMenu->setEnabled(false);
    m_subPopupHost->addChild(m_subVisuals, 1);
    m_subPopupHost->addChild(m_subMenu, 10);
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
    this->commitAllSliders();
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

    // 1. Пружина входа окна + компенсация Stretch Screen в реальном времени
    m_popupScale.step(realDt, ms.spatialStiffness, ms.spatialDamping);
    m_popupOffsetY.step(realDt, ms.spatialStiffness, ms.spatialDamping);
    this->syncMainLayerTransform();

    // 2. Пружина перехода контента вкладки и суб-шита
    if (m_contentSlideY.step(realDt, ms.spatialStiffness, ms.spatialDamping)) {
        if (m_contentHost) m_contentHost->setPosition({0.f, m_contentSlideY.value});
    }
    if (m_subSheetY.step(realDt, ms.spatialStiffness, ms.spatialDamping)) {
        if (m_subPopupHost) m_subPopupHost->setPosition({0.f, m_subSheetY.value});
    }

    // 3. Пружина плавающей капсулы навигационного дока
    bool const dockMoving = m_dockX.step(realDt, ms.spatialStiffness, ms.spatialDamping);
    float const stretchMult = (mm::state().designStyle == 2) ? 0.05f : (mm::state().designStyle == 0 ? 0.28f : 0.18f);
    float const speedStretch = std::clamp(std::abs(m_dockX.velocity) / 900.f, 0.f, stretchMult);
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

    // 4. Живые пружинные переключатели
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

    // 5. Плавные интерполированные ползунки (непрерывное движение ручки + округление только итогового int)
    if (!m_sliders.empty()) {
        float const waveSpeed = (m_touchMode == TouchMode::Slider) ? 6.0f : 3.0f;
        m_wavePhase += realDt * waveSpeed;
        if (m_wavePhase > 2.f * PI * 100.f) m_wavePhase -= 2.f * PI * 100.f;

        for (size_t i = 0; i < m_sliders.size(); i++) {
            auto& sl = m_sliders[i];
            bool const draggingThis = (m_touchMode == TouchMode::Slider && m_activeSliderIdx == static_cast<int>(i));
            sl.activeSpring.target = draggingThis ? 1.f : 0.f;
            sl.activeSpring.step(realDt, ms.fastSpatialStiffness, ms.fastSpatialDamping);

            // Плавная пружинная интерполяция положения/значения ползунка
            float const stiffness = draggingThis ? (ms.sliderStiffness * 1.45f) : ms.sliderStiffness;
            bool const moving = sl.displaySpring.step(realDt, stiffness, ms.sliderDamping);

            float const clampedCur = std::clamp(sl.displaySpring.value, sl.minVal, sl.maxVal);
            float const appliedVal = sl.isInt ? std::round(clampedCur) : clampedCur;
            if (sl.setter && (moving || sl.dirty) && std::abs(appliedVal - sl.lastAppliedVal) > 0.0005f) {
                sl.setter(appliedVal);
                sl.lastAppliedVal = appliedVal;
            }

            this->refreshSliderVisual(sl);
        }
    }

    // 6. Обои / GIF
    this->updateCustomWallpaper(dt);

    // 6.5. Живое обновление консоли логов, если открыта вкладка Logs
    if (m_subPage == SubPage::Logs && m_lastRenderedLogVer != mm::logVersion()) {
        this->rebuildSubPopup(false);
    }

    // 7. Декоративные частицы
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
    auto const sm = mm::styleMetrics();
    float const menuRad = mm::effectiveWindowRadius();

    drawRoundRect(m_bgNode, ccp(0.f, 0.f), CCSize(WIN_W, WIN_H), menuRad,
                  P(cs.surface, 1.0f), sm.borderW, P(cs.outlineVariant, sm.borderAlpha));

    if (m_wallpaperScrim) {
        m_wallpaperScrim->clear();
        drawRoundRect(m_wallpaperScrim, ccp(0.f, 0.f), CCSize(WIN_W, WIN_H), 0.f, P(cs.surface, 0.22f));
    }

    if (m_dockBgNode) {
        m_dockBgNode->clear();
        float const dockX0 = (WIN_W - sm.dockW) * 0.5f;
        float const dockY0 = DOCK_Y - sm.dockH * 0.5f;
        drawRoundRect(m_dockBgNode, ccp(dockX0, dockY0), CCSize(sm.dockW, sm.dockH), sm.dockRad,
                      P(cs.surfaceContainerHigh, cardSurfaceAlpha()), sm.borderW, P(cs.outlineVariant, sm.borderAlpha));
    }

    this->updateWallpaperClipMask();
}

void ModMenuPopup::redrawTopBar() {
    auto const cs = mm::colors();
    auto const sm = mm::styleMetrics();
    int const style = mm::state().designStyle;

    if (m_topBarDraw) {
        m_topBarDraw->clear();
        m_topBarDraw->drawSegment(ccp(sm.padX, WIN_H - TOP_BAR_H), ccp(WIN_W - sm.padX, WIN_H - TOP_BAR_H),
                                  0.6f, P(cs.outlineVariant, sm.borderAlpha));
        float const logoRad = (style == 2) ? 5.f : (style == 0 ? 11.f : 8.5f);
        drawRoundRect(m_topBarDraw, ccp(16.f, WIN_H - 33.f), CCSize(26.f, 26.f), logoRad,
                      P(cs.primaryContainer, 1.0f), sm.borderW, P(cs.primary, 0.60f));
    }

    if (m_logoLbl) m_logoLbl->setColor(cs.onPrimaryContainer);
    if (m_brandLbl) m_brandLbl->setColor(cs.onSurface);

    if (m_playerChipDraw) {
        m_playerChipDraw->clear();
        float const chipRad = 24.f * sm.pillActiveRad;
        drawRoundRect(m_playerChipDraw, ccp(0.f, 0.f), CCSize(94.f, 24.f), chipRad,
                      P(cs.surfaceContainerHigh, cardSurfaceAlpha()), sm.borderW, P(cs.outlineVariant, sm.borderAlpha));
    }
    if (m_playerNameLbl) m_playerNameLbl->setColor(cs.onSurface);

    if (m_logsBtnDraw) {
        m_logsBtnDraw->clear();
        bool const logsOpen = (m_subPage == SubPage::Logs);
        float const lRad = 24.f * sm.pillActiveRad;
        drawRoundRect(m_logsBtnDraw, ccp(0.f, 0.f), CCSize(50.f, 24.f), lRad,
                      P(logsOpen ? cs.primary : cs.primaryContainer, 1.0f),
                      sm.borderW, P(cs.primary, logsOpen ? 0.95f : 0.65f));
        if (m_logsBtnLbl) {
            m_logsBtnLbl->setColor(logsOpen ? cs.onPrimary : cs.onPrimaryContainer);
        }
    }

    if (m_closeBtnDraw) {
        m_closeBtnDraw->clear();
        float const closeRad = (style == 2) ? 6.f : 13.f;
        drawRoundRect(m_closeBtnDraw, ccp(1.f, 1.f), CCSize(26.f, 26.f), closeRad,
                      P(cs.surfaceContainerHigh, cardSurfaceAlpha()), sm.borderW, P(cs.outlineVariant, sm.borderAlpha));
        m_closeBtnDraw->drawSegment(ccp(10.f, 10.f), ccp(18.f, 18.f), 1.0f, P(cs.onSurface, 1.f));
        m_closeBtnDraw->drawSegment(ccp(10.f, 18.f), ccp(18.f, 10.f), 1.0f, P(cs.onSurface, 1.f));
    }

    this->redrawSafePill();
}

void ModMenuPopup::redrawSafePill() {
    auto const cs = mm::colors();
    auto const sm = mm::styleMetrics();
    bool const safe = mm::safeActive();
    bool const cheat = mm::cheating();

    ccColor3B bgCol  = safe ? cs.safeContainer   : (cheat ? cs.errorContainer   : cs.surfaceContainerHigh);
    ccColor3B dotCol = safe ? cs.safe            : (cheat ? cs.error            : cs.primary);
    ccColor3B txtCol = safe ? cs.onSafeContainer : (cheat ? cs.onErrorContainer : cs.onSurfaceVariant);
    char const* txt  = safe ? "SAFE ON"          : (cheat ? "UNSAFE"            : "SAFE");

    float const pillW = 72.f;
    float const pillH = 22.f;
    float const px = 344.f;
    float const py = WIN_H - 31.f;

    if (m_safePillDraw) {
        m_safePillDraw->clear();
        drawRoundRect(m_safePillDraw, ccp(px, py), CCSize(pillW, pillH), pillH * sm.pillActiveRad,
                      P(bgCol, 1.0f), sm.borderW, P(dotCol, 0.65f));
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
    auto const sm = mm::styleMetrics();

    float const stretch = std::clamp(m_dockStretch.value, 0.f, 0.30f);
    float const w = 80.f * (1.0f + stretch * 0.55f);
    float const h = (sm.dockH - 8.f) * (1.0f - stretch * 0.14f);
    float const r = h * sm.pillActiveRad;
    CCPoint o = ccp(-w * 0.5f, -h * 0.5f);

    drawRoundRect(m_tabSlider, o, CCSize(w, h), r, P(cs.primaryContainer, 1.0f), sm.borderW, P(cs.primary, 0.60f));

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

void ModMenuPopup::redrawMenuButtonPreview() {
    if (!m_previewBtnRoot || !m_previewBtnBg || !m_previewBtnLbl) return;
    m_previewBtnBg->clear();

    float const a = std::clamp(mm::state().btnOpacity, 0.20f, 1.0f);
    float const styleRadOffset = (mm::state().designStyle == 2) ? -6.f : (mm::state().designStyle == 0 ? 2.f : 0.f);
    float const rad = std::clamp(mm::state().btnRadius + styleRadOffset, 3.f, 18.f);
    auto const cs = mm::colors();

    drawRoundRect(m_previewBtnBg, ccp(2.f, 0.5f), CCSize(36.f, 36.f), rad, P({0, 0, 0}, 0.28f * a));
    drawRoundRect(m_previewBtnBg, ccp(2.f, 2.f), CCSize(36.f, 36.f), rad,
                  P(cs.primaryContainer, a), 1.15f, P(cs.primary, 0.78f * a));
    m_previewBtnLbl->setColor(cs.onPrimaryContainer);
    m_previewBtnLbl->setOpacity(static_cast<GLubyte>(255.f * a));
    m_previewBtnRoot->setScale(std::clamp(mm::state().btnScale * 0.85f, 0.48f, 1.18f));
}

void ModMenuPopup::redrawStretchPreview() {
    if (!m_stretchPreviewDraw || !m_stretchPreviewLbl) return;
    m_stretchPreviewDraw->clear();

    auto const cs = mm::colors();
    auto const sm = mm::styleMetrics();
    bool const enabled = mm::on(mm::F::StretchScreen);
    float const sx = mm::state().stretchX;
    float const sy = mm::state().stretchY;

    // Контейнер-рамка превью пропорций справа на экране Stretch Screen
    float const bx = 332.f;
    float const by = 104.f;
    float const bw = 114.f;
    float const bh = 78.f;
    drawRoundRect(m_stretchPreviewDraw, ccp(bx, by), CCSize(bw, bh), sm.segOuterRad * 0.7f,
                  P(cs.surfaceContainer, 1.0f), sm.borderW, P(cs.outlineVariant, sm.borderAlpha));

    // Базовый прямоугольник 16:9 (пунктирная/тусклая эталонная рамка)
    float const baseW = 54.f;
    float const baseH = 30.f;
    float const cx = bx + bw * 0.5f;
    float const cy = by + bh * 0.5f + 5.f;
    drawRoundRect(m_stretchPreviewDraw, ccp(cx - baseW * 0.5f, cy - baseH * 0.5f),
                  CCSize(baseW, baseH), 3.f, {0, 0, 0, 0}, 0.8f, P(cs.outlineVariant, 0.65f));

    // Растянутый прямоугольник игры в масштабе
    float const effX = enabled ? sx : 1.0f;
    float const effY = enabled ? sy : 1.0f;
    float const curW = std::clamp(baseW * effX, 22.f, bw - 14.f);
    float const curH = std::clamp(baseH * effY, 12.f, bh - 24.f);
    drawRoundRect(m_stretchPreviewDraw, ccp(cx - curW * 0.5f, cy - curH * 0.5f),
                  CCSize(curW, curH), 4.f,
                  P(enabled ? cs.primaryContainer : cs.surfaceContainerHigh, 0.95f),
                  1.1f, P(enabled ? cs.primary : cs.outline, 0.95f));

    std::string ratioTxt = fmt::format("{:.2f}x : {:.2f}x", sx, sy);
    m_stretchPreviewLbl->setString(ratioTxt.c_str());
    m_stretchPreviewLbl->setColor(enabled ? cs.primary : cs.onSurfaceVariant);
}

void ModMenuPopup::drawSectionBox(CCNode* parent, float x, float yTop, float w, float totalH, char const* sectionTitle) {
    auto const cs = mm::colors();
    auto const sm = mm::styleMetrics();
    float const yBot = yTop - totalH;
    float const boxRad = mm::effectiveCardRadius();

    auto d = CCDrawNode::create();
    drawRoundRect(d, ccp(x, yBot), CCSize(w, totalH), boxRad,
                  P(cs.surfaceContainer, cardSurfaceAlpha()), sm.borderW, P(cs.outlineVariant, sm.borderAlpha));

    if (sectionTitle && sectionTitle[0] != '\0') {
        float const hdrH = sm.cardHeaderH;
        float const pillW = (mm::state().designStyle == 2) ? 2.4f : 3.4f;
        drawRoundRect(d, ccp(x + sm.innerPad, yTop - hdrH * 0.5f - 5.f), CCSize(pillW, 10.f), pillW * 0.5f, P(cs.primary, 0.95f));
        d->drawSegment(ccp(x + sm.innerPad, yTop - hdrH), ccp(x + w - sm.innerPad, yTop - hdrH),
                       0.55f, P(cs.outlineVariant, sm.borderAlpha * 0.85f));
    }
    parent->addChild(d, 1);

    if (sectionTitle && sectionTitle[0] != '\0') {
        auto lbl = CCLabelBMFont::create(sectionTitle, "chatFont.fnt");
        lbl->setScale(mm::state().designStyle == 2 ? 0.64f : 0.68f);
        lbl->setAnchorPoint({0.f, 0.5f});
        lbl->setPosition({x + sm.innerPad + 8.f, yTop - sm.cardHeaderH * 0.5f});
        lbl->setColor(cs.primary);
        parent->addChild(lbl, 2);
    }
}

void ModMenuPopup::redrawSwitchWidget(SwitchWidget& sw) {
    if (!sw.drawNode) return;
    sw.drawNode->clear();

    auto const cs = mm::colors();
    auto const sm = mm::styleMetrics();
    float const p = std::clamp(sw.posSpring.value, -0.15f, 1.15f);
    float const c = std::clamp(sw.colorSpring.value, 0.f, 1.f);
    float const sq = std::clamp(sw.squishSpring.value, 0.f, 1.f);

    float const tx = 5.f;
    float const ty = 3.5f;
    float const tw = 34.f;
    float const th = 19.f;
    float const cy = ty + th * 0.5f;
    float const trackRad = (mm::state().designStyle == 2) ? 5.f : (th * 0.5f);

    ccColor3B const onTrack = sw.isRisky ? cs.error   : cs.primary;
    ccColor3B const onThumb = sw.isRisky ? cs.onError : cs.onPrimary;
    ccColor3B const trackCol = mm::mixColor(cs.surfaceContainerHighest, onTrack, c);
    ccColor3B const borderCol = mm::mixColor(cs.outline, onTrack, c);
    float const borderW = 1.2f * (1.0f - c * 0.65f);

    drawRoundRect(sw.drawNode, ccp(tx, ty), CCSize(tw, th), trackRad, P(trackCol, 1.0f), borderW, P(borderCol, 1.0f));

    float const thumbR = (mm::state().designStyle == 2 ? 5.2f : 5.0f) + 2.0f * c;
    float const extraW = sm.switchMorph * sq;
    float const minCx = tx + 9.5f;
    float const maxCx = tx + tw - 9.5f;
    float const cx = minCx + (maxCx - minCx) * std::clamp(p, -0.08f, 1.08f);
    float const thumbRad = (mm::state().designStyle == 2) ? 3.5f : thumbR;

    ccColor3B const thumbCol = mm::mixColor(cs.outline, onThumb, c);
    drawRoundRect(sw.drawNode, ccp(cx - thumbR - extraW * 0.5f, cy - thumbR),
                  CCSize(thumbR * 2.f + extraW, thumbR * 2.f), thumbRad, P(thumbCol, 1.0f));

    if (c > 0.35f) {
        float const chkA = std::clamp((c - 0.35f) / 0.65f, 0.f, 1.f);
        drawCheckmark(sw.drawNode, ccp(cx, cy), 1.02f, 0.85f, P(onTrack, chkA));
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
    auto const sm = mm::styleMetrics();

    if (drawBottomLine) {
        auto line = CCDrawNode::create();
        line->drawSegment(ccp(x + sm.innerPad, yRowTop - rowH), ccp(x + w - sm.innerPad, yRowTop - rowH),
                          0.5f, P(cs.outlineVariant, sm.borderAlpha * 0.7f));
        m_contentVisuals->addChild(line, 2);
    }

    if (risky) {
        auto dot = CCDrawNode::create();
        drawSmoothCircle(dot, ccp(x + sm.innerPad + 2.f, cy), 2.3f, P(cs.error, 0.90f), 14);
        m_contentVisuals->addChild(dot, 3);
    }

    auto tLbl = CCLabelBMFont::create(mm::title(flag), "chatFont.fnt");
    tLbl->setScale(0.66f);
    tLbl->setAnchorPoint({0.f, 0.5f});
    tLbl->setPosition({x + sm.innerPad + (risky ? 9.f : 1.f), cy});
    m_contentVisuals->addChild(tLbl, 3);

    auto swNode = CCNode::create();
    swNode->setContentSize({44.f, 26.f});
    auto swDraw = CCDrawNode::create();
    swNode->addChild(swDraw, 1);

    auto swBtn = CCMenuItemSpriteExtra::create(swNode, this, menu_selector(ModMenuPopup::onToggle));
    swBtn->m_scaleMultiplier = 1.04f;
    swBtn->setTag(static_cast<int>(flag));
    swBtn->setPosition({x + w - 25.f, cy});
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
        float const dotRad = (mm::state().designStyle == 2) ? 5.f : 9.f;
        drawRoundRect(dotsDraw, ccp(1.f, 1.f), CCSize(24.f, 18.f), dotRad,
                      P(cs.surfaceContainerHighest, 1.0f), 0.75f, P(cs.outlineVariant, sm.borderAlpha));
        for (int i = 0; i < 3; i++) {
            drawSmoothCircle(dotsDraw, ccp(8.f + i * 5.f, 10.f), 1.3f, P(cs.onSurfaceVariant, 1.f), 14);
        }
        dotsNode->addChild(dotsDraw);

        auto dotsBtn = CCMenuItemSpriteExtra::create(dotsNode, this, menu_selector(ModMenuPopup::onOpenSubPage));
        dotsBtn->m_scaleMultiplier = 1.08f;
        dotsBtn->setTag(static_cast<int>(subPage));
        dotsBtn->setPosition({x + w - 60.f, cy});
        m_mainCardsMenu->addChild(dotsBtn);
    }
}

void ModMenuPopup::addSegmentedRow(CCNode* host, CCMenu* menu, float x, float yCenter, float totalW, float h,
                                   std::vector<std::string> const& labels, int selectedIdx,
                                   SEL_MenuHandler handler, bool highlightRisky, int normalIdx,
                                   float fontScaleOverride) {
    int const count = static_cast<int>(labels.size());
    if (count <= 0) return;

    auto const cs = mm::colors();
    auto const sm = mm::styleMetrics();
    float const gap = (mm::state().designStyle == 2) ? 2.0f : 3.0f;
    float const segW = (totalW - gap * static_cast<float>(count - 1)) / static_cast<float>(count);
    float const outerR = std::min(sm.segOuterRad, h * 0.48f);
    float const innerR = sm.segInnerRad;
    float const activeR = h * sm.pillActiveRad;

    for (int i = 0; i < count; i++) {
        bool const sel = (i == selectedIdx);
        bool const isRiskySel = sel && highlightRisky && (normalIdx >= 0 && i != normalIdx);

        float const rTL = sel ? activeR : (i == 0 ? outerR : innerR);
        float const rBL = sel ? activeR : (i == 0 ? outerR : innerR);
        float const rTR = sel ? activeR : (i == count - 1 ? outerR : innerR);
        float const rBR = sel ? activeR : (i == count - 1 ? outerR : innerR);

        // Выбранный сегмент получает яркий контрастный акцент (primary / error)
        ccColor3B const fillCol = sel
            ? (isRiskySel ? cs.errorContainer : cs.primary)
            : cs.surfaceContainerHigh;
        ccColor3B const borderCol = sel
            ? (isRiskySel ? cs.error : cs.primary)
            : cs.outlineVariant;
        ccColor3B const txtCol = sel
            ? (isRiskySel ? cs.onErrorContainer : cs.onPrimary)
            : cs.onSurfaceVariant;

        auto node = CCNode::create();
        node->setContentSize({segW, h});
        auto d = CCDrawNode::create();
        drawAsymRoundRect(d, ccp(0.f, 0.f), CCSize(segW, h), rTL, rTR, rBR, rBL,
                          P(fillCol, 1.0f), sel ? 1.05f : sm.borderW, P(borderCol, sel ? 0.95f : sm.borderAlpha));
        node->addChild(d, 1);

        auto lbl = CCLabelBMFont::create(labels[i].c_str(), "chatFont.fnt");
        float const fScale = (fontScaleOverride > 0.f) ? fontScaleOverride : (count >= 6 ? 0.60f : 0.62f);
        lbl->setScale(fScale);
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

    float const initVal = std::clamp(getter ? getter() : minV, minV, maxV);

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
    tr.displaySpring.snap(initVal);
    tr.activeSpring.snap(0.f);
    tr.lastAppliedVal = isInt ? std::round(initVal) : initVal;
    tr.dirty = true;

    this->refreshSliderVisual(tr);
    m_sliders.push_back(std::move(tr));
}

void ModMenuPopup::refreshSliderVisual(SliderTrack& sl) {
    if (!sl.drawNode || !sl.valLabel) return;
    sl.drawNode->clear();

    auto const cs = mm::colors();
    auto const sm = mm::styleMetrics();

    // Движение ползунка всегда использует непрерывное плавное значение пружины (без шаговых рывков)
    float const smoothVal = std::clamp(sl.displaySpring.value, sl.minVal, sl.maxVal);
    float const t = (smoothVal - sl.minVal) / std::max(0.0001f, sl.maxVal - sl.minVal);
    float const x = sl.rect.origin.x;
    float const cy = sl.rect.origin.y + 8.f;
    float const w = sl.rect.size.width;
    float const kx = x + w * t;
    float const act = std::clamp(sl.activeSpring.value, 0.f, 1.2f);

    float const gap = 4.6f + 0.8f * act;

    float const waveEnd = kx - gap;
    if (waveEnd - x > 2.5f) {
        float const amp = sm.waveAmpBase + sm.waveAmpActive * act;
        float const halfThick = 2.0f + 0.35f * act;
        drawWavyLine(sl.drawNode, x + 2.f, waveEnd, cy, amp, 18.f, m_wavePhase, halfThick, P(cs.primary, 1.0f));
    }

    float const rightStart = kx + gap;
    float const rightEnd = x + w;
    if (rightEnd - rightStart > 3.0f) {
        float const trackRad = (mm::state().designStyle == 2) ? 1.5f : 2.3f;
        drawRoundRect(sl.drawNode, ccp(rightStart, cy - 2.3f), CCSize(rightEnd - rightStart, 4.6f), trackRad,
                      P(cs.surfaceContainerHighest, 1.0f));
        if (rightEnd - rightStart > 8.f) {
            drawSmoothCircle(sl.drawNode, ccp(rightEnd - 3.0f, cy), 1.6f, P(cs.primary, 0.85f), 12);
        }
    }

    float const handleW = std::max(2.8f, 3.8f - 0.6f * act);
    float const handleH = 14.5f + 3.2f * act;
    float const handleRad = (mm::state().designStyle == 2) ? 1.2f : (handleW * 0.5f);
    drawRoundRect(sl.drawNode, ccp(kx - handleW * 0.5f, cy - handleH * 0.5f),
                  CCSize(handleW, handleH), handleRad, P(cs.primary, 1.0f));

    // Округление применяется только к отображаемому числу (и итоговому int-значению)
    float const shownVal = std::round(smoothVal);
    if (sl.dirty || std::abs(shownVal - sl.lastLabelVal) > 0.05f) {
        sl.dirty = false;
        sl.lastLabelVal = shownVal;
        std::string txt = fmt::format("{:.0f}{}", shownVal, sl.suffix);
        sl.valLabel->setString(txt.c_str());
        sl.valLabel->setColor(cs.onPrimaryContainer);

        if (sl.valPillDraw) {
            sl.valPillDraw->clear();
            float const txtW = sl.valLabel->getContentSize().width * sl.valLabel->getScale();
            float const pillW = std::max(26.f, txtW + 10.f);
            float const pillH = 13.f;
            float const pillX = x + w - pillW;
            float const pillY = cy + 11.f - pillH * 0.5f;
            drawRoundRect(sl.valPillDraw, ccp(pillX, pillY), CCSize(pillW, pillH), pillH * sm.pillActiveRad,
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
        auto const sm = mm::styleMetrics();
        m_palettePreviewDraw->clear();
        drawRoundRect(m_palettePreviewDraw, ccp(312.f, 58.f), CCSize(134.f, 34.f), sm.segOuterRad * 0.8f,
                      P(cs.surfaceContainer, 1.0f), sm.borderW, P(cs.outlineVariant, sm.borderAlpha));
        drawRoundRect(m_palettePreviewDraw, ccp(319.f, 64.f), CCSize(120.f, 22.f), 22.f * sm.pillActiveRad,
                      P(cs.primary, 1.0f));
        m_palettePreviewLbl->setColor(cs.onPrimary);
    }
}

void ModMenuPopup::animatePress(CCNode* target) {
    if (!target) return;
    auto const sm = mm::styleMetrics();
    int const style = mm::state().designStyle;
    target->stopAllActions();
    target->setScale(1.f);
    if (style == 2) {
        target->runAction(CCSequence::create(
            CCScaleTo::create(0.035f, sm.pressDip),
            CCEaseExponentialOut::create(CCScaleTo::create(0.08f, 1.0f)),
            nullptr
        ));
    } else {
        target->runAction(CCSequence::create(
            CCEaseSineOut::create(CCScaleTo::create(0.045f, sm.pressDip)),
            CCEaseBackOut::create(CCScaleTo::create(0.13f, 1.0f)),
            nullptr
        ));
    }
}

void ModMenuPopup::rebuildContent(bool animateTransition) {
    this->commitAllSliders();
    m_contentVisuals->removeAllChildren();
    m_mainCardsMenu->removeAllChildren();
    m_sliders.clear();
    m_switches.clear();
    m_hasPalette = false;
    m_previewBtnRoot = nullptr;
    m_previewBtnBg = nullptr;
    m_previewBtnLbl = nullptr;
    m_palettePreviewDraw = nullptr;
    m_palettePreviewLbl = nullptr;
    m_stretchPreviewDraw = nullptr;
    m_stretchPreviewLbl = nullptr;

    this->redrawFrame();
    this->redrawTopBar();
    this->redrawTabSlider();

    auto const cs = mm::colors();
    auto const sm = mm::styleMetrics();

    float const padX  = sm.padX;
    float const gapX  = sm.colGap;
    float const fullW = WIN_W - padX * 2.f;
    float const boxW  = (fullW - gapX) * 0.5f;
    float const col0X = padX;
    float const col1X = padX + boxW + gapX;
    float const topY  = WIN_H - TOP_BAR_H - 6.f; // 259.f
    float const hdrH  = sm.cardHeaderH;

    if (m_currentTab == 0) {
        // ==================== PLAYER ====================
        float const rowH = 31.f;
        float const topBoxH = hdrH + 2.f * rowH + 6.f;

        this->drawSectionBox(m_contentVisuals, col0X, topY, boxW, topBoxH, "Movement");
        this->addModuleRow(col0X, topY - hdrH,        boxW, rowH, mm::F::Noclip, SubPage::None, true);
        this->addModuleRow(col0X, topY - hdrH - rowH, boxW, rowH, mm::F::Jump,   SubPage::None, false);

        this->drawSectionBox(m_contentVisuals, col1X, topY, boxW, topBoxH, "Protection");
        this->addModuleRow(col1X, topY - hdrH,        boxW, rowH, mm::F::Safe,     SubPage::None, true);
        this->addModuleRow(col1X, topY - hdrH - rowH, boxW, rowH, mm::F::AutoSafe, SubPage::None, false);

        float const spTop = topY - topBoxH - sm.cardGapY;
        float const spH = spTop - 48.f;
        this->drawSectionBox(m_contentVisuals, col0X, spTop, fullW, spH, "Speedhack Multiplier");

        bool const spdCustom = (mm::state().speedIdx != 3);
        std::string spdStatus = fmt::format("x{} {}", mm::SPEEDS[mm::state().speedIdx], spdCustom ? "(Active)" : "(Normal)");
        auto spdLbl = CCLabelBMFont::create(spdStatus.c_str(), "chatFont.fnt");
        spdLbl->setScale(0.60f);
        spdLbl->setAnchorPoint({1.f, 0.5f});
        spdLbl->setPosition({col0X + fullW - sm.innerPad, spTop - hdrH * 0.5f});
        spdLbl->setColor(spdCustom ? cs.error : cs.onSurfaceVariant);
        m_contentVisuals->addChild(spdLbl, 4);

        std::vector<std::string> speedLabels;
        speedLabels.reserve(mm::SPEEDS.size());
        for (float v : mm::SPEEDS) speedLabels.push_back(fmt::format("x{}", v));

        this->addSegmentedRow(m_contentVisuals, m_mainCardsMenu,
                              col0X + sm.innerPad, spTop - hdrH - 29.f, fullW - sm.innerPad * 2.f, 30.f,
                              speedLabels, mm::state().speedIdx,
                              menu_selector(ModMenuPopup::onSpeedPill), true, 3);

        auto hintLbl = CCLabelBMFont::create("Applies only inside levels  •  Auto-resets to x1 on exit", "chatFont.fnt");
        hintLbl->setScale(0.56f);
        hintLbl->setColor(cs.onSurfaceVariant);
        hintLbl->setPosition({WIN_W * 0.5f, spTop - spH + 17.f});
        m_contentVisuals->addChild(hintLbl, 4);
    }
    else if (m_currentTab == 1) {
        // ==================== LEVEL ====================
        float const rowH = 33.f;
        float const topBoxH = hdrH + 3.f * rowH + 8.f;

        this->drawSectionBox(m_contentVisuals, col0X, topY, boxW, topBoxH, "Level & Physics");
        this->addModuleRow(col0X, topY - hdrH,            boxW, rowH, mm::F::TpsBypass, SubPage::None, true);
        this->addModuleRow(col0X, topY - hdrH - rowH,     boxW, rowH, mm::F::Hitboxes,  SubPage::None, true);
        this->addModuleRow(col0X, topY - hdrH - rowH * 2, boxW, rowH, mm::F::NoDeath,   SubPage::None, false);

        this->drawSectionBox(m_contentVisuals, col1X, topY, boxW, topBoxH, "Custom Physics TPS");

        auto infoLbl = CCLabelBMFont::create("Physics ticks per second (60 – 2400)", "chatFont.fnt");
        infoLbl->setScale(0.58f);
        infoLbl->setColor(cs.onSurfaceVariant);
        infoLbl->setPosition({col1X + boxW * 0.5f, topY - hdrH - 13.f});
        m_contentVisuals->addChild(infoLbl, 4);

        auto input = geode::TextInput::create(164.f, "e.g. 240", "chatFont.fnt");
        input->setCommonFilter(geode::CommonFilter::Uint);
        input->setMaxCharCount(4);
        input->setString(fmt::format("{}", mm::state().customTps));
        input->setPosition({col1X + boxW * 0.5f, topY - hdrH - 44.f});
        input->setCallback([](std::string const& str) {
            if (str.empty()) return;
            if (auto res = geode::utils::numFromString<int>(str)) {
                mm::state().customTps = std::clamp(res.unwrap(), 60, 2400);
                mm::saveAll();
            }
        });
        m_contentVisuals->addChild(input, 15);

        constexpr int PRESETS[4] = {60, 120, 240, 360};
        int selPreset = -1;
        for (int i = 0; i < 4; i++) {
            if (mm::state().customTps == PRESETS[i]) selPreset = i;
        }
        this->addSegmentedRow(m_contentVisuals, m_mainCardsMenu,
                              col1X + sm.innerPad, topY - topBoxH + 22.f, boxW - sm.innerPad * 2.f, 24.f,
                              {"60", "120", "240", "360"}, selPreset,
                              menu_selector(ModMenuPopup::onTpsPreset));

        float const botTop = topY - topBoxH - sm.cardGapY;
        float const botH = botTop - 48.f;
        this->drawSectionBox(m_contentVisuals, col0X, botTop, fullW, botH, "Physics & Safety Status");

        std::string stLine = fmt::format(
            "Target TPS: {}   •   Bypass: {}   •   Protection: {}",
            mm::state().customTps,
            mm::on(mm::F::TpsBypass) ? "ON" : "OFF",
            mm::safeActive() ? "Safe Active" : "Standard"
        );
        auto stLbl = CCLabelBMFont::create(stLine.c_str(), "chatFont.fnt");
        stLbl->setScale(0.62f);
        stLbl->setColor(cs.onSurface);
        stLbl->setPosition({WIN_W * 0.5f, botTop - hdrH - (botH - hdrH) * 0.5f});
        m_contentVisuals->addChild(stLbl, 4);
    }
    else if (m_currentTab == 2) {
        // ==================== VISUALS ====================
        float const rowH = 29.f;
        float const cardH = hdrH + 5.f * rowH + 5.f; // 173.f -> yBot = 86

        this->drawSectionBox(m_contentVisuals, col0X, topY, boxW, cardH, "Interface & Display");
        this->addModuleRow(col0X, topY - hdrH,            boxW, rowH, mm::F::Overlay,       SubPage::Overlay, true);
        this->addModuleRow(col0X, topY - hdrH - rowH,     boxW, rowH, mm::F::StretchScreen, SubPage::Stretch, true);
        this->addModuleRow(col0X, topY - hdrH - rowH * 2, boxW, rowH, mm::F::ShowFPS,       SubPage::None,    true);
        this->addModuleRow(col0X, topY - hdrH - rowH * 3, boxW, rowH, mm::F::HideAttempts,  SubPage::None,    true);
        this->addModuleRow(col0X, topY - hdrH - rowH * 4, boxW, rowH, mm::F::UnlockAll,     SubPage::None,    false);

        this->drawSectionBox(m_contentVisuals, col1X, topY, boxW, cardH, "World & FX");
        this->addModuleRow(col1X, topY - hdrH,            boxW, rowH, mm::F::NoShake,     SubPage::None, true);
        this->addModuleRow(col1X, topY - hdrH - rowH,     boxW, rowH, mm::F::NoMirror,    SubPage::None, true);
        this->addModuleRow(col1X, topY - hdrH - rowH * 2, boxW, rowH, mm::F::HidePlayer,  SubPage::None, true);
        this->addModuleRow(col1X, topY - hdrH - rowH * 3, boxW, rowH, mm::F::RainbowIcon, SubPage::None, true);
        this->addModuleRow(col1X, topY - hdrH - rowH * 4, boxW, rowH, mm::F::RainbowBG,   SubPage::None, false);

        // Две быстрые кнопки настроек под колонками: Overlay HUD и Stretch Screen
        float const btnH = 27.f;
        float const btnY = (topY - cardH + 46.f) * 0.5f;
        float const btnRad = btnH * sm.pillActiveRad;

        {
            auto oNode = CCNode::create();
            oNode->setContentSize({boxW, btnH});
            auto oDraw = CCDrawNode::create();
            drawRoundRect(oDraw, ccp(0.f, 0.f), CCSize(boxW, btnH), btnRad,
                          P(cs.primaryContainer, 1.0f), sm.borderW, P(cs.primary, 0.55f));
            oNode->addChild(oDraw, 1);

            auto oLbl = CCLabelBMFont::create("Overlay HUD Settings...", "chatFont.fnt");
            oLbl->setScale(0.62f);
            oLbl->setColor(cs.onPrimaryContainer);
            oLbl->setPosition({boxW * 0.5f, btnH * 0.5f});
            oNode->addChild(oLbl, 2);

            auto oBtn = CCMenuItemSpriteExtra::create(oNode, this, menu_selector(ModMenuPopup::onOpenSubPage));
            oBtn->m_scaleMultiplier = 1.03f;
            oBtn->setTag(static_cast<int>(SubPage::Overlay));
            oBtn->setPosition({col0X + boxW * 0.5f, btnY});
            m_mainCardsMenu->addChild(oBtn);
        }

        {
            auto sNode = CCNode::create();
            sNode->setContentSize({boxW, btnH});
            auto sDraw = CCDrawNode::create();
            bool const stOn = mm::on(mm::F::StretchScreen);
            drawRoundRect(sDraw, ccp(0.f, 0.f), CCSize(boxW, btnH), btnRad,
                          P(stOn ? cs.primary : cs.primaryContainer, 1.0f),
                          sm.borderW, P(cs.primary, stOn ? 0.95f : 0.55f));
            sNode->addChild(sDraw, 1);

            std::string sTxt = stOn
                ? fmt::format("Stretch Screen ({:.0f}% x {:.0f}%)", mm::state().stretchX * 100.f, mm::state().stretchY * 100.f)
                : "Stretch Screen Settings...";
            auto sLbl = CCLabelBMFont::create(sTxt.c_str(), "chatFont.fnt");
            sLbl->setScale(0.60f);
            sLbl->setColor(stOn ? cs.onPrimary : cs.onPrimaryContainer);
            sLbl->setPosition({boxW * 0.5f, btnH * 0.5f});
            sNode->addChild(sLbl, 2);

            auto sBtn = CCMenuItemSpriteExtra::create(sNode, this, menu_selector(ModMenuPopup::onOpenSubPage));
            sBtn->m_scaleMultiplier = 1.03f;
            sBtn->setTag(static_cast<int>(SubPage::Stretch));
            sBtn->setPosition({col1X + boxW * 0.5f, btnY});
            m_mainCardsMenu->addChild(sBtn);
        }
    }
    else if (m_currentTab == 3) {
        // ==================== THEMES ====================
        float const topBoxH = 60.f;

        this->drawSectionBox(m_contentVisuals, col0X, topY, boxW, topBoxH, "Background Media");
        this->addModuleRow(col0X, topY - hdrH, boxW, 33.f, mm::F::CustomWallpaper, SubPage::Wallpaper, false);

        this->drawSectionBox(m_contentVisuals, col1X, topY, boxW, topBoxH, "Window Shape");
        this->addSliderControl(m_contentVisuals, col1X + sm.innerPad, topY - 46.f, boxW - sm.innerPad * 2.f,
                               "Corner Radius", " px", 10.f, 28.f, true,
                               [] { return mm::state().menuRadius; },
                               [this](float v) {
                                   mm::state().menuRadius = v;
                                   this->redrawFrame();
                               });

        float const palTop = topY - topBoxH - sm.cardGapY;
        float const palH = palTop - 48.f;
        this->drawSectionBox(m_contentVisuals, col0X, palTop, fullW, palH, "Color Themes");

        {
            auto eNode = CCNode::create();
            eNode->setContentSize({96.f, 18.f});
            auto eDraw = CCDrawNode::create();
            drawRoundRect(eDraw, ccp(0.f, 0.f), CCSize(96.f, 18.f), 18.f * sm.pillActiveRad,
                          P(cs.primaryContainer, 1.0f), 0.8f, P(cs.primary, 0.65f));
            eNode->addChild(eDraw, 1);

            auto eLbl = CCLabelBMFont::create("Custom Palette", "chatFont.fnt");
            eLbl->setScale(0.54f);
            eLbl->setColor(cs.onPrimaryContainer);
            eLbl->setPosition({48.f, 9.f});
            eNode->addChild(eLbl, 2);

            auto eBtn = CCMenuItemSpriteExtra::create(eNode, this, menu_selector(ModMenuPopup::onOpenSubPage));
            eBtn->m_scaleMultiplier = 1.04f;
            eBtn->setTag(static_cast<int>(SubPage::Palette));
            eBtn->setPosition({col0X + fullW - sm.innerPad - 48.f, palTop - hdrH * 0.5f});
            m_mainCardsMenu->addChild(eBtn);
        }

        float const cardGapX = sm.colGap * 0.8f;
        float const cardW = (fullW - sm.innerPad * 2.f - cardGapX) * 0.5f;
        float const cardH = 24.f;
        float const gapY = 4.f;
        float const startY = palTop - hdrH - 7.f - cardH;

        for (int i = 0; i < 8; i++) {
            int const col = i % 2;
            int const row = i / 2;
            float const cx = col0X + sm.innerPad + (col == 1 ? (cardW + cardGapX) : 0.f);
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

            float const r = sel ? (cardH * sm.pillActiveRad) : std::min(sm.segOuterRad * 0.65f, 8.f);
            drawRoundRect(d, ccp(0.f, 0.f), CCSize(cardW, cardH), r,
                          P(sel ? cs.primaryContainer : cs.surfaceContainerHigh, 1.0f),
                          sel ? 1.15f : sm.borderW, P(sel ? cs.primary : cs.outlineVariant, sel ? 0.95f : sm.borderAlpha));

            drawSmoothCircle(d, ccp(cardW - 38.f, cardH * 0.5f), 5.3f, P(swSurf, 1.f), 18);
            drawSmoothCircle(d, ccp(cardW - 26.f, cardH * 0.5f), 5.3f, P(swCard, 1.f), 18);
            drawSmoothCircle(d, ccp(cardW - 14.f, cardH * 0.5f), 6.0f, P(swPrim, 1.f), 20);

            if (sel) {
                drawCheckmark(d, ccp(13.f, cardH * 0.5f), 1.05f, 0.9f, P(cs.onPrimaryContainer, 1.f));
            }
            node->addChild(d, 1);

            auto lbl = CCLabelBMFont::create(mm::THEMES[i].name, "chatFont.fnt");
            lbl->setScale(0.60f);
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
        float const visH = hdrH + 60.f + 5.f;
        this->drawSectionBox(m_contentVisuals, col0X, topY, boxW, visH, "Menu Button");
        this->addModuleRow(col0X, topY - hdrH,        boxW, 30.f, mm::F::BtnHideInGame,  SubPage::None, true);
        this->addModuleRow(col0X, topY - hdrH - 30.f, boxW, 30.f, mm::F::BtnShowInPause, SubPage::None, false);

        float const styleTop = topY - visH - sm.cardGapY;
        float const styleH = hdrH + 34.f;
        this->drawSectionBox(m_contentVisuals, col0X, styleTop, boxW, styleH, "Design Style");
        this->addSegmentedRow(m_contentVisuals, m_mainCardsMenu,
                              col0X + sm.innerPad, styleTop - hdrH - 17.f, boxW - sm.innerPad * 2.f, 24.f,
                              {"Expressive", "Balanced", "Standalone"}, mm::state().designStyle,
                              menu_selector(ModMenuPopup::onDesignStyleSelect), false, -1, 0.55f);

        float const partTop = styleTop - styleH - sm.cardGapY;
        float const partH = std::max(46.f, partTop - 48.f);
        this->drawSectionBox(m_contentVisuals, col0X, partTop, boxW, partH, "Menu Particles");
        this->addSegmentedRow(m_contentVisuals, m_mainCardsMenu,
                              col0X + sm.innerPad, partTop - hdrH - (partH - hdrH) * 0.5f, boxW - sm.innerPad * 2.f, 22.f,
                              {"Off", "Snow", "Leaves", "Sakura"}, mm::state().particleType,
                              menu_selector(ModMenuPopup::onParticleSelect), false, -1, 0.56f);

        // Правая колонка: 3 плавных слайдера кнопки + живое превью
        float const slBoxH = hdrH + 104.f;
        this->drawSectionBox(m_contentVisuals, col1X, topY, boxW, slBoxH, "Button Style");
        this->addSliderControl(m_contentVisuals, col1X + sm.innerPad, topY - hdrH - 22.f, boxW - sm.innerPad * 2.f,
                               "Button Size", "%", 55.f, 150.f, true,
                               [] { return mm::state().btnScale * 100.f; },
                               [this](float v) {
                                   mm::state().btnScale = v / 100.f;
                                   this->redrawMenuButtonPreview();
                               });

        this->addSliderControl(m_contentVisuals, col1X + sm.innerPad, topY - hdrH - 54.f, boxW - sm.innerPad * 2.f,
                               "Opacity", "%", 20.f, 100.f, true,
                               [] { return mm::state().btnOpacity * 100.f; },
                               [this](float v) {
                                   mm::state().btnOpacity = v / 100.f;
                                   this->redrawMenuButtonPreview();
                               });

        this->addSliderControl(m_contentVisuals, col1X + sm.innerPad, topY - hdrH - 86.f, boxW - sm.innerPad * 2.f,
                               "Corner Radius", " px", 0.f, 18.f, true,
                               [] { return mm::state().btnRadius; },
                               [this](float v) {
                                   mm::state().btnRadius = v;
                                   this->redrawMenuButtonPreview();
                               });

        float const prevTop = topY - slBoxH - sm.cardGapY;
        float const prevH = std::max(54.f, prevTop - 48.f);
        this->drawSectionBox(m_contentVisuals, col1X, prevTop, boxW, prevH, "Live Button Preview");

        auto grid = CCDrawNode::create();
        float const prevMidY = prevTop - hdrH - (prevH - hdrH) * 0.5f;
        for (int gx = 0; gx < 7; gx++) {
            for (int gy = 0; gy < 2; gy++) {
                drawSmoothCircle(grid, ccp(col1X + 32.f + gx * 25.f, prevMidY + (gy == 0 ? 11.f : -11.f)),
                                 1.1f, P(cs.outlineVariant, 0.55f), 8);
            }
        }
        m_contentVisuals->addChild(grid, 2);

        m_previewBtnRoot = CCNode::create();
        m_previewBtnRoot->ignoreAnchorPointForPosition(false);
        m_previewBtnRoot->setAnchorPoint({0.5f, 0.5f});
        m_previewBtnRoot->setContentSize({40.f, 40.f});
        m_previewBtnRoot->setPosition({col1X + boxW * 0.5f, prevMidY});

        m_previewBtnBg = CCDrawNode::create();
        m_previewBtnRoot->addChild(m_previewBtnBg, 1);

        m_previewBtnLbl = CCLabelBMFont::create("N", "bigFont.fnt");
        m_previewBtnLbl->setScale(0.50f);
        m_previewBtnLbl->setPosition({20.f, 21.f});
        m_previewBtnRoot->addChild(m_previewBtnLbl, 2);

        m_contentVisuals->addChild(m_previewBtnRoot, 8);
        this->redrawMenuButtonPreview();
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
    this->commitAllSliders();
    m_subVisuals->removeAllChildren();
    m_subMenu->removeAllChildren();

    bool const open = (m_subPage != SubPage::None);
    m_mainCardsMenu->setEnabled(!open);
    m_subMenu->setEnabled(open);
    if (!open) {
        this->redrawTopBar();
        return;
    }

    m_sliders.clear();
    m_hasPalette = false;
    m_palettePreviewDraw = nullptr;
    m_palettePreviewLbl = nullptr;
    m_stretchPreviewDraw = nullptr;
    m_stretchPreviewLbl = nullptr;
    m_wallpaperStatusLbl = nullptr;
    m_logsStatusLbl = nullptr;

    this->redrawTopBar();

    auto const cs = mm::colors();
    auto const sm = mm::styleMetrics();

    float const shX = sm.padX;
    float const shY = 48.f;
    float const shW = WIN_W - sm.padX * 2.f;
    float const shH = WIN_H - TOP_BAR_H - 54.f; // 211.f
    float const shRad = mm::effectiveCardRadius();
    float const sheetAlpha = (m_subPage == SubPage::Wallpaper && wallpaperVisibleNow()) ? 0.84f : 1.0f;

    auto d = CCDrawNode::create();
    drawRoundRect(d, ccp(shX - 2.f, shY - 2.f), CCSize(shW + 4.f, shH + 4.f), shRad + 2.f, P({0, 0, 0}, 0.28f));
    drawRoundRect(d, ccp(shX, shY), CCSize(shW, shH), shRad,
                  P(cs.surfaceContainerLow, sheetAlpha), sm.borderW, P(cs.primary, 0.60f));
    drawRoundRect(d, ccp(WIN_W * 0.5f - 18.f, shY + shH - 8.f), CCSize(36.f, 3.4f), 1.7f, P(cs.outlineVariant, 0.9f));
    d->drawSegment(ccp(shX + 12.f, shY + shH - 38.f), ccp(shX + shW - 12.f, shY + shH - 38.f),
                   0.55f, P(cs.outlineVariant, sm.borderAlpha));
    m_subVisuals->addChild(d, 1);

    // Кнопка < Back
    auto backNode = CCNode::create();
    backNode->setContentSize({64.f, 24.f});
    auto backDraw = CCDrawNode::create();
    drawRoundRect(backDraw, ccp(0.f, 0.f), CCSize(64.f, 24.f), 24.f * sm.pillActiveRad,
                  P(cs.primaryContainer, 1.0f), sm.borderW, P(cs.primary, 0.60f));
    backNode->addChild(backDraw, 1);
    auto backLbl = CCLabelBMFont::create("< Back", "chatFont.fnt");
    backLbl->setScale(0.64f);
    backLbl->setColor(cs.onPrimaryContainer);
    backLbl->setPosition({32.f, 12.f});
    backNode->addChild(backLbl, 2);

    auto backBtn = CCMenuItemSpriteExtra::create(backNode, this, menu_selector(ModMenuPopup::onCloseSub));
    backBtn->m_scaleMultiplier = 1.04f;
    backBtn->setPosition({shX + 44.f, shY + shH - 22.f});
    m_subMenu->addChild(backBtn);

    if (m_subPage == SubPage::Stretch) {
        // ==================== STRETCH SCREEN SUB-SHEET ====================
        auto hdr = CCLabelBMFont::create("Stretch Screen", "chatFont.fnt");
        hdr->setScale(0.74f);
        hdr->setColor(cs.onSurface);
        hdr->setPosition({WIN_W * 0.5f + 22.f, shY + shH - 22.f});
        m_subVisuals->addChild(hdr, 2);

        bool const stOn = mm::on(mm::F::StretchScreen);
        float const btnRad = 26.f * sm.pillActiveRad;

        // Вкл/Выкл Stretch Screen
        {
            auto tNode = CCNode::create();
            tNode->setContentSize({148.f, 26.f});
            auto tDraw = CCDrawNode::create();
            drawRoundRect(tDraw, ccp(0.f, 0.f), CCSize(148.f, 26.f), btnRad,
                          P(stOn ? cs.primary : cs.surfaceContainerHigh, 1.0f),
                          sm.borderW, P(stOn ? cs.primary : cs.outlineVariant, 0.9f));
            tNode->addChild(tDraw, 1);
            auto tLbl = CCLabelBMFont::create(stOn ? "Stretch Screen: ON" : "Stretch Screen: OFF", "chatFont.fnt");
            tLbl->setScale(0.62f);
            tLbl->setColor(stOn ? cs.onPrimary : cs.onSurface);
            tLbl->setPosition({74.f, 13.f});
            tNode->addChild(tLbl, 2);

            auto tBtn = CCMenuItemSpriteExtra::create(tNode, this, menu_selector(ModMenuPopup::onToggle));
            tBtn->m_scaleMultiplier = 1.03f;
            tBtn->setTag(static_cast<int>(mm::F::StretchScreen));
            tBtn->setPosition({106.f, shY + 148.f});
            m_subMenu->addChild(tBtn);
        }

        // Кнопка Reset to Default (100% / 100%)
        {
            auto rNode = CCNode::create();
            rNode->setContentSize({124.f, 26.f});
            auto rDraw = CCDrawNode::create();
            drawRoundRect(rDraw, ccp(0.f, 0.f), CCSize(124.f, 26.f), btnRad,
                          P(cs.errorContainer, 1.0f), sm.borderW, P(cs.error, 0.70f));
            rNode->addChild(rDraw, 1);
            auto rLbl = CCLabelBMFont::create("Reset (100%)", "chatFont.fnt");
            rLbl->setScale(0.62f);
            rLbl->setColor(cs.onErrorContainer);
            rLbl->setPosition({62.f, 13.f});
            rNode->addChild(rLbl, 2);

            auto rBtn = CCMenuItemSpriteExtra::create(rNode, this, menu_selector(ModMenuPopup::onStretchReset));
            rBtn->m_scaleMultiplier = 1.03f;
            rBtn->setPosition({254.f, shY + 148.f});
            m_subMenu->addChild(rBtn);
        }

        // Плавный ползунок Horizontal Stretch (X: 50% .. 175%)
        this->addSliderControl(m_subVisuals, 32.f, shY + 106.f, 286.f,
                               "Horizontal Stretch (X)", "%", 50.f, 175.f, false,
                               [] { return mm::state().stretchX * 100.f; },
                               [this](float v) {
                                   mm::state().stretchX = std::clamp(v / 100.f, 0.50f, 1.75f);
                                   mm::applyStretchScreen(CCDirector::get()->getRunningScene());
                                   this->syncMainLayerTransform();
                                   this->redrawStretchPreview();
                               });

        // Плавный ползунок Vertical Stretch (Y: 50% .. 175%)
        this->addSliderControl(m_subVisuals, 32.f, shY + 66.f, 286.f,
                               "Vertical Stretch (Y)", "%", 50.f, 175.f, false,
                               [] { return mm::state().stretchY * 100.f; },
                               [this](float v) {
                                   mm::state().stretchY = std::clamp(v / 100.f, 0.50f, 1.75f);
                                   mm::applyStretchScreen(CCDirector::get()->getRunningScene());
                                   this->syncMainLayerTransform();
                                   this->redrawStretchPreview();
                               });

        // Живое превью пропорций справа
        m_stretchPreviewDraw = CCDrawNode::create();
        m_subVisuals->addChild(m_stretchPreviewDraw, 2);
        m_stretchPreviewLbl = CCLabelBMFont::create("1.00x : 1.00x", "chatFont.fnt");
        m_stretchPreviewLbl->setScale(0.58f);
        m_stretchPreviewLbl->setPosition({389.f, 114.f});
        m_subVisuals->addChild(m_stretchPreviewLbl, 4);
        this->redrawStretchPreview();

        // Быстрые пресеты соотношения сторон
        int selPreset = -1;
        if (std::abs(mm::state().stretchX - 1.33f) < 0.02f && std::abs(mm::state().stretchY - 1.00f) < 0.02f) selPreset = 0;
        else if (std::abs(mm::state().stretchX - 1.00f) < 0.02f && std::abs(mm::state().stretchY - 1.00f) < 0.02f) selPreset = 1;
        else if (std::abs(mm::state().stretchX - 1.50f) < 0.02f && std::abs(mm::state().stretchY - 1.00f) < 0.02f) selPreset = 2;
        else if (std::abs(mm::state().stretchX - 1.00f) < 0.02f && std::abs(mm::state().stretchY - 1.33f) < 0.02f) selPreset = 3;

        this->addSegmentedRow(m_subVisuals, m_subMenu,
                              32.f, shY + 26.f, WIN_W - 64.f, 24.f,
                              {"4:3 Wide", "Normal", "Ultra Wide", "Tall"},
                              selPreset,
                              menu_selector(ModMenuPopup::onStretchPreset));
    }
    else if (m_subPage == SubPage::Wallpaper) {
        auto hdr = CCLabelBMFont::create("Wallpaper & GIF Importer", "chatFont.fnt");
        hdr->setScale(0.74f);
        hdr->setColor(cs.onSurface);
        hdr->setPosition({WIN_W * 0.5f + 22.f, shY + shH - 22.f});
        m_subVisuals->addChild(hdr, 2);

        float const btnRad = 30.f * sm.pillActiveRad;
        {
            auto impNode = CCNode::create();
            impNode->setContentSize({200.f, 30.f});
            auto impDraw = CCDrawNode::create();
            drawRoundRect(impDraw, ccp(0.f, 0.f), CCSize(200.f, 30.f), btnRad, P(cs.primary, 1.0f));
            impNode->addChild(impDraw, 1);
            auto impLbl = CCLabelBMFont::create("Import Image / GIF...", "chatFont.fnt");
            impLbl->setScale(0.66f);
            impLbl->setColor(cs.onPrimary);
            impLbl->setPosition({100.f, 15.f});
            impNode->addChild(impLbl, 2);

            auto impBtn = CCMenuItemSpriteExtra::create(impNode, this, menu_selector(ModMenuPopup::onImportWallpaper));
            impBtn->m_scaleMultiplier = 1.03f;
            impBtn->setPosition({134.f, shY + 146.f});
            m_subMenu->addChild(impBtn);
        }

        {
            auto clrNode = CCNode::create();
            clrNode->setContentSize({188.f, 30.f});
            auto clrDraw = CCDrawNode::create();
            drawRoundRect(clrDraw, ccp(0.f, 0.f), CCSize(188.f, 30.f), btnRad,
                          P(cs.errorContainer, 1.0f), sm.borderW, P(cs.error, 0.65f));
            clrNode->addChild(clrDraw, 1);
            auto clrLbl = CCLabelBMFont::create("Clear Wallpaper", "chatFont.fnt");
            clrLbl->setScale(0.66f);
            clrLbl->setColor(cs.onErrorContainer);
            clrLbl->setPosition({94.f, 15.f});
            clrNode->addChild(clrLbl, 2);

            auto clrBtn = CCMenuItemSpriteExtra::create(clrNode, this, menu_selector(ModMenuPopup::onClearWallpaper));
            clrBtn->m_scaleMultiplier = 1.03f;
            clrBtn->setPosition({350.f, shY + 146.f});
            m_subMenu->addChild(clrBtn);
        }

        auto qTitle = CCLabelBMFont::create("GIF Decode Quality (Memory & FPS)", "chatFont.fnt");
        qTitle->setScale(0.60f);
        qTitle->setAnchorPoint({0.f, 0.5f});
        qTitle->setColor(cs.onSurfaceVariant);
        qTitle->setPosition({34.f, shY + 114.f});
        m_subVisuals->addChild(qTitle, 2);

        this->addSegmentedRow(m_subVisuals, m_subMenu,
                              34.f, shY + 90.f, WIN_W - 68.f, 26.f,
                              {"360p (Fast)", "640p (Balanced)", "1080p (Full)"},
                              mm::state().gifQuality,
                              menu_selector(ModMenuPopup::onGifQualitySelect));

        this->addSliderControl(m_subVisuals, 34.f, shY + 42.f, WIN_W - 68.f,
                               "Wallpaper / GIF Opacity", "%", 15.f, 100.f, true,
                               [] { return mm::state().gifOpacity * 100.f; },
                               [](float v) { mm::state().gifOpacity = v / 100.f; });

        if (m_wallpaperStatus.empty()) {
            m_wallpaperStatus = mm::state().customBgPath.empty()
                ? "No wallpaper selected"
                : fmt::format("Loaded: {}", std::filesystem::path(mm::state().customBgPath).filename().string());
        }
        m_wallpaperStatusLbl = CCLabelBMFont::create(m_wallpaperStatus.c_str(), "chatFont.fnt");
        m_wallpaperStatusLbl->setScale(0.54f);
        m_wallpaperStatusLbl->setColor(cs.onSurfaceVariant);
        m_wallpaperStatusLbl->setPosition({WIN_W * 0.5f, shY + 14.f});
        m_subVisuals->addChild(m_wallpaperStatusLbl, 2);
    }
    else if (m_subPage == SubPage::Logs) {
        // ==================== CLIENT LOGS SUB-SHEET ====================
        auto hdr = CCLabelBMFont::create("Nightmare Client Logs", "chatFont.fnt");
        hdr->setScale(0.74f);
        hdr->setColor(cs.onSurface);
        hdr->setPosition({WIN_W * 0.5f + 22.f, shY + shH - 22.f});
        m_subVisuals->addChild(hdr, 2);

        float const btnRad = 26.f * sm.pillActiveRad;

        // 1. Copy Logs (копирует полный отчёт + хвост Geode лога в буфер обмена iPhone/Android)
        {
            auto cNode = CCNode::create();
            cNode->setContentSize({140.f, 26.f});
            auto cDraw = CCDrawNode::create();
            drawRoundRect(cDraw, ccp(0.f, 0.f), CCSize(140.f, 26.f), btnRad, P(cs.primary, 1.0f));
            cNode->addChild(cDraw, 1);
            auto cLbl = CCLabelBMFont::create("Copy Logs", "chatFont.fnt");
            cLbl->setScale(0.64f);
            cLbl->setColor(cs.onPrimary);
            cLbl->setPosition({70.f, 13.f});
            cNode->addChild(cLbl, 2);

            auto cBtn = CCMenuItemSpriteExtra::create(cNode, this, menu_selector(ModMenuPopup::onCopyLogs));
            cBtn->m_scaleMultiplier = 1.03f;
            cBtn->setPosition({102.f, shY + 150.f});
            m_subMenu->addChild(cBtn);
        }

        // 2. Save .txt (сохраняет nightmare_logs.txt и открывает экспорт файла)
        {
            auto sNode = CCNode::create();
            sNode->setContentSize({140.f, 26.f});
            auto sDraw = CCDrawNode::create();
            drawRoundRect(sDraw, ccp(0.f, 0.f), CCSize(140.f, 26.f), btnRad,
                          P(cs.primaryContainer, 1.0f), sm.borderW, P(cs.primary, 0.70f));
            sNode->addChild(sDraw, 1);
            auto sLbl = CCLabelBMFont::create("Save .txt", "chatFont.fnt");
            sLbl->setScale(0.64f);
            sLbl->setColor(cs.onPrimaryContainer);
            sLbl->setPosition({70.f, 13.f});
            sNode->addChild(sLbl, 2);

            auto sBtn = CCMenuItemSpriteExtra::create(sNode, this, menu_selector(ModMenuPopup::onSaveLogs));
            sBtn->m_scaleMultiplier = 1.03f;
            sBtn->setPosition({252.f, shY + 150.f});
            m_subMenu->addChild(sBtn);
        }

        // 3. Clear
        {
            auto clNode = CCNode::create();
            clNode->setContentSize({110.f, 26.f});
            auto clDraw = CCDrawNode::create();
            drawRoundRect(clDraw, ccp(0.f, 0.f), CCSize(110.f, 26.f), btnRad,
                          P(cs.errorContainer, 1.0f), sm.borderW, P(cs.error, 0.70f));
            clNode->addChild(clDraw, 1);
            auto clLbl = CCLabelBMFont::create("Clear", "chatFont.fnt");
            clLbl->setScale(0.64f);
            clLbl->setColor(cs.onErrorContainer);
            clLbl->setPosition({55.f, 13.f});
            clNode->addChild(clLbl, 2);

            auto clBtn = CCMenuItemSpriteExtra::create(clNode, this, menu_selector(ModMenuPopup::onClearLogs));
            clBtn->m_scaleMultiplier = 1.03f;
            clBtn->setPosition({387.f, shY + 150.f});
            m_subMenu->addChild(clBtn);
        }

        // Консоль последних событий Nightmare Client
        float const boxX = 28.f;
        float const boxY = shY + 26.f;
        float const boxW = WIN_W - 56.f;
        float const boxH = 104.f;
        auto boxDraw = CCDrawNode::create();
        drawRoundRect(boxDraw, ccp(boxX, boxY), CCSize(boxW, boxH), std::min(sm.segOuterRad * 0.7f, 10.f),
                      P(cs.surface, 1.0f), sm.borderW, P(cs.outlineVariant, sm.borderAlpha));
        m_subVisuals->addChild(boxDraw, 2);

        m_lastRenderedLogVer = mm::logVersion();
        auto const entries = mm::recentLogs(8);
        if (entries.empty()) {
            auto emptyLbl = CCLabelBMFont::create("No client events recorded yet.", "chatFont.fnt");
            emptyLbl->setScale(0.58f);
            emptyLbl->setColor(cs.onSurfaceVariant);
            emptyLbl->setPosition({WIN_W * 0.5f, boxY + boxH * 0.5f});
            m_subVisuals->addChild(emptyLbl, 3);
        } else {
            float const lineStep = 11.8f;
            float y = boxY + boxH - 11.f;
            for (auto const& e : entries) {
                std::string line = fmt::format("[{}] [{}] {}", e.time, e.level, e.text);
                if (line.size() > 74) line = line.substr(0, 71) + "...";
                auto l = CCLabelBMFont::create(line.c_str(), "chatFont.fnt");
                l->setScale(0.49f);
                l->setAnchorPoint({0.f, 0.5f});
                l->setPosition({boxX + 8.f, y});
                if (e.level == "ERR") l->setColor(cs.error);
                else if (e.level == "WARN") l->setColor({255, 206, 118});
                else l->setColor(cs.onSurface);
                m_subVisuals->addChild(l, 3);
                y -= lineStep;
            }
        }

        if (m_logsStatus.empty()) {
            m_logsStatus = "Tap Copy Logs to paste full Nightmare + Geode log into chat";
        }
        m_logsStatusLbl = CCLabelBMFont::create(m_logsStatus.c_str(), "chatFont.fnt");
        m_logsStatusLbl->setScale(0.52f);
        m_logsStatusLbl->setColor(cs.onSurfaceVariant);
        m_logsStatusLbl->setPosition({WIN_W * 0.5f, shY + 13.f});
        m_subVisuals->addChild(m_logsStatusLbl, 3);
    }
    else if (m_subPage == SubPage::Overlay) {
        auto hdr = CCLabelBMFont::create("Overlay HUD Settings", "chatFont.fnt");
        hdr->setScale(0.74f);
        hdr->setColor(cs.onSurface);
        hdr->setPosition({WIN_W * 0.5f + 22.f, shY + shH - 22.f});
        m_subVisuals->addChild(hdr, 2);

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
            float const rad = onFlag ? (chipH * sm.pillActiveRad) : std::min(sm.segOuterRad * 0.65f, 8.f);
            drawRoundRect(dr, ccp(0.f, 0.f), CCSize(chipW, chipH), rad,
                          P(onFlag ? cs.primaryContainer : cs.surfaceContainerHigh, 1.0f),
                          onFlag ? 1.05f : sm.borderW, P(onFlag ? cs.primary : cs.outlineVariant, 0.85f));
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
            m_subMenu->addChild(b);
        }

        this->addSliderControl(m_subVisuals, 34.f, shY + 70.f, 196.f,
                               "Overlay Scale", "%", 50.f, 130.f, true,
                               [] { return mm::state().ovScale * 100.f; },
                               [](float v) { mm::state().ovScale = v / 100.f; });

        this->addSliderControl(m_subVisuals, 250.f, shY + 70.f, 196.f,
                               "Overlay Alpha", "%", 20.f, 100.f, true,
                               [] { return mm::state().ovOpacity * 100.f; },
                               [](float v) { mm::state().ovOpacity = v / 100.f; });

        this->addSegmentedRow(m_subVisuals, m_subMenu,
                              34.f, shY + 26.f, WIN_W - 68.f, 24.f,
                              {"Top-Left", "Top-Right", "Bot-Left", "Bot-Right"},
                              mm::state().ovCorner,
                              menu_selector(ModMenuPopup::onOvCornerSelect));
    }
    else if (m_subPage == SubPage::Palette) {
        auto hdr = CCLabelBMFont::create("Custom Color Palette", "chatFont.fnt");
        hdr->setScale(0.74f);
        hdr->setColor(cs.onSurface);
        hdr->setPosition({WIN_W * 0.5f + 22.f, shY + shH - 22.f});
        m_subVisuals->addChild(hdr, 2);

        char const* slots[3] = {"Primary Accent", "Surface BG", "Card Surface"};
        for (int i = 0; i < 3; i++) {
            bool const sel = (mm::state().editSlot == i);
            auto n = CCNode::create();
            n->setContentSize({134.f, 26.f});
            auto dr = CCDrawNode::create();
            drawRoundRect(dr, ccp(0.f, 0.f), CCSize(134.f, 26.f), sel ? (26.f * sm.pillActiveRad) : 8.f,
                          P(sel ? cs.primaryContainer : cs.surfaceContainerHigh, 1.0f),
                          sel ? 1.05f : sm.borderW, P(sel ? cs.primary : cs.outlineVariant, 0.85f));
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
            m_subMenu->addChild(b);
        }

        m_palettePreviewDraw = CCDrawNode::create();
        m_subVisuals->addChild(m_palettePreviewDraw, 2);
        m_palettePreviewLbl = CCLabelBMFont::create("Primary Preview", "chatFont.fnt");
        m_palettePreviewLbl->setScale(0.58f);
        m_palettePreviewLbl->setPosition({379.f, 75.f});
        m_subVisuals->addChild(m_palettePreviewLbl, 3);

        this->buildVisualPalette(m_subVisuals, 32.f, shY + 16.f);
    }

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
        float const t = std::clamp((lp.x - sl.rect.origin.x) / std::max(1.f, sl.rect.size.width), 0.f, 1.f);
        // Не округляем здесь! Ползунок плавно скользит к точному положению пальца через пружину
        sl.displaySpring.target = sl.minVal + t * (sl.maxVal - sl.minVal);
        sl.dirty = true;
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

    this->commitAllSliders();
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
    if (flag == mm::F::StretchScreen) {
        mm::applyStretchScreen(CCDirector::get()->getRunningScene());
        this->syncMainLayerTransform();
    }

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

    // Обновляем статус-кнопки на вкладках Level / Visuals, если переключили TPS Bypass или Stretch Screen
    if (!foundSwitch || (m_currentTab == 1 && flag == mm::F::TpsBypass) || (m_currentTab == 2 && flag == mm::F::StretchScreen)) {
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
    this->commitAllSliders();
    mm::saveAll();
    m_subPage = SubPage::None;
    this->rebuildContent(false);
}

void ModMenuPopup::onModInfo(CCObject* sender) {
    this->animatePress(static_cast<CCNode*>(sender));
    FLAlertLayer::create(
        "About Nightmare Client",
        "<cy>Nightmare Client v2.3</c> — Mod Menu for iOS & Android (GD 2.2091).\n"
        "<cg>Design Styles:</c> Switch live between Expressive, Balanced & Standalone styles.\n"
        "<cg>Stretch Screen:</c> Real-time horizontal & vertical screen proportions with presets.\n"
        "<cg>Wallpaper & GIF Importer:</c> Import .png, .jpg or animated .gif backgrounds.",
        "Got It"
    )->show();
}

void ModMenuPopup::onClosePopup(CCObject*) {
    this->commitAllSliders();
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

void ModMenuPopup::onDesignStyleSelect(CCObject* sender) {
    auto node = static_cast<CCNode*>(sender);
    this->animatePress(node);
    int const nextStyle = std::clamp(node->getTag(), 0, 2);
    if (mm::state().designStyle == nextStyle) return;

    mm::state().designStyle = nextStyle;
    mm::saveAll();
    mm::logInfo(fmt::format("Switched design style to {}", mm::designStyleName(nextStyle)));

    // Сразу перерисовываем всё окно (цвета, скругления, отступы, док, кнопки и анимации)
    this->redrawFrame();
    this->redrawTopBar();
    this->redrawTabSlider();
    this->rebuildContent(true);
}

void ModMenuPopup::onStretchPreset(CCObject* sender) {
    auto node = static_cast<CCNode*>(sender);
    this->animatePress(node);
    int const idx = std::clamp(node->getTag(), 0, 3);

    float targetX = 1.00f;
    float targetY = 1.00f;
    switch (idx) {
        case 0: targetX = 1.33f; targetY = 1.00f; break; // 4:3 Wide
        case 1: targetX = 1.00f; targetY = 1.00f; break; // Normal
        case 2: targetX = 1.50f; targetY = 1.00f; break; // Ultra Wide
        case 3: targetX = 1.00f; targetY = 1.33f; break; // Tall
    }

    float const prevX = mm::state().stretchX;
    float const prevY = mm::state().stretchY;

    if (idx != 1 && !mm::on(mm::F::StretchScreen)) {
        mm::set(mm::F::StretchScreen, true);
        mm::save(mm::F::StretchScreen);
    }

    mm::state().stretchX = targetX;
    mm::state().stretchY = targetY;
    mm::saveAll();

    if (m_subPage == SubPage::Stretch) {
        this->rebuildSubPopup(false);
        mm::state().stretchX = prevX;
        mm::state().stretchY = prevY;
        if (m_sliders.size() >= 2) {
            m_sliders[0].displaySpring.snap(prevX * 100.f);
            m_sliders[0].displaySpring.target = targetX * 100.f;
            m_sliders[0].lastAppliedVal = prevX * 100.f;
            m_sliders[0].dirty = true;
            m_sliders[1].displaySpring.snap(prevY * 100.f);
            m_sliders[1].displaySpring.target = targetY * 100.f;
            m_sliders[1].lastAppliedVal = prevY * 100.f;
            m_sliders[1].dirty = true;
        }
    } else {
        mm::applyStretchScreen(CCDirector::get()->getRunningScene());
        this->syncMainLayerTransform();
    }
}

void ModMenuPopup::onStretchReset(CCObject* sender) {
    this->animatePress(static_cast<CCNode*>(sender));

    float const prevX = mm::state().stretchX;
    float const prevY = mm::state().stretchY;

    mm::state().stretchX = 1.0f;
    mm::state().stretchY = 1.0f;
    mm::saveAll();

    if (m_subPage == SubPage::Stretch) {
        this->rebuildSubPopup(false);
        mm::state().stretchX = prevX;
        mm::state().stretchY = prevY;
        if (m_sliders.size() >= 2) {
            m_sliders[0].displaySpring.snap(prevX * 100.f);
            m_sliders[0].displaySpring.target = 100.f;
            m_sliders[0].lastAppliedVal = prevX * 100.f;
            m_sliders[0].dirty = true;
            m_sliders[1].displaySpring.snap(prevY * 100.f);
            m_sliders[1].displaySpring.target = 100.f;
            m_sliders[1].lastAppliedVal = prevY * 100.f;
            m_sliders[1].dirty = true;
        }
    } else {
        mm::applyStretchScreen(CCDirector::get()->getRunningScene());
        this->syncMainLayerTransform();
        this->redrawStretchPreview();
    }
    mm::logInfo("Stretch Screen reset to default (100% x 100%)");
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

void ModMenuPopup::onImportWallpaper(CCObject* sender) {
    this->animatePress(static_cast<CCNode*>(sender));
    mm::logInfo("Opening wallpaper/GIF file picker...");
    m_wallpaperStatus = "Opening file picker...";
    this->updateWallpaperStatusLabel();

    file::FilePickOptions opts;
#ifndef GEODE_IS_IOS
    // На iOS не ограничиваем filters: UIDocumentPickerViewController часто делает .gif серыми при строгих фильтрах
    opts.filters.push_back({"Images & GIFs", {"*.gif", "*.png", "*.jpg", "*.jpeg"}});
#endif

    async::spawn(
        file::pick(file::PickMode::OpenFile, opts),
        [self = Ref<ModMenuPopup>(this)](auto res) {
            if (!res.isOk()) {
                std::string const err = res.unwrapErr();
                mm::logError(fmt::format("Wallpaper picker error: {}", err));
                geode::queueInMainThread([self, err]() {
                    if (!self) return;
                    self->m_wallpaperStatus = "Picker error: " + err;
                    self->updateWallpaperStatusLabel();
                });
                return;
            }
            auto optPath = res.unwrap();
            if (!optPath.has_value()) {
                mm::logInfo("Wallpaper picker cancelled by user");
                geode::queueInMainThread([self]() {
                    if (!self) return;
                    self->m_wallpaperStatus = "Import cancelled";
                    self->updateWallpaperStatusLabel();
                });
                return;
            }

            std::string const srcPath = optPath.value().string();
            mm::logInfo(fmt::format("Picked file: {}", srcPath));
            if (srcPath.empty()) {
                mm::logError("Picked file path is empty");
                return;
            }

            // 1. Читаем весь файл в память сразу (на iOS доступ к временному пути пикера ограничен по времени)
            std::vector<uint8_t> bytes;
            {
                std::ifstream in(srcPath, std::ios::binary | std::ios::ate);
                if (!in) {
                    mm::logError(fmt::format("Cannot open picked file for reading: {}", srcPath));
                    geode::queueInMainThread([self]() {
                        if (!self) return;
                        self->m_wallpaperStatus = "Error: cannot read selected file";
                        self->updateWallpaperStatusLabel();
                    });
                    return;
                }
                auto const fsize = in.tellg();
                if (fsize < 8 || fsize > 45 * 1024 * 1024) {
                    mm::logError(fmt::format("Invalid selected file size: {} bytes", static_cast<long long>(fsize)));
                    geode::queueInMainThread([self]() {
                        if (!self) return;
                        self->m_wallpaperStatus = "Error: file empty or > 45 MB";
                        self->updateWallpaperStatusLabel();
                    });
                    return;
                }
                bytes.resize(static_cast<size_t>(fsize));
                in.seekg(0, std::ios::beg);
                if (!in.read(reinterpret_cast<char*>(bytes.data()), fsize)) {
                    mm::logError(fmt::format("Failed reading {} bytes from {}", static_cast<long long>(fsize), srcPath));
                    geode::queueInMainThread([self]() {
                        if (!self) return;
                        self->m_wallpaperStatus = "Error: failed reading file bytes";
                        self->updateWallpaperStatusLabel();
                    });
                    return;
                }
            }

            // 2. Определяем реальный формат по сигнатуре (magic bytes), а не только по имени файла
            std::string ext = ".png";
            if (bytes.size() >= 6 && bytes[0] == 'G' && bytes[1] == 'I' && bytes[2] == 'F') {
                ext = ".gif";
            } else if (bytes.size() >= 3 && bytes[0] == 0xFF && bytes[1] == 0xD8 && bytes[2] == 0xFF) {
                ext = ".jpg";
            } else if (bytes.size() >= 8 && bytes[0] == 0x89 && bytes[1] == 'P' && bytes[2] == 'N' && bytes[3] == 'G') {
                ext = ".png";
            } else {
                std::string e = std::filesystem::path(srcPath).extension().string();
                for (auto& c : e) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (e == ".gif") ext = ".gif";
                else if (e == ".jpg" || e == ".jpeg") ext = ".jpg";
            }

            mm::logInfo(fmt::format("Read {} bytes, detected format: {}", bytes.size(), ext));

            // 3. Гарантированно создаём папку конфига и сохраняем постоянную копию обоев
            std::error_code dirEc;
            std::filesystem::path const cfgDir(Mod::get()->getConfigDir().string());
            std::filesystem::create_directories(cfgDir, dirEc);

            std::filesystem::path const savedFile = cfgDir / ("nightmare_wallpaper" + ext);
            std::string dstPath = savedFile.string();

            bool wroteOk = false;
            {
                std::ofstream out(dstPath, std::ios::binary | std::ios::trunc);
                if (out) {
                    out.write(reinterpret_cast<char const*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
                    out.flush();
                    wroteOk = out.good();
                }
            }

            if (!wroteOk) {
                mm::logWarn(fmt::format("Failed saving copy to {}, using source path", dstPath));
                dstPath = srcPath;
            } else {
                mm::logInfo(fmt::format("Saved wallpaper copy to {}", dstPath));
                for (char const* old : {".png", ".gif", ".jpg", ".jpeg"}) {
                    if (ext == old) continue;
                    std::error_code rmEc;
                    std::filesystem::remove(cfgDir / (std::string("nightmare_wallpaper") + old), rmEc);
                }
            }

            geode::queueInMainThread([self, dstPath]() {
                mm::state().customBgPath = dstPath;
                mm::set(mm::F::CustomWallpaper, true);
                mm::save(mm::F::CustomWallpaper);
                mm::saveAll();

                if (self) {
                    self->reloadCustomWallpaper();
                    self->redrawFrame();
                    self->rebuildSubPopup(false);
                }
            });
        }
    );
}

void ModMenuPopup::onClearWallpaper(CCObject* sender) {
    this->animatePress(static_cast<CCNode*>(sender));
    mm::logInfo("Wallpaper cleared");
    mm::state().customBgPath.clear();
    mm::set(mm::F::CustomWallpaper, false);
    mm::save(mm::F::CustomWallpaper);
    mm::saveAll();
    m_wallpaperStatus = "Wallpaper cleared";
    this->reloadCustomWallpaper();
    this->redrawFrame();
    this->rebuildSubPopup(false);
}

void ModMenuPopup::onCopyLogs(CCObject* sender) {
    this->animatePress(static_cast<CCNode*>(sender));
    std::string const report = mm::buildFullLogReport();
    bool const ok = geode::utils::clipboard::write(report);
    if (ok) {
        m_logsStatus = fmt::format("Copied {:.1f} KB to clipboard! Paste it in chat.", static_cast<float>(report.size()) / 1024.f);
        mm::logInfo(fmt::format("Copied full log report ({} bytes) to clipboard", report.size()));
    } else {
        m_logsStatus = "Clipboard write failed — try Save .txt";
        mm::logWarn("Failed to copy log report to clipboard");
    }
    if (m_logsStatusLbl) m_logsStatusLbl->setString(m_logsStatus.c_str());
}

void ModMenuPopup::onSaveLogs(CCObject* sender) {
    this->animatePress(static_cast<CCNode*>(sender));
    std::string const report = mm::buildFullLogReport();

    // 1. Всегда сохраняем локальную копию в config/nightmare.client/nightmare_logs.txt
    std::error_code ec;
    std::filesystem::path const cfgDir(Mod::get()->getConfigDir().string());
    std::filesystem::create_directories(cfgDir, ec);
    std::filesystem::path const localPath = cfgDir / "nightmare_logs.txt";
    bool localOk = false;
    {
        std::ofstream out(localPath, std::ios::binary | std::ios::trunc);
        if (out) {
            out.write(report.data(), static_cast<std::streamsize>(report.size()));
            out.flush();
            localOk = out.good();
        }
    }
    if (localOk) {
        m_logsStatus = "Saved to config/nightmare_logs.txt — choose export location...";
        mm::logInfo(fmt::format("Saved local log file: {}", localPath.string()));
    } else {
        m_logsStatus = "Opening export dialog...";
        mm::logWarn("Could not save local nightmare_logs.txt");
    }
    if (m_logsStatusLbl) m_logsStatusLbl->setString(m_logsStatus.c_str());

    // 2. Открываем системный диалог сохранения (SaveFile), чтобы на iPhone сохранить прямо в Файлы / Загрузки
    file::FilePickOptions opts;
    opts.defaultPath = Mod::get()->getConfigDir() / "nightmare_logs.txt";
    async::spawn(
        file::pick(file::PickMode::SaveFile, opts),
        [self = Ref<ModMenuPopup>(this), report](auto res) {
            if (!res.isOk()) {
                mm::logWarn(fmt::format("Export dialog error: {}", res.unwrapErr()));
                return;
            }
            auto optPath = res.unwrap();
            if (!optPath.has_value()) return;

            std::string const outPath = optPath.value().string();
            bool ok = false;
            {
                std::ofstream out(outPath, std::ios::binary | std::ios::trunc);
                if (out) {
                    out.write(report.data(), static_cast<std::streamsize>(report.size()));
                    out.flush();
                    ok = out.good();
                }
            }
            geode::queueInMainThread([self, ok, outPath]() {
                if (ok) {
                    mm::logInfo(fmt::format("Exported logs to {}", outPath));
                    if (self) {
                        self->m_logsStatus = "Exported: " + std::filesystem::path(outPath).filename().string();
                        if (self->m_logsStatusLbl) self->m_logsStatusLbl->setString(self->m_logsStatus.c_str());
                    }
                } else {
                    mm::logError(fmt::format("Failed writing exported logs to {}", outPath));
                    if (self) {
                        self->m_logsStatus = "Export write failed (local copy saved)";
                        if (self->m_logsStatusLbl) self->m_logsStatusLbl->setString(self->m_logsStatus.c_str());
                    }
                }
            });
        }
    );
}

void ModMenuPopup::onClearLogs(CCObject* sender) {
    this->animatePress(static_cast<CCNode*>(sender));
    mm::clearLogs();
    m_logsStatus = "Logs cleared";
    this->rebuildSubPopup(false);
}
