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
    Glow,                                 // Themes: белое свечение в меню
    LiquidGlass,                          // Themes: стекло Loon Client
    BgBlur,                               // Themes: размытие экрана позади меню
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
        "glow", "liquidglass", "bgblur", "customwallpaper",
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
        case F::Overlay: return "Overlay";
        case F::ShowFPS: return "Show FPS";
        case F::HidePlayer: return "Hide Player";
        case F::HideAttempts: return "Hide Attempts";
        case F::NoShake: return "No Shake";
        case F::NoMirror: return "No Mirror";
        case F::RainbowIcon: return "Rainbow Icon";
        case F::RainbowBG: return "Rainbow BG";
        case F::UnlockAll: return "Unlock All Icons";
        case F::Glow: return "White Glow";
        case F::LiquidGlass: return "Loon Glass";
        case F::BgBlur: return "Screen Blur";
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
        case F::Glow:
        case F::LiquidGlass:
        case F::BgBlur:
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

// ---------- Темы Loon Client ----------
struct ThemePreset {
    char const* name;
    cocos2d::ccColor3B bg;
    cocos2d::ccColor3B card;
    cocos2d::ccColor3B accent;
    cocos2d::ccColor3B text;
};

inline constexpr std::array<ThemePreset, 8> THEMES{{
    {"Loon Frost",        {18, 20, 30}, {28, 32, 46}, {130, 165, 255}, {244, 246, 255}},
    {"Amoled Dark White", {6,  6,  8},  {15, 15, 20}, {242, 244, 250}, {250, 250, 255}},
    {"Obsidian Glass",    {13, 14, 20}, {22, 24, 34}, {160, 145, 255}, {240, 242, 250}},
    {"Sakura Mist",       {24, 16, 26}, {38, 25, 42}, {255, 140, 195}, {252, 240, 248}},
    {"Azure Crystal",     {14, 20, 32}, {22, 32, 50}, {80, 180, 255},  {238, 246, 255}},
    {"Crimson Velvet",    {24, 14, 18}, {38, 22, 28}, {255, 90, 110},  {252, 238, 240}},
    {"Emerald Dew",       {14, 23, 20}, {22, 36, 32}, {80, 235, 170},  {238, 252, 245}},
    {"Custom Palette",    {18, 20, 30}, {28, 32, 46}, {130, 165, 255}, {244, 246, 255}}
}};

inline constexpr std::array<float, 6> SPEEDS{0.25f, 0.5f, 0.75f, 1.f, 1.5f, 2.f};

struct State {
    std::array<bool, FCOUNT> f{};
    int speedIdx = 3;
    int customTps = 240;
    float rainbowSpeed = 0.25f;

    int particleType = 1;        // 0 = Off, 1 = Winter, 2 = Autumn, 3 = Sakura
    int themeIdx = 0;            // 0..6 = Пресеты, 7 = Custom Palette
    float glowIntensity = 0.60f;
    float glassAlpha = 0.80f;
    float bgBlurStrength = 0.80f;
    float menuRadius = 18.0f;
    int pressAnimType = 1;
    float pressAnimPower = 0.88f;

    int gifQuality = 1;          // 0 = 360p, 1 = 640p, 2 = 1080p
    float gifOpacity = 0.65f;
    std::string customBgPath;

    int editSlot = 0;
    float customH[3] = {0.62f, 0.64f, 0.64f};
    float customS[3] = {0.48f, 0.35f, 0.32f};
    float customV[3] = {1.00f, 0.13f, 0.20f};

    float btnX = -1.f;
    float btnY = -1.f;
    float btnOpacity = 0.92f;
    float btnScale = 1.00f;
    float btnRadius = 10.0f;
    bool menuOpen = false;

    int ovCorner = 0;
    float ovScale = 0.85f;
    float ovOpacity = 0.85f;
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

// ---------- Цветовые утилиты ----------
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

inline cocos2d::ccColor3B themeBg() {
    auto& s = state();
    if (s.themeIdx == 7) return hsv(s.customH[1], s.customS[1], std::clamp(s.customV[1], 0.02f, 0.95f));
    return THEMES[std::clamp(s.themeIdx, 0, 6)].bg;
}
inline cocos2d::ccColor3B themeCard() {
    auto& s = state();
    if (s.themeIdx == 7) return hsv(s.customH[2], s.customS[2], std::clamp(s.customV[2], 0.04f, 0.98f));
    return THEMES[std::clamp(s.themeIdx, 0, 6)].card;
}
inline cocos2d::ccColor3B accent() {
    auto& s = state();
    if (s.themeIdx == 7) return hsv(s.customH[0], s.customS[0], std::clamp(s.customV[0], 0.35f, 1.0f));
    return THEMES[std::clamp(s.themeIdx, 0, 6)].accent;
}
inline cocos2d::ccColor3B sliderColor() {
    auto acc = accent();
    if (state().themeIdx == 1 || (acc.r > 215 && acc.g > 215 && acc.b > 215)) {
        return {95, 102, 120};
    }
    return acc;
}
inline cocos2d::ccColor3B themeText() {
    auto& s = state();
    if (s.themeIdx == 7) return {244, 246, 255};
    return THEMES[std::clamp(s.themeIdx, 0, 6)].text;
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
    m->setSavedValue<int>("particleType", s.particleType);
    m->setSavedValue<int>("themeIdx", s.themeIdx);
    m->setSavedValue<double>("glowIntensity", s.glowIntensity);
    m->setSavedValue<double>("glassAlpha", s.glassAlpha);
    m->setSavedValue<double>("bgBlurStrength", s.bgBlurStrength);
    m->setSavedValue<double>("menuRadius", s.menuRadius);
    m->setSavedValue<int>("gifQuality", s.gifQuality);
    m->setSavedValue<double>("gifOpacity", s.gifOpacity);
    m->setSavedValue<std::string>("customBgPath", s.customBgPath);
    m->setSavedValue<int>("pressAnimType", s.pressAnimType);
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
    s.particleType = std::clamp(m->getSavedValue<int>("particleType", 1), 0, 3);
    s.themeIdx = std::clamp(m->getSavedValue<int>("themeIdx", 0), 0, 7);
    s.glowIntensity = std::clamp(static_cast<float>(m->getSavedValue<double>("glowIntensity", 0.60)), 0.f, 1.f);
    s.glassAlpha = std::clamp(static_cast<float>(m->getSavedValue<double>("glassAlpha", 0.80)), 0.40f, 0.96f);
    s.bgBlurStrength = std::clamp(static_cast<float>(m->getSavedValue<double>("bgBlurStrength", 0.80)), 0.f, 1.f);
    s.menuRadius = std::clamp(static_cast<float>(m->getSavedValue<double>("menuRadius", 18.0)), 0.f, 28.f);
    s.gifQuality = std::clamp(m->getSavedValue<int>("gifQuality", 1), 0, 2);
    s.gifOpacity = std::clamp(static_cast<float>(m->getSavedValue<double>("gifOpacity", 0.65)), 0.15f, 1.f);
    s.customBgPath = m->getSavedValue<std::string>("customBgPath", "");
    s.pressAnimType = std::clamp(m->getSavedValue<int>("pressAnimType", 1), 0, 2);
    s.btnX = static_cast<float>(m->getSavedValue<double>("btnX", -1.0));
    s.btnY = static_cast<float>(m->getSavedValue<double>("btnY", -1.0));
    s.btnOpacity = std::clamp(static_cast<float>(m->getSavedValue<double>("btnOpacity", 0.92)), 0.20f, 1.f);
    s.btnScale = std::clamp(static_cast<float>(m->getSavedValue<double>("btnScale", 1.0)), 0.55f, 1.6f);
    s.btnRadius = std::clamp(static_cast<float>(m->getSavedValue<double>("btnRadius", 10.0)), 0.f, 17.f);
    s.ovCorner = std::clamp(m->getSavedValue<int>("ovCorner", 0), 0, 3);
    s.ovScale = std::clamp(static_cast<float>(m->getSavedValue<double>("ovScale", 0.85)), 0.5f, 1.3f);
    s.ovOpacity = std::clamp(static_cast<float>(m->getSavedValue<double>("ovOpacity", 0.85)), 0.2f, 1.f);
    for (int i = 0; i < 3; i++) {
        s.customH[i] = std::clamp(static_cast<float>(m->getSavedValue<double>(fmt::format("cH{}", i), s.customH[i])), 0.f, 1.f);
        s.customS[i] = std::clamp(static_cast<float>(m->getSavedValue<double>(fmt::format("cS{}", i), s.customS[i])), 0.f, 1.f);
        s.customV[i] = std::clamp(static_cast<float>(m->getSavedValue<double>(fmt::format("cV{}", i), s.customV[i])), 0.02f, 1.f);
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

// Реальный множитель времени планировщика. dt, который приходит в update(),
// уже умножен на него, поэтому для "настоящего" dt нужно делить именно на это значение,
// а не на выбранную в меню скорость (она применяется только внутри уровня).
inline float timeScale() {
    return std::max(cocos2d::CCDirector::get()->getScheduler()->getTimeScale(), 0.05f);
}

inline bool& speedApplied() {
    static bool a = false;
    return a;
}

// Вызывается каждый кадр. Трогает таймскейл только если его меняли мы,
// чтобы не затирать значение, выставленное другим модом.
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

// ---------- Игровые переменные: включаем и ОБЯЗАТЕЛЬНО возвращаем обратно ----------
// Исходное значение запоминается в сохранениях мода (-1 = ничего не меняли), поэтому
// откат работает и после перезапуска игры или вылета с включённой функцией.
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

// Вызывать один раз после загрузки сохранения игры (например, при первом MenuLayer::init):
// вернёт переменные, если игра закрылась/упала с включёнными хитбоксами.
inline void restoreGameVars() {
    applyHitboxes();
    applyNoShake();
}

} // namespace mm
