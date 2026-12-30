#ifndef IMGUI_OVERLAY_HPP_INCLUDED
#define IMGUI_OVERLAY_HPP_INCLUDED

#include <array>
#include <vector>
#include <atomic>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <chrono>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <utility>

#include "vulkan_include.hpp"
#include "logical_device.hpp"
#include "keyboard_input.hpp"
#include "overlay/effect_compile_jobs.hpp"
#include "overlay/folder_listing.hpp"
#include "overlay/folder_looks.hpp"
#include "overlay/pack_search.hpp"
#include "effects/params/effect_param.hpp"
#include "config_serializer.hpp"
#include "gpu_assignment.hpp"
#include "frame_generation.hpp"
#include "latency_stats.hpp"
#include "mako_config.hpp"
#include "mako_status.hpp"
#include "settings_manager.hpp"
#include "reshade_parser.hpp"
#include "overlay/overlay_renderer.hpp"
#include "overlay/overlay_style.hpp"
#include "overlay/frame_layout.hpp"
#include "overlay/gpu_readings.hpp"
#include "overlay/hud.hpp"
#include "overlay/desktop_scale.hpp"

struct ImGuiContext;

namespace vkBasalt
{
    inline bool isPrintableAscii(unsigned int c)
    {
        return c >= 32 && c < 127;
    }

    void renderShaderTestResults(const std::vector<ShaderTestResult>& results);

    class Effect;
    class EffectRegistry;
    struct LogicalSwapchain;

    struct GlobalDefinitionDraft
    {
        char        name[64]  = "";
        char        value[64] = "";
        std::string error;
    };

    struct OverlayGpu
    {
        uint32_t    number = 0;
        std::string id;
        std::string name;
        std::string status;
        bool        runsChain = false;
    };

    struct HelperCopies
    {
        uint32_t gpu       = 0;
        float    inMs      = -1.0f;
        float    effectsMs = -1.0f;
        float    outMs     = -1.0f;
    };

    struct LatencyInputs
    {
        std::vector<double>  lastSecondMs;
        std::vector<double>  lastTenSecondsMs;
        std::optional<std::vector<double>> shownLastSecondMs;
        std::optional<std::vector<double>> shownLastTenSecondsMs;
        bool                 effectsOn           = true;
        bool                 effectTimingSetting = false;
        bool                 effectTimingOn      = false;
        std::optional<float> effectsSpanMilliseconds;
        bool                 handsOff = false;
        std::optional<float> roundTripMilliseconds;
        std::vector<uint32_t> tripGpus;
        std::vector<std::pair<uint32_t, VkPhysicalDevice>> chainGpus;
        std::vector<HelperCopies> helperCopies;
        bool                 rowsAfterReturn = false;
    };

    struct OverlayWarning
    {
        std::string words;
        std::string detail;
    };

    enum class OverlaySection
    {
        Effects,
        FrameGeneration,
        Scaling,
        Gpus,
        Performance,
        Shaders,
        Keys,
        Settings,
        Debug
    };

    struct OverlayState
    {
        std::vector<std::string> currentConfigEffects;
        std::vector<std::string> defaultConfigEffects;
        std::map<std::string, std::string> effectPaths;
        std::map<std::string, float> effectGpuMilliseconds;
        std::string configFileName;
        bool effectsEnabled = true;
        std::vector<OverlayGpu> gpus;
        std::vector<OverlayGpu> addableGpus;
    };

    class ImGuiOverlay
    {
    public:
        explicit ImGuiOverlay(LogicalDevice* device);
        ~ImGuiOverlay();

        void toggle();
        void toggleFrameGeneration();
        std::optional<uint32_t> frameGenerationMultiplierHere();
        std::optional<AdaptiveTarget> frameGenerationAdaptiveHere();
        void setPreviewing(bool held) { previewingByKey = held; }
        bool isPreviewing() const { return previewingByKey || previewingByMouse; }
        void switchOff(const std::string& why);
        bool isVisible() const { return visible; }
        bool holdsShortcuts() const { return visible && shortcutsHeld; }
        bool showsCard(OverlaySection section) const
        {
            return visible && !isPreviewing() && openSection == section && !(section == OverlaySection::Effects && inSelectionMode);
        }
        bool showsRoundTrip() const;
        bool addsEffects() const { return visible && !isPreviewing() && openSection == OverlaySection::Effects && inSelectionMode; }
        void setEffectsEnabled(bool on) { state.effectsEnabled = on; }
        void setFirstLaunchOfTheGame(bool first) { firstLaunchOfTheGame = first; }

        void updateState(OverlayState newState);

        using ChainCompiles = std::function<std::vector<EffectCompileJobs::Compile>(const std::vector<std::string>& effectNames)>;
        void setChainCompiles(ChainCompiles provider) { chainCompiles = std::move(provider); }
        void processAddedEffects();
        void cancelAddedEffects() { effectCompileJobs.cancel(); }

        std::vector<std::unique_ptr<EffectParam>> getModifiedParams();
        bool hasModifiedParams() const { return applyRequested; }
        void clearApplyRequest()
        {
            applyRequested  = false;
            paramsDirty     = false;
            waitingForApply = false;
        }

        bool hasPendingConfig() const { return !pendingConfigPath.empty(); }
        std::string getPendingConfigPath() const { return pendingConfigPath; }
        void clearPendingConfig() { pendingConfigPath.clear(); }

        bool hasToggleEffectsRequest() const { return toggleEffectsRequested; }
        bool takeCloseRequest() { return std::exchange(closeRequested, false); }
        bool takeOffInThisRunRequest() { return std::exchange(offInThisRunRequested, false); }
        void comeBackInThisRun();
        void clearToggleEffectsRequest() { toggleEffectsRequested = false; }

        void setEffectRegistry(EffectRegistry* registry) { pEffectRegistry = registry; }

        void setGameProfile(const std::string& gameName, const std::string& profileName, const std::string& profilePath)
        {
            activeGameName = gameName;
            activeProfileName = profileName;
            activeProfilePath = profilePath;
        }

        void markDirty() { paramsDirty = true; lastChangeTime = std::chrono::steady_clock::now(); }
        void markEdited() { markDirty(); markDefinitionsEdited(); }
        void markDefinitionsEdited() { profileDirty = true; saveFailed = false; lastChangeTime = std::chrono::steady_clock::now(); }
        void markDefinitionChanged() { markDefinitionsEdited(); waitingForApply = true; }
        void requestApply() { applyRequested = true; }
        void settleEdits();

        bool hasSettingsSaved() const { return settingsSaved; }
        void clearSettingsSaved() { settingsSaved = false; }

        bool hasShaderPathsChanged() const { return shaderPathsChanged; }
        void clearShaderPathsChanged() { shaderPathsChanged = false; }

        std::vector<std::string> getActiveEffects() const;

        const std::vector<std::string>& getSelectedEffects() const;

        void setSelectedEffects(const std::vector<std::string>& effects,
                                const std::vector<std::string>& disabledEffects = {});

        struct Frame
        {
            VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
            VkFence         fence         = VK_NULL_HANDLE;
        };
        Frame drawFrame(LogicalSwapchain& swapchain, uint32_t imageIndex);

        void     prepareSwapchain(LogicalSwapchain& swapchain);
        void     followSwapchain(VkExtent2D extent);
        void     detach(const SwapchainOverlay& overlay);
        uint64_t drawPatienceNs() const;

    private:
        void waitForAllDraws();

        void renderAddEffectsView();
        void renderSettingsView();
        void renderShaderManagerView();
        void renderPage(OverlaySection section, const KeyboardState& keyboard);
        struct PathPicker
        {
            OverlaySection                          section;
            std::string                             title;
            std::string                             fileEnding;
            std::function<void(const std::string&)> chosen;
            std::vector<std::string>                startAt = {};
            FolderListing                           here    = {};
            std::string                             problem = {};
            std::string                             asked   = {};
            std::chrono::steady_clock::time_point   askedAt = {};
        };
        void pickPath(PathPicker wanted, const std::string& from);
        void openPickerFolder(const std::string& folder);
        void openPickerStart();
        void takePickerFolder();
        void closePicker();
        void renderPathPicker();
        void addShaderPack(const std::string& folder);
        void saveShaderPacks();
        void takeSearchedPacks();
        void renderShaderTestSection();
        void startShaderTest();
        void processShaderTest();
        void renderMainView(const KeyboardState& keyboard);
        void buildFrame(const KeyboardState& keyboard);
        void renderGpusView();
        struct FrameGenerationState
        {
            FrameGenerationLayer layer = FrameGenerationLayer::LsfgVk;
            std::string          blocker;
            bool                 notInstalled = false;
            bool                 on           = false;
            bool                 live         = false;
            bool                 loadsNextLaunch = true;
            std::string          unavailable;
            std::string          paused;
        };
        FrameGenerationState frameGenerationState();
        FrameGenerationLayer profileFrameGenerationLayer();
        bool                 frameGenerationLayerInstalled(FrameGenerationLayer layer) const;
        void                 renderFrameGenerationView();
        void                 renderLayerChoice(const FrameGenerationTab* chosen, bool waits);
        const FrameGenerationTab* frameGenerationTabChosen(FrameGenerationLayer layer);
        std::string          frameGenerationTabGreyed(const FrameGenerationTab& tab);
        std::string          frameGenerationTabDllMissing(const FrameGenerationTab& tab);
        void                 chooseFrameGenerationTab(const FrameGenerationTab& tab);
        void                 renderFrameGenerationGpuRow(const FrameGenerationTab* chosen, bool gpuWaits);
        void                 refreshMakoStatus();
        MakoScalingShown     makoScaling();
        void                 renderLsfgBody(bool flipped, bool on, bool live, const std::vector<std::string>& waiting);
        void                 renderFrameOrderNote();
        void renderFrameGenerationGlobals();
        void useLsfgDll(const std::string& file);
        void renderPipelineStrip();
        bool                 readMakoOnce();
        void                 refreshMakoFile(bool now);
        void                 useMakoFile(const std::optional<MakoFile>& file);
        void                 saveMako(const std::optional<MakoGlobal>& global, const std::optional<MakoProfile>& profile);
        const MakoProfile*   makoProfileInUse() const;
        bool                 makoLiveHere() const;
        MakoPowerSource      makoEditedSet(const MakoProfile& profile) const;
        std::string          makoBlocker(bool& notInstalled);
        std::string          makoModelMissing(const std::string& model);
        const MakoSettings*  makoGeneratingHere();
        std::optional<uint32_t> makoMultiplierHere();
        std::optional<AdaptiveTarget> makoAdaptiveHere();
        std::vector<std::string> makoWaiting(const MakoProfile* inUse);
        MakoSettings             makoSettingsAtStart() const;
        void                 switchMako(bool MakoSettings::*setting, bool on);
        std::optional<MakoGlobal> makoGlobalWithDll(const MakoSettings& written);
        void                 setMakoGpu(const std::optional<std::string>& gpu);
        MakoGpus             makoGpus();
        std::optional<MakoGpuClaim> makoGpuClaimHere();
        std::optional<std::string> makoGpuElsewhere();
        void                 renderMakoBody(bool flipped, bool on, const std::vector<std::string>& waiting);
        void                 renderMakoGlobals();
        void                 renderScalingView();
        void exportReport();
        void renderGlobalDefinitionsView();
        void renderEffectRows(const std::string& effectName);
        void saveFrameGeneration(const std::optional<FrameGenerationGlobal>& global, const std::optional<FrameGenerationProfile>& profile);
        bool readFrameGenerationOnce();
        void refreshFrameGenerationFile(bool now);
        void frameGenerationAssignmentsChanged(const std::string& renamedFrom);
        std::vector<std::string> frameGenerationGlobalsWaiting() const;
        std::string frameGenerationBlocker(bool& notInstalled);
        std::string frameGenerationBlocker(FrameGenerationLayer layer, bool& notInstalled);
        const FrameGenerationProfile* frameGenerationProfileInUse() const;
        bool frameGenerationLiveHere() const;
        bool effectsAfterFrameGenerationSaved();
        void renderGpuMenu(const std::string& effectName, uint32_t gpuBefore);
        void renderGpuChoices(const std::string& effectName, uint32_t gpuBefore);
        void changeGpus(const std::vector<GpuListEntry>& list, const std::vector<std::pair<std::string, uint32_t>>& rows);
        void renderGpuReadings();
        void renderRoundTrip();
        void         renderFrameHeader(const FrameLayout& layout, const OverlayPalette& palette);
        void         renderProfilePicker(const LayoutRect& rect, const OverlayPalette& palette);
        void         renderRail(const FrameLayout& layout, const OverlayPalette& palette, const FrameGenerationState& fg);
        void         renderStatusLine(const FrameLayout& layout, const OverlayPalette& palette);
        void         renderWarnings(const FrameLayout& layout, const std::vector<OverlayWarning>& warnings, const OverlayPalette& palette);
        void         renderEffectsHeading();
        void         renderSafeAntiCheat();
        std::vector<OverlayWarning> overlayWarnings() const;
        void         renderKeysCard(const KeyboardState& keyboard);
        void         applyLook(float scale);
        DesktopScale desktopScale() const;
        void saveOverlaySettings();
        void renderLatencyView();
        void renderDebugView();
        struct EffectsRunning
        {
            size_t on  = 0;
            size_t run = 0;
        };
        EffectsRunning effectsRunning();
        bool launchNoticeShowing(std::chrono::steady_clock::time_point now);
        void renderLaunchNotice(std::chrono::steady_clock::time_point now);
        bool hudShowing() const;
        bool cardsDrawn() const { return visible && !isPreviewing(); }
        std::optional<std::string> fixedConfigFile() const;
        void renderHud();
        std::vector<HudGpu> hudGpus();
        const GpuReadings&  freshGpuReadings(std::chrono::milliseconds interval, bool usersAsked = false);
        bool shortNoticeShowing(std::chrono::steady_clock::time_point now);
        void renderShortNotice(std::chrono::steady_clock::time_point now);
        void renderNotice(const char* title, const std::string& line, bool problem, const char* mapName, std::chrono::steady_clock::time_point start,
                          float duration, std::chrono::steady_clock::time_point now);
        void switchFrameGeneration(bool on);

        LogicalDevice* pLogicalDevice;
        ImGuiContext*  context = nullptr;
        EffectRegistry* pEffectRegistry = nullptr;
        std::unique_ptr<OverlayRenderer>     renderer;
        OverlayFonts                         fonts;
        ImGuiStyle                           baseStyle;
        OverlayColours                       colours;
        float                                appliedScale      = 0.0f;
        bool                                 previewingByKey   = false;
        bool                                 previewingByMouse = false;
        bool                                 profileMenuWasOpen = false;
        bool                                 profileMenuClosedByPress = false;
        float                                frameShown        = 1.0f;
        std::optional<std::chrono::steady_clock::time_point> appliedAt;
        std::vector<WaylandOutputFacts>      desktopOutputs;
        std::optional<float>                 desktopXftDpi;
        std::vector<const SwapchainOverlay*> attached;
        float                                averageFrameMs = 8.0f;
        OverlayState state;
        LatencyInputs latency;
        struct PendingEffect
        {
            std::string instanceName;
            std::string effectType;
        };
        std::vector<PendingEffect> pendingAddEffects;
        size_t                     pendingShown = 0;
        bool                       accentUnsaved = false;
        void startAddedEffects(EffectAddBatch batch);
        bool inSelectionMode = false;
        std::optional<size_t> insertPosition;
        char addEffectsSearch[64] = "";
        GlobalDefinitionDraft globalDefinitionDraft;

        std::optional<PathPicker>  pathPicker;
        FolderLooks<FolderListing> pickerLooks;

        FolderLooks<PackFolders> packLooks;
        std::vector<std::string> shaderMgrParentDirs;
        std::string              shaderMgrRescanProblem;
        bool                     shaderMgrSaveFailed = false;
        std::vector<std::string> shaderMgrShaderPaths;
        std::vector<std::string> shaderMgrTexturePaths;
        bool shaderMgrInitialized = false;

        bool shaderTestRunning = false;
        bool shaderTestComplete = false;
        size_t shaderTestCurrentIndex = 0;
        int shaderTestDuplicateCount = 0;
        struct ShaderTestJob
        {
            std::string effectName;
            std::string filePath;
        };
        std::vector<ShaderTestJob> shaderTestQueue;
        std::vector<ShaderTestResult> shaderTestResults;
        struct ShaderTestRun
        {
            std::mutex                    mutex;
            std::vector<ShaderTestResult> finished;
            std::atomic<bool>             cancelled{false};
        };
        std::shared_ptr<ShaderTestRun> shaderTestRun;
        std::future<void>              shaderTestDone;
        void stopShaderTest();
        std::set<std::string> depthEffectPaths;

        enum class KeyBinding
        {
            None,
            Toggle,
            Reload,
            Overlay,
            Preview,
            FrameGeneration
        };
        struct LayerKeyBinding
        {
            const char*                             label;
            const char*                             tooltip;
            std::string                             key;
            std::function<void(const std::string&)> set;
            KeyBinding                              id;
        };
        static std::vector<LayerKeyBinding> layerKeyBindings();
        KeyBinding listeningForKey = KeyBinding::None;
        std::string keyBindingProblem;
        std::string listeningRow;
        std::string rowKeyProblem;
        bool shortcutsHeld = false;
        std::vector<KeyUse> keysInUse() const;
        static std::string rowKeyAction(const std::string& label) { return "the key of " + label; }
        void bindRowKey(const KeyboardState& keyboard);
        bool settingsSaved = false;
        bool settingsSaveFailed = false;
        bool shaderPathsChanged = false;

        int debugWindowTab = 0;
        bool  debugLogFilters[static_cast<size_t>(LogLevel::None)] = {false, false, true, true, true};
        bool& logFilter(LogLevel level)
        {
            return debugLogFilters[static_cast<size_t>(level)];
        }
        char debugLogSearch[128] = "";
        std::optional<size_t> dragSourceIndex;
        std::optional<size_t> dragTargetIndex;
        bool isDragging = false;
        bool applyRequested = false;
        bool toggleEffectsRequested = false;
        bool closeRequested         = false;
        bool        hudLogged             = false;
        bool        hudGpuLogged          = false;
        std::unique_ptr<GpuReadings> gpuReadings;
        std::string exportedReport;
        bool        offInThisRunRequested = false;
        bool        comeBackSwitchPending = false;
        std::string profileBeforeOff;
        std::string comeBackProfile;
        bool paramsDirty = false;
        bool waitingForApply = false;
        std::chrono::steady_clock::time_point lastChangeTime;
        bool visible = false;
        bool firstLaunchOfTheGame = false;
        bool launchNoticeOver = false;
        bool launchNoticeProblem = false;
        std::optional<std::chrono::steady_clock::time_point> launchNoticeStart;
        std::string launchNoticeLine;
        std::optional<std::chrono::steady_clock::time_point> shortNoticeStart;
        std::string shortNoticeLine;
        bool shortNoticeProblem = false;
        uint32_t frameGenerationOnMultiplier = 0;
        std::string frameGenerationGpuName;
        bool initialized = false;
        bool backendInitialized = false;
        std::optional<OverlaySection> openSection = OverlaySection::Effects;
        uint32_t currentWidth = 1920;
        uint32_t currentHeight = 1080;
        VkFormat currentFormat = VK_FORMAT_UNDEFINED;
        uint32_t currentImageCount = 0;
        std::string pendingConfigPath;

        std::string activeGameName;
        bool                                  frameGenerationRead = false;
        std::optional<LsfgFile>               frameGenerationFile;
        std::optional<std::filesystem::file_time_type> frameGenerationFileTime;
        Poll                                           frameGenerationPoll{lsfgFilePollInterval};
        std::string                           frameGenerationFileProblem;
        std::optional<std::string>            frameGenerationProfileHere;
        std::string                           frameGenerationProblem;
        std::optional<FrameGenerationProfile> frameGenerationDraft;
        std::optional<FrameGenerationProfile> frameGenerationAtStart;
        std::optional<FrameGenerationGlobal>  frameGenerationGlobalAtStart;
        std::optional<DllStatus>          frameGenerationDll;
        VkColorSpaceKHR                       swapchainColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
        std::set<VkColorSpaceKHR>             unconvertedColourSpaces;
        VkPresentModeKHR                      swapchainPresentMode = VK_PRESENT_MODE_FIFO_KHR;
        VkImageUsageFlags                     swapchainAppUsage    = 0;
        VkImageUsageFlags                     swapchainUsage       = 0;
        uint32_t                              swapchainMinImages   = 0;
        bool                                  swapchainMutable     = false;
        std::string chainCrossings;
        std::string                                        frameOrderProfilePath;
        bool                                               effectsAfterFrameGeneration = false;
        std::optional<FrameGenerationLayer>                frameGenerationLayerChoice;
        bool                                               makoRead = false;
        std::optional<MakoFile>                            makoFile;
        std::optional<std::filesystem::file_time_type>     makoFileTime;
        Poll                                               makoFilePoll{makoFilePollInterval};
        std::string                                        makoFileProblem;
        std::optional<std::string>                         makoProfileHere;
        std::string                                        makoProblem;
        std::optional<MakoProfile>                         makoDraft;
        std::optional<MakoProfile>                         makoAtStart;
        std::optional<MakoGlobal>                          makoGlobalAtStart;
        std::optional<DllStatus>                           makoDll;
        PowerSupplies                                      powerSupplies;
        Poll                                               powerPoll{makoPowerPollInterval};
        std::optional<MakoPowerSource>                     makoTab;
        bool                                               makoFgChecked = false;
        std::string                                        tilesLogged;
        std::optional<std::string>                         makoFgGone;
        MakoStatusRead                                     makoStatus;
        Poll                                               makoStatusPoll{makoFilePollInterval};
        std::optional<uint64_t>                            startTicks;
        std::string activeProfileName;
        std::string activeProfilePath;
        bool profileDirty = false;
        std::vector<std::string> profileUndo;
        std::string              profileUndoPath;
        bool saveFailed = false;
        std::vector<std::string>                         profileList;
        std::map<std::string, std::vector<std::string>> profileGames;
        bool                                             profileListStale = true;
        void                                             refreshProfileList();

        void autoSaveProfile();
        void undoProfileChange();
        void markLiveValuesChanged();
        void markEffectValuesChanged(const std::string& effectName);
        void collectSaveData(
            std::vector<std::string>& effects,
            std::vector<std::string>& disabledEffects,
            std::vector<ConfigParam>& params,
            std::map<std::string, std::string>& effectPaths,
            std::vector<PreprocessorDefinition>& allDefs,
            std::set<std::string>& liveParameterKeys);

        ChainCompiles     chainCompiles;
        EffectCompileJobs effectCompileJobs;
        std::optional<std::chrono::steady_clock::time_point> compilingSince;
    };

}

#endif
