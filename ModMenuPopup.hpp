#pragma once
#include <Geode/Geode.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/file.hpp>
#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "GifDecoder.hpp"
#include "Settings.hpp"

using namespace geode::prelude;

class ModMenuPopup : public geode::Popup {
protected:
    static constexpr int TAB_COUNT = 5;

    enum class SubPage { None, Wallpaper, Overlay, Palette, Stretch, Logs };

    struct Particle {
        CCPoint pos;
        CCPoint vel;
        float size;
        float angle;
        float spin;
        float alpha;
    };

    // Живой переключатель с пружинной физикой
    struct SwitchWidget {
        mm::F flag = mm::F::COUNT;
        bool isRisky = false;
        CCDrawNode* drawNode = nullptr;
        CCLabelBMFont* titleLabel = nullptr;
        mm::Spring posSpring;     // Ход бегунка 0..1 с пружиной
        mm::Spring colorSpring;   // Плавный цвет трека/текста без отскока
        mm::Spring squishSpring;  // Морфинг ширины бегунка при переключении
    };

    // Плавный слайдер с непрерывной пружинной интерполяцией значения и ручки
    struct SliderTrack {
        CCRect rect;
        float minVal = 0.f;
        float maxVal = 1.f;
        std::function<float()> getter;
        std::function<void(float)> setter;
        CCDrawNode* drawNode = nullptr;
        CCDrawNode* valPillDraw = nullptr;
        CCLabelBMFont* valLabel = nullptr;
        std::string title;
        std::string suffix;
        bool isInt = false;
        mm::Spring displaySpring; // Непрерывное анимированное значение ползунка (без рывков)
        mm::Spring activeSpring;  // Реакция волны и ручки при перетаскивании
        float lastAppliedVal = -99999.f;
        float lastLabelVal = -99999.f;
        bool dirty = true;
    };

    enum class TouchMode { None, Slider, PaletteSV, PaletteHue };

    struct GifJob {
        std::atomic<bool> done{false};
        std::atomic<bool> cancel{false};
        bool ok = false;
        std::string error;
        gif::Result result;
    };

    int m_currentTab = 0;
    SubPage m_subPage = SubPage::None;
    float m_baseScale = 1.f;
    float m_wavePhase = 0.f;

    // Пружины окна, дока и суб-шита
    mm::Spring m_popupScale;
    mm::Spring m_popupOffsetY;
    mm::Spring m_dockX;
    mm::Spring m_dockStretch;
    mm::Spring m_contentSlideY;
    mm::Spring m_subSheetY;
    std::array<mm::Spring, TAB_COUNT> m_tabIconScale{};

    CCDrawNode* m_scrimNode = nullptr;
    CCDrawNode* m_bgNode = nullptr;
    CCDrawNode* m_wallpaperScrim = nullptr;
    CCDrawNode* m_particleNode = nullptr;
    CCDrawNode* m_dockBgNode = nullptr;
    CCDrawNode* m_tabSlider = nullptr;

    // Постоянные контейнеры и меню (создаются 1 раз в init() для стабильного приоритета касаний на iOS)
    CCNode* m_contentHost = nullptr;
    CCNode* m_contentVisuals = nullptr;
    CCMenu* m_mainCardsMenu = nullptr;

    CCNode* m_subPopupHost = nullptr;
    CCNode* m_subVisuals = nullptr;
    CCMenu* m_subMenu = nullptr;

    // Верхняя панель (только название клиента — без лишних подписей)
    CCDrawNode* m_topBarDraw = nullptr;
    CCLabelBMFont* m_logoLbl = nullptr;
    CCLabelBMFont* m_brandLbl = nullptr;
    CCDrawNode* m_playerChipDraw = nullptr;
    CCLabelBMFont* m_playerNameLbl = nullptr;
    CCDrawNode* m_logsBtnDraw = nullptr;
    CCLabelBMFont* m_logsBtnLbl = nullptr;
    CCDrawNode* m_safePillDraw = nullptr;
    CCLabelBMFont* m_safePillLbl = nullptr;
    CCDrawNode* m_closeBtnDraw = nullptr;

    // Обои / GIF
    CCClippingNode* m_wallpaperClip = nullptr;
    CCDrawNode* m_wallpaperStencil = nullptr;
    CCSprite* m_wallpaperSprite = nullptr;
    std::vector<Ref<CCTexture2D>> m_gifFrames;
    std::vector<float> m_gifDelays;
    size_t m_gifCurFrame = 0;
    float m_gifTimer = 0.f;
    std::string m_loadedBgPath;
    int m_loadedGifQuality = -1;
    std::shared_ptr<GifJob> m_gifJob;
    size_t m_gifUploadIdx = 0;
    std::string m_wallpaperStatus;
    CCLabelBMFont* m_wallpaperStatusLbl = nullptr;
    std::string m_logsStatus;
    CCLabelBMFont* m_logsStatusLbl = nullptr;
    uint64_t m_lastRenderedLogVer = 0;

    // Живое превью кнопки меню во вкладке Client
    CCNode* m_previewBtnRoot = nullptr;
    CCDrawNode* m_previewBtnBg = nullptr;
    CCLabelBMFont* m_previewBtnLbl = nullptr;

    // Живое превью Stretch Screen
    CCDrawNode* m_stretchPreviewDraw = nullptr;
    CCLabelBMFont* m_stretchPreviewLbl = nullptr;

    // Живое превью палитры и HSV-пикер
    bool m_hasPalette = false;
    CCRect m_svRect;
    CCRect m_hueRect;
    CCLayerColor* m_svBase = nullptr;
    CCDrawNode* m_svCursor = nullptr;
    CCDrawNode* m_hueCursor = nullptr;
    CCDrawNode* m_palettePreviewDraw = nullptr;
    CCLabelBMFont* m_palettePreviewLbl = nullptr;

    TouchMode m_touchMode = TouchMode::None;
    int m_activeSliderIdx = -1;
    std::vector<SliderTrack> m_sliders;
    std::vector<SwitchWidget> m_switches;

    std::array<CCLabelBMFont*, TAB_COUNT> m_tabLabels{};
    std::array<CCSprite*, TAB_COUNT> m_tabIcons{};
    std::vector<Particle> m_particles;

    bool init() override;
    void onExit() override;
    void update(float dt) override;

    void reloadCustomWallpaper();
    void startGifDecode(std::string const& path, int quality);
    void cancelGifJob();
    void pollGifJob();
    void fitWallpaperSprite(CCTexture2D* tex);
    void updateWallpaperClipMask();
    void updateCustomWallpaper(float dt);

    void syncMainLayerTransform();
    void commitAllSliders();

    void redrawFrame();
    void redrawTopBar();
    void redrawSafePill();
    void redrawTabSlider();
    void redrawMenuButtonPreview();
    void redrawStretchPreview();
    void rebuildContent(bool animateTransition = false);
    void rebuildSubPopup(bool animateOpen = false);
    void initParticles();

    void drawSectionBox(CCNode* parent, float x, float yTop, float w, float totalH, char const* sectionTitle);
    void addModuleRow(float x, float yRowTop, float w, float rowH, mm::F flag, SubPage subPage, bool drawBottomLine);
    void redrawSwitchWidget(SwitchWidget& sw);

    void addSliderControl(CCNode* host, float x, float y, float w, char const* title, char const* suffix,
                          float minV, float maxV, bool isInt,
                          std::function<float()> getter, std::function<void(float)> setter);
    void refreshSliderVisual(SliderTrack& sl);

    void addSegmentedRow(CCNode* host, CCMenu* menu, float x, float yCenter, float totalW, float h,
                         std::vector<std::string> const& labels, int selectedIdx,
                         SEL_MenuHandler handler, bool highlightRisky = false, int normalIdx = -1,
                         float fontScaleOverride = 0.f);

    void buildVisualPalette(CCNode* host, float x, float y);
    void refreshPaletteVisual();

    void animatePress(CCNode* target);

    bool ccTouchBegan(CCTouch* touch, CCEvent* event) override;
    void ccTouchMoved(CCTouch* touch, CCEvent* event) override;
    void ccTouchEnded(CCTouch* touch, CCEvent* event) override;
    void ccTouchCancelled(CCTouch* touch, CCEvent* event) override;

    void onTab(CCObject* sender);
    void onToggle(CCObject* sender);
    void onOpenSubPage(CCObject* sender);
    void onCloseSub(CCObject* sender);
    void onModInfo(CCObject* sender);
    void onClosePopup(CCObject* sender);

    void onSpeedPill(CCObject* sender);
    void onTpsPreset(CCObject* sender);
    void onDesignStyleSelect(CCObject* sender);
    void onStretchPreset(CCObject* sender);
    void onStretchReset(CCObject* sender);
    void onParticleSelect(CCObject* sender);
    void onThemeSelect(CCObject* sender);
    void onOvCornerSelect(CCObject* sender);
    void onColorSlotSelect(CCObject* sender);
    void onGifQualitySelect(CCObject* sender);
    void updateWallpaperStatusLabel();
    void onImportWallpaper(CCObject* sender);
    void onClearWallpaper(CCObject* sender);
    void onCopyLogs(CCObject* sender);
    void onSaveLogs(CCObject* sender);
    void onClearLogs(CCObject* sender);

public:
    static ModMenuPopup* create();
};
