#pragma once
#include <Geode/Geode.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace mm {

// ---------- Полный список функций ----------
enum class F : int {
    Noclip, Jump,                         // Player
    Safe, AutoSafe,                       // Protection
    Hitboxes, NoDeath,                    // Level
    TpsBypass,                            // Level (TPS Bypass — ввод с клавиатуры)
    Overlay, ShowFPS, HidePlayer, HideAttempts, NoShake, NoMirror,
    RainbowIcon, RainbowBG, UnlockAll,    // Visuals
    CustomWallpaper,                      // Themes: свои обои (Image / GIF)
    BtnHideInGame,                        // Client: скрывать кнопку L во время игры
    BtnShowInPause,                       // Client: показывать кнопку L в паузе
    OvPercent, OvCPS, OvTps, OvAttempts, OvStatus, OvBg, // Под-настройки Overlay
    COUNT
};
inline constexpr size_t FCOUNT = static_cast<size_t>(F::COUNT);

inline char const* key(F x) {
    static constexpr char const* K[] = {
        "noclip", "jump", "safe_manual", "autosafe",
        "hitboxes", "nodeath",
        "tpsbypass",
        "overlay", "showfps", "hideplayer", "hideattempts", "noshake", "nomirror",
        "rainbowicon", "rainbowbg", "unlockall",
        "customwallpaper",
        "btnhideingame", "btnshowinpause",
        "ov_percent", "ov_cps", "ov_tps", "ov_attempts", "ov_status", "ov_bg"
    };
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
        case F::ShowFPS: return "Show FPS";
        case F::HidePlayer: return "Hide Player";
        case F::HideAttempts: return "Hide Attempts";
        case F::NoShake: return "No Shake";
        case F::NoMirror: return "No Mirror";
        case F::RainbowIcon: return "Rainbow Icon";
        case F::RainbowBG: return "Rainbow BG";
        case F::UnlockAll: return "Unlock All Icons";
        case F::CustomWallpaper: return "Wallpaper / GIF";
        case F::BtnHideInGame: return "Hide L-Btn in Game";
        case F::BtnShowInPause: return "Show L-Btn in Pause";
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

// ---------- Material 3 Expressive Spring Physics ----------
// Две категории из гайда M3 Expressive:
// - Spatial: позиция, масштаб, морфинг углов (с пружинным отскоком)
// - Effects: цвет, прозрачность (плавно без отскока, damping = 1.0)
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
        if (std::abs(value - target) < 0.0008f && std::abs(velocity) < 0.0025f) {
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
};

// ---------- Material 3 Expressive ColorScheme ----------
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

// 8 тональных пресетов Material 3 Expressive
inline constexpr std::array<ThemePreset, 8> THEMES{{
    {"Loon Violet",    {20, 18, 24},  {31, 28, 38},  {208, 188, 255}, {235, 230, 242}},
    {"AMOLED Mono",    {8,  9,  12},  {20, 21, 26},  {224, 228, 238}, {244, 245, 250}},
    {"Azure Sky",      {15, 20, 27},  {25, 33, 44},  {148, 202, 255}, {230, 238, 248}},
    {"Sakura Bloom",   {25, 17, 22},  {39, 27, 35},  {255, 176, 212}, {246, 232, 240}},
    {"Emerald Mint",   {14, 22, 19},  {23, 35, 31},  {122, 235, 184}, {228, 245, 238}},
    {"Crimson Berry",  {25, 16, 18},  {39, 25, 28},  {255, 146, 160}, {246, 232, 234}},
    {"Amber Sunset",   {24, 19, 14},  {38, 31, 23},  {255, 198, 128}, {246, 238, 228}},
    {"Custom Palette", {20, 18, 24},  {31, 28, 38},  {208, 188, 255}, {235, 230, 242}}
}};

inline constexpr std::array<float, 6> SPEEDS{0.25f, 0.5f, 0.75f, 1.f, 1.5f, 2.f};

struct State {
    std::array<bool, FCOUNT> f{};
    int speedIdx = 3;
    int customTps = 240;
    float rainbowSpeed = 0.25f;

    int particleType = 0;        // 0 = Off, 1 = Snow, 2 = Leaves, 3 = Sakura
    int themeIdx = 0;            // 0..6 = Пресеты, 7 = Custom Palette
    float menuRadius = 24.0f;    // M3 Expressive Extra Large container radius
    int motionScheme = 1;        // 0 = Expressive, 1 = Balanced (Expressive-light), 2 = Standard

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
    float btnRadius = 13.0f;     // M3 Expressive squircle FAB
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

inline MotionSpec motion() {
    switch (state().motionScheme) {
        case 0: // Expressive (bouncy & playful)
            return { 460.f, 0.58f, 680.f, 0.60f, 820.f, 1.0f };
        case 2: // Standard (functional, minimal overshoot)
            return { 620.f, 0.96f, 860.f, 0.98f, 1050.f, 1.0f };
        case 1: // Balanced (Expressive-light — default)
        default:
            return { 540.f, 0.74f, 760.f, 0.76f, 920.f, 1.0f };
    }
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

    bool const darkTheme = luminance(surf) < 0.5f;
    cocos2d::ccColor3B const liftTarget = darkTheme ? cocos2d::ccColor3B{255, 255, 255} : cocos2d::ccColor3B{0, 0, 0};

    ColorScheme cs{};
    cs.surface                 = surf;
    cs.surfaceContainerLow     = mixColor(surf, card, 0.55f);
    cs.surfaceContainer        = card;
    cs.surfaceContainerHigh    = mixColor(card, mixColor(liftTarget, prim, 0.30f), darkTheme ? 0.09f : 0.06f);
    cs.surfaceContainerHighest = mixColor(card, mixColor(liftTarget, prim, 0.25f), darkTheme ? 0.17f : 0.12f);

    cs.primary                 = prim;
    cs.onPrimary               = (luminance(prim) > 0.56f) ? mixColor(surf, {18, 16, 26}, 0.55f) : cocos2d::ccColor3B{255, 255, 255};
    cs.primaryContainer        = mixColor(card, prim, darkTheme ? 0.30f : 0.24f);
    cs.onPrimaryContainer      = (luminance(cs.primaryContainer) > 0.56f) ? cocos2d::ccColor3B{22, 20, 30} : mixColor(prim, {255, 255, 255}, 0.65f);

    cs.secondaryContainer      = mixColor(cs.surfaceContainerHigh, prim, 0.12f);
    cs.onSecondaryContainer    = mixColor(onSurf, prim, 0.22f);

    cs.onSurface               = onSurf;
    cs.onSurfaceVariant        = mixColor(onSurf, surf, 0.38f);
    cs.outline                 = mixColor(onSurf, surf, 0.54f);
    cs.outlineVariant          = mixColor(onSurf, surf, 0.78f);

    cs.error                   = {255, 118, 126};
    cs.onError                 = {46, 12, 16};
    cs.errorContainer          = mixColor(card, {235, 68, 82}, 0.30f);
    cs.onErrorContainer        = {255, 214, 218};

    cs.safe                    = {116, 232, 166};
    cs.safeContainer           = mixColor(card, {48, 185, 114}, 0.28f);
    cs.onSafeContainer         = {206, 252, 224};

    return cs;
}

// Совместимые обёртки
inline cocos2d::ccColor3B themeBg()     { return colors().surface; }
inline cocos2d::ccColor3B themeCard()   { return colors().surfaceContainer; }
inline cocos2d::ccColor3B accent()      { return colors().primary; }
inline cocos2d::ccColor3B sliderColor() { return colors().primary; }
inline cocos2d::ccColor3B themeText()   { return colors().onSurface; }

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
    m->setSavedValue<int>("particleType", s.particleType);
    m->setSavedValue<int>("themeIdx", s.themeIdx);
    m->setSavedValue<double>("menuRadius", s.menuRadius);
    m->setSavedValue<int>("motionScheme", s.motionScheme);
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
    s.particleType = std::clamp(m->getSavedValue<int>("particleType", 0), 0, 3);
    s.themeIdx = std::clamp(m->getSavedValue<int>("themeIdx", 0), 0, 7);
    s.menuRadius = std::clamp(static_cast<float>(m->getSavedValue<double>("menuRadius", 24.0)), 10.f, 28.f);
    s.motionScheme = std::clamp(m->getSavedValue<int>("motionScheme", 1), 0, 2);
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

} // namespace mm
