#pragma once
#include <Geode/Geode.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

namespace mm {

// ---------- Полный список функций Nightmare Client ----------
enum class F : int {
    Noclip, Jump,                         // Player
    Safe, AutoSafe,                       // Protection
    Hitboxes, NoDeath,                    // Level
    TpsBypass,                            // Level (TPS Bypass — ввод с клавиатуры)
    Overlay, StretchScreen, ShowFPS, HidePlayer, HideAttempts, NoShake, NoMirror,
    RainbowIcon, RainbowBG, UnlockAll,    // Visuals
    CustomWallpaper,                      // Themes: свои обои (Image / GIF)
    BtnHideInGame,                        // Client: скрывать кнопку меню во время игры
    BtnShowInPause,                       // Client: показывать кнопку меню в паузе
    OvPercent, OvCPS, OvTps, OvAttempts, OvStatus, OvBg, // Под-настройки Overlay
    COUNT
};
inline constexpr size_t FCOUNT = static_cast<size_t>(F::COUNT);

inline char const* key(F x) {
    static constexpr char const* K[] = {
        "noclip", "jump", "safe_manual", "autosafe",
        "hitboxes", "nodeath",
        "tpsbypass",
        "overlay", "stretchscreen", "showfps", "hideplayer", "hideattempts", "noshake", "nomirror",
        "rainbowicon", "rainbowbg", "unlockall",
        "customwallpaper",
        "btnhideingame", "btnshowinpause",
        "ov_percent", "ov_cps", "ov_tps", "ov_attempts", "ov_status", "ov_bg"
    };
    static_assert(std::size(K) == FCOUNT, "mm::key table size mismatch with mm::F");
    return K[static_cast<int>(x)];
}

inline char const* title(F x) {
    switch (x) {
        case F::Noclip: return "Noclip";
        case F::Jump: return "Jump Hack";
        case F::Safe: return "Safe Mode";
        case F::AutoSafe: return "Auto Safe Mode";
        case F::Hitboxes: return "Show Hitboxes";
        case F::NoDeath: return "No Death Effect";
        case F::TpsBypass: return "TPS Bypass";
        case F::Overlay: return "Overlay HUD";
        case F::StretchScreen: return "Stretch Screen";
        case F::ShowFPS: return "Show FPS";
        case F::HidePlayer: return "Hide Player";
        case F::HideAttempts: return "Hide Attempts";
        case F::NoShake: return "No Shake";
        case F::NoMirror: return "No Mirror";
        case F::RainbowIcon: return "Rainbow Icon";
        case F::RainbowBG: return "Rainbow BG";
        case F::UnlockAll: return "Unlock All Icons";
        case F::CustomWallpaper: return "Wallpaper / GIF";
        case F::BtnHideInGame: return "Hide Btn in Game";
        case F::BtnShowInPause: return "Show Btn in Pause";
        default: return "";
    }
}

inline bool isRisky(F x) {
    switch (x) {
        case F::Noclip: case F::Jump: case F::Hitboxes:
        case F::NoMirror: case F::TpsBypass:
            return true;
        default:
            return false;
    }
}

inline bool defaultValue(F x) {
    switch (x) {
        case F::AutoSafe:
        case F::Overlay:
        case F::ShowFPS:
        case F::BtnShowInPause:
        case F::OvPercent:
        case F::OvCPS:
        case F::OvStatus:
        case F::OvBg:
            return true;
        default:
            return false;
    }
}

inline bool persists(F x) { return !isRisky(x); }

// ---------- Пружинная физика Nightmare Client ----------
struct Spring {
    float value = 0.f;
    float target = 0.f;
    float velocity = 0.f;

    void snap(float v) {
        value = target = v;
        velocity = 0.f;
    }

    bool step(float dt, float stiffness, float dampingRatio) {
        constexpr int SUBSTEPS = 2;
        float const h = std::min(std::max(dt, 0.0005f), 0.05f) / static_cast<float>(SUBSTEPS);
        float const c = 2.f * dampingRatio * std::sqrt(stiffness);
        for (int i = 0; i < SUBSTEPS; i++) {
            float const force = -stiffness * (value - target) - c * velocity;
            velocity += force * h;
            value += velocity * h;
        }
        if (std::abs(value - target) < 0.0005f && std::abs(velocity) < 0.002f) {
            value = target;
            velocity = 0.f;
            return false;
        }
        return true;
    }
};

struct MotionSpec {
    float spatialStiffness;
    float spatialDamping;
    float fastSpatialStiffness;
    float fastSpatialDamping;
    float effectsStiffness;
    float effectsDamping;
    float sliderStiffness;
    float sliderDamping;
};

// Параметры геометрии, отступов и акцентов для каждого стиля дизайна
struct StyleMetrics {
    float padX;
    float colGap;
    float cardGapY;
    float innerPad;
    float cardHeaderH;
    float windowRadBias;
    float cardRadScale;
    float cardRadMin;
    float cardRadMax;
    float segOuterRad;
    float segInnerRad;
    float pillActiveRad;
    float dockW;
    float dockH;
    float dockRad;
    float borderW;
    float borderAlpha;
    float waveAmpBase;
    float waveAmpActive;
    float switchMorph;
    float pressDip;
};

// ---------- Цветовая схема Nightmare Client ----------
struct ColorScheme {
    cocos2d::ccColor3B surface;
    cocos2d::ccColor3B surfaceContainerLow;
    cocos2d::ccColor3B surfaceContainer;
    cocos2d::ccColor3B surfaceContainerHigh;
    cocos2d::ccColor3B surfaceContainerHighest;

    cocos2d::ccColor3B primary;
    cocos2d::ccColor3B onPrimary;
    cocos2d::ccColor3B primaryContainer;
    cocos2d::ccColor3B onPrimaryContainer;

    cocos2d::ccColor3B secondaryContainer;
    cocos2d::ccColor3B onSecondaryContainer;

    cocos2d::ccColor3B onSurface;
    cocos2d::ccColor3B onSurfaceVariant;
    cocos2d::ccColor3B outline;
    cocos2d::ccColor3B outlineVariant;

    cocos2d::ccColor3B error;
    cocos2d::ccColor3B onError;
    cocos2d::ccColor3B errorContainer;
    cocos2d::ccColor3B onErrorContainer;

    cocos2d::ccColor3B safe;
    cocos2d::ccColor3B safeContainer;
    cocos2d::ccColor3B onSafeContainer;
};

struct ThemePreset {
    char const* name;
    cocos2d::ccColor3B surface;
    cocos2d::ccColor3B card;
    cocos2d::ccColor3B primary;
    cocos2d::ccColor3B onSurface;
};

inline constexpr std::array<ThemePreset, 8> THEMES{{
    {"Nightmare Violet", {20, 18, 24},  {31, 28, 38},  {208, 188, 255}, {235, 230, 242}},
    {"AMOLED Mono",      {8,  9,  12},  {20, 21, 26},  {224, 228, 238}, {244, 245, 250}},
    {"Azure Sky",        {15, 20, 27},  {25, 33, 44},  {148, 202, 255}, {230, 238, 248}},
    {"Sakura Bloom",     {25, 17, 22},  {39, 27, 35},  {255, 176, 212}, {246, 232, 240}},
    {"Emerald Mint",     {14, 22, 19},  {23, 35, 31},  {122, 235, 184}, {228, 245, 238}},
    {"Crimson Berry",    {25, 16, 18},  {39, 25, 28},  {255, 146, 160}, {246, 232, 234}},
    {"Amber Sunset",     {24, 19, 14},  {38, 31, 23},  {255, 198, 128}, {246, 238, 228}},
    {"Custom Palette",   {20, 18, 24},  {31, 28, 38},  {208, 188, 255}, {235, 230, 242}}
}};

inline constexpr std::array<float, 6> SPEEDS{0.25f, 0.5f, 0.75f, 1.f, 1.5f, 2.f};

struct State {
    std::array<bool, FCOUNT> f{};
    int speedIdx = 3;
    int customTps = 240;
    float rainbowSpeed = 0.25f;

    // Stretch Screen (0.50 .. 1.75, default 1.0 = 100%)
    float stretchX = 1.0f;
    float stretchY = 1.0f;

    int particleType = 0;        // 0 = Off, 1 = Snow, 2 = Leaves, 3 = Sakura
    int themeIdx = 0;            // 0..6 = Пресеты, 7 = Custom Palette
    float menuRadius = 22.0f;    // Базовое скругление окна
    int designStyle = 1;         // 0 = Expressive, 1 = Balanced, 2 = Standalone

    int gifQuality = 1;          // 0 = 360p, 1 = 640p, 2 = 1080p
    float gifOpacity = 0.65f;
    std::string customBgPath;

    int editSlot = 0;            // 0 = Primary Accent, 1 = Surface BG, 2 = Card Surface
    float customH[3] = {0.72f, 0.74f, 0.74f};
    float customS[3] = {0.32f, 0.24f, 0.26f};
    float customV[3] = {0.96f, 0.10f, 0.16f};

    float btnX = -1.f;
    float btnY = -1.f;
    float btnOpacity = 0.96f;
    float btnScale = 1.00f;
    float btnRadius = 13.0f;
    bool menuOpen = false;

    int ovCorner = 0;
    float ovScale = 0.85f;
    float ovOpacity = 0.90f;
};

inline State& state() {
    static State s;
    return s;
}

inline bool& tainted() {
    static bool t = false;
    return t;
}

inline bool on(F x) { return state().f[static_cast<size_t>(x)]; }
inline void set(F x, bool v) { state().f[static_cast<size_t>(x)] = v; }

inline char const* designStyleName(int idx) {
    switch (idx) {
        case 0: return "Expressive";
        case 2: return "Standalone";
        case 1:
        default: return "Balanced";
    }
}

inline MotionSpec motion() {
    switch (state().designStyle) {
        case 0: // Expressive — живые пружины с заметным отскоком
            return { 430.f, 0.54f, 650.f, 0.56f, 780.f, 1.0f, 360.f, 0.78f };
        case 2: // Standalone — чёткая и быстрая физика без лишней раскачки
            return { 760.f, 0.98f, 980.f, 0.99f, 1150.f, 1.0f, 520.f, 0.98f };
        case 1: // Balanced — мягкая пружинная плавность (по умолчанию)
        default:
            return { 540.f, 0.74f, 760.f, 0.76f, 920.f, 1.0f, 420.f, 0.88f };
    }
}

inline StyleMetrics styleMetrics() {
    switch (state().designStyle) {
        case 0: // Expressive: крупные формы, больше воздуха, выраженная волна и морфинг
            return {
                16.f, 12.f, 9.f, 12.f, 24.f,
                +4.f, 0.82f, 15.f, 22.f,
                15.f, 5.f, 0.50f,
                434.f, 35.f, 17.5f,
                1.0f, 0.68f,
                2.35f, 1.15f,
                4.2f, 0.89f
            };
        case 2: // Standalone: строгий компактный про-стиль с чёткими углами и тонкими контурами
            return {
                10.f, 6.f, 6.f, 8.f, 21.f,
                -12.f, 0.28f, 4.f, 7.f,
                5.f, 2.f, 0.22f,
                456.f, 31.f, 7.f,
                1.15f, 0.95f,
                0.75f, 0.55f,
                1.2f, 0.96f
            };
        case 1: // Balanced: гармоничный баланс скруглений, отступов и плавности
        default:
            return {
                14.f, 10.f, 8.f, 10.f, 23.f,
                0.f, 0.62f, 10.f, 16.f,
                12.f, 4.f, 0.46f,
                440.f, 34.f, 16.f,
                0.85f, 0.60f,
                1.55f, 0.85f,
                2.8f, 0.93f
            };
    }
}

inline float effectiveWindowRadius() {
    auto const m = styleMetrics();
    return std::clamp(state().menuRadius + m.windowRadBias, 4.f, 28.f);
}

inline float effectiveCardRadius() {
    auto const m = styleMetrics();
    return std::clamp(effectiveWindowRadius() * m.cardRadScale, m.cardRadMin, m.cardRadMax);
}

// ---------- Цветовые утилиты ----------
inline cocos2d::ccColor3B mixColor(cocos2d::ccColor3B a, cocos2d::ccColor3B b, float t) {
    t = std::clamp(t, 0.f, 1.f);
    return {
        static_cast<GLubyte>(std::lround(a.r + (b.r - a.r) * t)),
        static_cast<GLubyte>(std::lround(a.g + (b.g - a.g) * t)),
        static_cast<GLubyte>(std::lround(a.b + (b.b - a.b) * t))
    };
}

inline float luminance(cocos2d::ccColor3B c) {
    return (0.299f * c.r + 0.587f * c.g + 0.114f * c.b) / 255.f;
}

inline cocos2d::ccColor3B boostSaturation(cocos2d::ccColor3B c, float factor) {
    float const avg = (static_cast<float>(c.r) + c.g + c.b) / 3.f;
    auto ch = [&](GLubyte v) -> GLubyte {
        return static_cast<GLubyte>(std::clamp(std::lround(avg + (static_cast<float>(v) - avg) * factor), 0l, 255l));
    };
    return { ch(c.r), ch(c.g), ch(c.b) };
}

inline cocos2d::ccColor3B hsv(float h, float s, float v) {
    h = h - std::floor(h);
    float x = h * 6.f;
    int i = static_cast<int>(x);
    float f = x - i;
    float p = v * (1.f - s), q = v * (1.f - s * f), t = v * (1.f - s * (1.f - f));
    float r, g, b;
    switch (i % 6) {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }
    return {static_cast<GLubyte>(std::lround(r * 255.f)),
            static_cast<GLubyte>(std::lround(g * 255.f)),
            static_cast<GLubyte>(std::lround(b * 255.f))};
}
inline cocos2d::ccColor3B rainbow(float h) { return hsv(h, 0.85f, 1.f); }

inline ColorScheme colors() {
    auto const& s = state();
    cocos2d::ccColor3B surf, card, prim, onSurf;
    if (s.themeIdx == 7) {
        prim   = hsv(s.customH[0], s.customS[0], std::clamp(s.customV[0], 0.35f, 1.0f));
        surf   = hsv(s.customH[1], s.customS[1], std::clamp(s.customV[1], 0.03f, 0.92f));
        card   = hsv(s.customH[2], s.customS[2], std::clamp(s.customV[2], 0.06f, 0.96f));
        onSurf = (luminance(surf) > 0.55f) ? cocos2d::ccColor3B{24, 24, 30} : cocos2d::ccColor3B{238, 236, 246};
    } else {
        auto const& t = THEMES[std::clamp(s.themeIdx, 0, 6)];
        surf   = t.surface;
        card   = t.card;
        prim   = t.primary;
        onSurf = t.onSurface;
    }

    // Стиль дизайна заметно влияет на цветовую подачу всего интерфейса
    int const style = std::clamp(s.designStyle, 0, 2);
    float primTint = 0.28f;
    float outlineMix = 0.76f;
    if (style == 0) {
        // Expressive: более насыщенный акцент и выраженная тональная окраска карточек
        prim = boostSaturation(prim, 1.24f);
        surf = mixColor(surf, prim, 0.07f);
        card = mixColor(card, prim, 0.11f);
        primTint = 0.40f;
        outlineMix = 0.72f;
    } else if (style == 2) {
        // Standalone: строгие глубокие графитовые поверхности и контрастные границы
        prim = boostSaturation(prim, 0.88f);
        surf = mixColor(surf, {10, 11, 15}, 0.52f);
        card = mixColor(card, {19, 21, 27}, 0.56f);
        primTint = 0.20f;
        outlineMix = 0.62f;
    }

    bool const darkTheme = luminance(surf) < 0.5f;
    cocos2d::ccColor3B const liftTarget = darkTheme ? cocos2d::ccColor3B{255, 255, 255} : cocos2d::ccColor3B{0, 0, 0};

    ColorScheme cs{};
    cs.surface                 = surf;
    cs.surfaceContainerLow     = mixColor(surf, card, 0.55f);
    cs.surfaceContainer        = card;
    cs.surfaceContainerHigh    = mixColor(card, mixColor(liftTarget, prim, style == 0 ? 0.42f : (style == 2 ? 0.10f : 0.28f)), darkTheme ? 0.10f : 0.06f);
    cs.surfaceContainerHighest = mixColor(card, mixColor(liftTarget, prim, style == 0 ? 0.35f : (style == 2 ? 0.12f : 0.24f)), darkTheme ? 0.18f : 0.12f);

    cs.primary                 = prim;
    cs.onPrimary               = (luminance(prim) > 0.54f) ? mixColor(surf, {16, 14, 22}, 0.60f) : cocos2d::ccColor3B{255, 255, 255};
    cs.primaryContainer        = mixColor(card, prim, darkTheme ? primTint : primTint * 0.85f);
    cs.onPrimaryContainer      = (luminance(cs.primaryContainer) > 0.56f) ? cocos2d::ccColor3B{20, 18, 28} : mixColor(prim, {255, 255, 255}, 0.68f);

    cs.secondaryContainer      = mixColor(cs.surfaceContainerHigh, prim, style == 0 ? 0.18f : 0.10f);
    cs.onSecondaryContainer    = mixColor(onSurf, prim, 0.22f);

    cs.onSurface               = onSurf;
    cs.onSurfaceVariant        = mixColor(onSurf, surf, 0.38f);
    cs.outline                 = mixColor(onSurf, surf, 0.52f);
    cs.outlineVariant          = mixColor(onSurf, surf, outlineMix);

    cs.error                   = {255, 118, 126};
    cs.onError                 = {46, 12, 16};
    cs.errorContainer          = mixColor(card, {235, 68, 82}, style == 0 ? 0.36f : 0.28f);
    cs.onErrorContainer        = {255, 214, 218};

    cs.safe                    = {116, 232, 166};
    cs.safeContainer           = mixColor(card, {48, 185, 114}, style == 0 ? 0.34f : 0.26f);
    cs.onSafeContainer         = {206, 252, 224};

    return cs;
}

inline cocos2d::ccColor3B themeBg()     { return colors().surface; }
inline cocos2d::ccColor3B themeCard()   { return colors().surfaceContainer; }
inline cocos2d::ccColor3B accent()      { return colors().primary; }
inline cocos2d::ccColor3B sliderColor() { return colors().primary; }
inline cocos2d::ccColor3B themeText()   { return colors().onSurface; }

// ---------- Stretch Screen ----------
inline float activeStretchX() {
    return on(F::StretchScreen) ? std::clamp(state().stretchX, 0.50f, 1.75f) : 1.0f;
}

inline float activeStretchY() {
    return on(F::StretchScreen) ? std::clamp(state().stretchY, 0.50f, 1.75f) : 1.0f;
}

inline bool& stretchApplied() {
    static bool a = false;
    return a;
}

inline void applyStretchScreen(cocos2d::CCScene* scene) {
    if (!scene) return;
    float const sx = activeStretchX();
    float const sy = activeStretchY();
    bool const active = (std::abs(sx - 1.f) > 0.0005f || std::abs(sy - 1.f) > 0.0005f);
    if (active) {
        auto const ws = cocos2d::CCDirector::get()->getWinSize();
        scene->setScaleX(sx);
        scene->setScaleY(sy);
        scene->setPosition({
            ws.width * 0.5f * (1.f - sx),
            ws.height * 0.5f * (1.f - sy)
        });
        stretchApplied() = true;
    } else if (stretchApplied()) {
        scene->setScaleX(1.f);
        scene->setScaleY(1.f);
        scene->setPosition({0.f, 0.f});
        stretchApplied() = false;
    }
}

// ---------- Сохранение и загрузка ----------
inline void save(F x) {
    if (persists(x)) geode::Mod::get()->setSavedValue<bool>(key(x), on(x));
}

inline void saveAll() {
    auto m = geode::Mod::get();
    auto& s = state();
    for (size_t i = 0; i < FCOUNT; i++) {
        F x = static_cast<F>(i);
        if (persists(x)) m->setSavedValue<bool>(key(x), s.f[i]);
    }
    m->setSavedValue<int>("customTps", s.customTps);
    m->setSavedValue<double>("stretchX", s.stretchX);
    m->setSavedValue<double>("stretchY", s.stretchY);
    m->setSavedValue<int>("particleType", s.particleType);
    m->setSavedValue<int>("themeIdx", s.themeIdx);
    m->setSavedValue<double>("menuRadius", s.menuRadius);
    m->setSavedValue<int>("designStyle", s.designStyle);
    m->setSavedValue<int>("gifQuality", s.gifQuality);
    m->setSavedValue<double>("gifOpacity", s.gifOpacity);
    m->setSavedValue<std::string>("customBgPath", s.customBgPath);
    m->setSavedValue<double>("btnX", s.btnX);
    m->setSavedValue<double>("btnY", s.btnY);
    m->setSavedValue<double>("btnOpacity", s.btnOpacity);
    m->setSavedValue<double>("btnScale", s.btnScale);
    m->setSavedValue<double>("btnRadius", s.btnRadius);
    m->setSavedValue<int>("ovCorner", s.ovCorner);
    m->setSavedValue<double>("ovScale", s.ovScale);
    m->setSavedValue<double>("ovOpacity", s.ovOpacity);
    for (int i = 0; i < 3; i++) {
        m->setSavedValue<double>(fmt::format("cH{}", i), s.customH[i]);
        m->setSavedValue<double>(fmt::format("cS{}", i), s.customS[i]);
        m->setSavedValue<double>(fmt::format("cV{}", i), s.customV[i]);
    }
}

inline void load() {
    auto m = geode::Mod::get();
    auto& s = state();
    for (size_t i = 0; i < FCOUNT; i++) {
        F x = static_cast<F>(i);
        s.f[i] = persists(x) ? m->getSavedValue<bool>(key(x), defaultValue(x)) : false;
    }
    s.customTps = std::clamp(m->getSavedValue<int>("customTps", 240), 60, 2400);
    s.stretchX = std::clamp(static_cast<float>(m->getSavedValue<double>("stretchX", 1.0)), 0.50f, 1.75f);
    s.stretchY = std::clamp(static_cast<float>(m->getSavedValue<double>("stretchY", 1.0)), 0.50f, 1.75f);
    s.particleType = std::clamp(m->getSavedValue<int>("particleType", 0), 0, 3);
    s.themeIdx = std::clamp(m->getSavedValue<int>("themeIdx", 0), 0, 7);
    s.menuRadius = std::clamp(static_cast<float>(m->getSavedValue<double>("menuRadius", 22.0)), 10.f, 28.f);
    int const legacyStyle = m->getSavedValue<int>("motionScheme", 1);
    s.designStyle = std::clamp(m->getSavedValue<int>("designStyle", legacyStyle), 0, 2);
    s.gifQuality = std::clamp(m->getSavedValue<int>("gifQuality", 1), 0, 2);
    s.gifOpacity = std::clamp(static_cast<float>(m->getSavedValue<double>("gifOpacity", 0.65)), 0.15f, 1.f);
    s.customBgPath = m->getSavedValue<std::string>("customBgPath", "");
    s.btnX = static_cast<float>(m->getSavedValue<double>("btnX", -1.0));
    s.btnY = static_cast<float>(m->getSavedValue<double>("btnY", -1.0));
    s.btnOpacity = std::clamp(static_cast<float>(m->getSavedValue<double>("btnOpacity", 0.96)), 0.20f, 1.f);
    s.btnScale = std::clamp(static_cast<float>(m->getSavedValue<double>("btnScale", 1.0)), 0.55f, 1.6f);
    s.btnRadius = std::clamp(static_cast<float>(m->getSavedValue<double>("btnRadius", 13.0)), 0.f, 18.f);
    s.ovCorner = std::clamp(m->getSavedValue<int>("ovCorner", 0), 0, 3);
    s.ovScale = std::clamp(static_cast<float>(m->getSavedValue<double>("ovScale", 0.85)), 0.5f, 1.3f);
    s.ovOpacity = std::clamp(static_cast<float>(m->getSavedValue<double>("ovOpacity", 0.90)), 0.2f, 1.f);
    for (int i = 0; i < 3; i++) {
        s.customH[i] = std::clamp(static_cast<float>(m->getSavedValue<double>(fmt::format("cH{}", i), s.customH[i])), 0.f, 1.f);
        s.customS[i] = std::clamp(static_cast<float>(m->getSavedValue<double>(fmt::format("cS{}", i), s.customS[i])), 0.f, 1.f);
        s.customV[i] = std::clamp(static_cast<float>(m->getSavedValue<double>(fmt::format("cV{}", i), s.customV[i])), 0.03f, 1.f);
    }
}

inline float speed() { return SPEEDS[state().speedIdx]; }

inline bool cheating() {
    if (state().speedIdx != 3) return true;
    for (size_t i = 0; i < FCOUNT; i++) {
        F x = static_cast<F>(i);
        if (isRisky(x) && on(x)) return true;
    }
    return false;
}

inline bool safeActive() {
    return on(F::Safe) || (on(F::AutoSafe) && (cheating() || tainted()));
}

inline float timeScale() {
    return std::max(cocos2d::CCDirector::get()->getScheduler()->getTimeScale(), 0.05f);
}

inline bool& speedApplied() {
    static bool a = false;
    return a;
}

inline void applySpeed(bool inLevel) {
    auto sch = cocos2d::CCDirector::get()->getScheduler();
    float const want = inLevel ? speed() : 1.f;
    if (want != 1.f) {
        sch->setTimeScale(want);
        speedApplied() = true;
    } else if (speedApplied()) {
        sch->setTimeScale(1.f);
        speedApplied() = false;
    }
}

inline void syncGameVar(char const* var, bool wantOn) {
    auto gm = GameManager::get();
    if (!gm) return;
    auto m = geode::Mod::get();
    std::string const k = fmt::format("gvbackup_{}", var);
    int const backup = m->getSavedValue<int>(k, -1);
    if (wantOn) {
        if (backup < 0) m->setSavedValue<int>(k, gm->getGameVariable(var) ? 1 : 0);
        gm->setGameVariable(var, true);
    } else if (backup >= 0) {
        gm->setGameVariable(var, backup == 1);
        m->setSavedValue<int>(k, -1);
    }
}

inline void applyNoShake() {
    syncGameVar("0081", on(F::NoShake));
}

inline void applyHitboxes() {
    bool const v = on(F::Hitboxes);
    syncGameVar("0166", v);
    syncGameVar("0171", v);
}

inline void restoreGameVars() {
    applyHitboxes();
    applyNoShake();
}

// ---------- Встроенный логгер Nightmare Client ----------
struct LogEntry {
    std::string time;
    std::string level; // "INFO", "WARN", "ERR"
    std::string text;
};

struct LogStore {
    std::mutex mtx;
    std::deque<LogEntry> entries;
    uint64_t version = 0;
};

inline LogStore& logStore() {
    static LogStore store;
    return store;
}

inline std::string nowTimeStamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t tt = std::chrono::system_clock::to_time_t(now);
    std::tm tmBuf{};
#if defined(_WIN32)
    localtime_s(&tmBuf, &tt);
#else
    localtime_r(&tt, &tmBuf);
#endif
    return fmt::format("{:02d}:{:02d}:{:02d}", tmBuf.tm_hour, tmBuf.tm_min, tmBuf.tm_sec);
}

inline void pushLog(char const* level, std::string const& msg) {
    auto& st = logStore();
    {
        std::lock_guard<std::mutex> lock(st.mtx);
        st.entries.push_back({nowTimeStamp(), level, msg});
        while (st.entries.size() > 200) {
            st.entries.pop_front();
        }
        ++st.version;
    }
}

inline void logInfo(std::string const& msg) {
    pushLog("INFO", msg);
    geode::log::info("[Nightmare Client] {}", msg);
}

inline void logWarn(std::string const& msg) {
    pushLog("WARN", msg);
    geode::log::warn("[Nightmare Client] {}", msg);
}

inline void logError(std::string const& msg) {
    pushLog("ERR", msg);
    geode::log::error("[Nightmare Client] {}", msg);
}

inline uint64_t logVersion() {
    auto& st = logStore();
    std::lock_guard<std::mutex> lock(st.mtx);
    return st.version;
}

inline std::vector<LogEntry> recentLogs(size_t maxCount) {
    auto& st = logStore();
    std::lock_guard<std::mutex> lock(st.mtx);
    size_t const n = st.entries.size();
    size_t const start = (n > maxCount) ? (n - maxCount) : 0;
    return std::vector<LogEntry>(st.entries.begin() + static_cast<std::ptrdiff_t>(start), st.entries.end());
}

inline void clearLogs() {
    auto& st = logStore();
    {
        std::lock_guard<std::mutex> lock(st.mtx);
        st.entries.clear();
        ++st.version;
    }
    logInfo("Log buffer cleared");
}

inline std::string readLatestGeodeLogTail(size_t maxBytes = 6144) {
    std::error_code ec;
    std::filesystem::path const cfgDir(geode::Mod::get()->getConfigDir().string());
    std::filesystem::path const logsDir = cfgDir.parent_path().parent_path() / "logs";
    if (!std::filesystem::exists(logsDir, ec) || !std::filesystem::is_directory(logsDir, ec)) {
        return "(Geode logs directory not found: " + logsDir.string() + ")\n";
    }

    std::filesystem::path latestFile;
    std::filesystem::file_time_type latestTime{};
    bool found = false;

    for (auto const& entry : std::filesystem::directory_iterator(logsDir, ec)) {
        if (ec) break;
        if (!entry.is_regular_file(ec)) continue;
        auto const p = entry.path();
        if (p.extension() != ".log") continue;
        auto const wt = entry.last_write_time(ec);
        if (ec) continue;
        if (!found || wt > latestTime) {
            latestTime = wt;
            latestFile = p;
            found = true;
        }
    }

    if (!found) {
        return "(No .log files found in " + logsDir.string() + ")\n";
    }

    std::ifstream in(latestFile, std::ios::binary | std::ios::ate);
    if (!in) {
        return "(Failed to open " + latestFile.string() + ")\n";
    }
    auto const totalSize = static_cast<size_t>(in.tellg());
    size_t const readLen = std::min(totalSize, maxBytes);
    in.seekg(static_cast<std::streamoff>(totalSize - readLen), std::ios::beg);
    std::string buf(readLen, '\0');
    in.read(buf.data(), static_cast<std::streamsize>(readLen));

    // Пропускаем обрезанную первую строку при чтении хвоста
    if (totalSize > readLen) {
        auto nl = buf.find('\n');
        if (nl != std::string::npos && nl + 1 < buf.size()) {
            buf = buf.substr(nl + 1);
        }
    }
    return "File: " + latestFile.filename().string() + "\n" + buf;
}

inline std::string buildFullLogReport() {
    auto const& s = state();
    auto const ws = cocos2d::CCDirector::get()->getWinSize();
    float const csf = cocos2d::CCDirector::get()->getContentScaleFactor();

#if defined(GEODE_IS_IOS)
    char const* plat = "iOS";
#elif defined(GEODE_IS_ANDROID)
    char const* plat = "Android";
#elif defined(GEODE_IS_WINDOWS)
    char const* plat = "Windows";
#elif defined(GEODE_IS_MACOS)
    char const* plat = "macOS";
#else
    char const* plat = "Unknown";
#endif

    std::string out;
    out.reserve(8192);
    out += "=== Nightmare Client v2.3.0 Diagnostic Log ===\n";
    out += fmt::format("Platform: {} | WinSize: {:.0f}x{:.0f} | ScaleFactor: {:.2f}\n", plat, ws.width, ws.height, csf);
    out += fmt::format("Design Style: {} ({}) | Theme: {} | Radius: {:.0f}px\n",
                       designStyleName(s.designStyle), s.designStyle,
                       THEMES[std::clamp(s.themeIdx, 0, 7)].name, s.menuRadius);
    out += fmt::format("Stretch Screen: {} ({:.2f}x / {:.2f}y) | TPS: {} (Bypass: {})\n",
                       on(F::StretchScreen) ? "ON" : "OFF", s.stretchX, s.stretchY,
                       s.customTps, on(F::TpsBypass) ? "ON" : "OFF");
    out += fmt::format("Wallpaper: {} | Quality: {} | Opacity: {:.0f}% | Path: {}\n",
                       on(F::CustomWallpaper) ? "ON" : "OFF", s.gifQuality, s.gifOpacity * 100.f,
                       s.customBgPath.empty() ? "(none)" : s.customBgPath);
    out += fmt::format("Config Dir: {}\n", geode::Mod::get()->getConfigDir().string());

    out += "\n--- Nightmare Client Events ---\n";
    auto const logs = recentLogs(200);
    if (logs.empty()) {
        out += "(no events yet)\n";
    } else {
        for (auto const& e : logs) {
            out += fmt::format("[{}] [{}] {}\n", e.time, e.level, e.text);
        }
    }

    out += "\n--- Geode Latest Log (Tail) ---\n";
    out += readLatestGeodeLogTail(6144);
    return out;
}

} // namespace mm
