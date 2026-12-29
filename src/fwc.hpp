#pragma once
#include <Geode/Geode.hpp>
#include <string>
#include <vector>
#include <optional>
#include <cstdint>

namespace fwc {

// A single legal-input event extracted from a replay or macro.
struct InputEvent {
    uint64_t frame = 0;        // absolute tick frame
    double subframe = 0.0;     // fractional tick within the frame
    bool pressed = true;       // press or release
    int player = 1;            // 1 or 2 (2P macros)
    int gamemode = 0;          // 0=cube,1=ship,2=ball,3=wave,4=robot,5=spider
    float percent = 0.0f;      // level progress 0..100
    bool orb = false;          // this input taps/holds an orb
    bool dashOrb = false;      // dash orb (releases count in every gamemode)
    bool releaseAfterOrb = false; // robot release immediately after an orb
    bool multiclick = false;
    int clicks = 1;
    std::string note;
};

// A measured frame window attached to an input.
struct WindowMark {
    uint64_t frame = 0;
    double low = 0.0;          // earliest legal tick offset (subframe units)
    double high = 0.0;         // latest legal tick offset
    int window = 0;            // high-low+1 in frames (or subframes if cbf)
    double subframe = 0.0;     // measured subframe position
    bool cbf = false;          // is a CBF window
    bool bufferAssisted = false;
    bool sawtooth = false;     // sawtooth CBF pattern
    bool uncertain = false;    // '?' notation — not fully certain on Absolute
    bool player2 = false;
    bool release = false;
    bool desynced = false;
    bool clampedByNeighbour = false;
    bool unbounded = false;
    bool saturatedLow = false;
    bool saturatedHigh = false;
    bool splitWindow = false;
    bool shared = false;
    bool recovered = false;
    bool multiclick = false;
    bool cbfOnly = false;
    bool hidden = false;
    bool setupGroup = false;
    bool solid = true;
    int holes = 0;
    int setupLow = 0;
    int setupHigh = 0;
    int dependent = 0;
    int dependentMin = 0;
    int dependentMax = 0;
    int inputHz = 0;
    float x = 0.0f;
    float y = 0.0f;
    float warp = 1.0f;
    int clicks = 1;
    int gamemode = 0;
    int hz = 0;
    int colorIndex = 0;
    std::string notation;
    std::string note;
    std::string noteAuto;
    int noteHold = 2;
    float noteFade = 0.5f;
    float noteX = 50.0f, noteY = 75.0f;
    int noteSize = 16;
    float bandLow = 0.0f, bandHigh = 0.0f;
    bool showRange = true;
    bool noteAutoApplied = false;
    bool setupSampled = false;
};

// Result of running the counter over a macro.
struct CountResult {
    std::vector<WindowMark> marks;
    std::vector<InputEvent> unmeasured;
    int measured = 0;
    int skipped = 0;
    int desynced = 0;
    int paired = 0;
    int edged = 0;
    bool warm = false;
};

// Replay / macro parsing.
enum class ReplayFormat { Auto, EchoV4, EchoV5, EchoV6, Gdr2, Tcm };

class ReplayParser {
public:
    static ReplayFormat detect(const std::string& path);
    static std::vector<InputEvent> parse(const std::string& path, ReplayFormat fmt = ReplayFormat::Auto);
    // Returns inputs as {frame, pressed, subframe}. Binary formats are decoded by the native side.
    static std::vector<InputEvent> parseGdr2(const std::string& bytes);
    static std::vector<InputEvent> parseTcm(const std::string& bytes);
};

// Core counting engine — pure logic, testable, no GD objects.
class Engine {
public:
    struct Config {
        int tps = 240;
        int sweepRange = 75;
        int maxFrames = 360;
        int slack = 2;
        int recoveryRange = 2;
        bool subframeProbe = true;
        bool subframeBisect = true;
        bool cbfMode = false;
        int cbfInputHz = 240000;
        bool cbfTickGround = true;
        bool jointSetupSweep = true;
        bool entrySweep = true;
        bool countWide = false;
        bool dependentSearch = true;
        bool edgeCheck = true;
        bool robotSetups = true;
        bool shipSteering = true;
        bool isolatedShifts = true;
        bool swiftLabels = true;
        bool notationCompress = true;
        int notationThreshold = 8;
        bool widePrecision = false;
        int accuracyPreset = 0; // 0=Balanced 1=Accurate 2=Absolute
        int pastInputs = 1;
        bool dependentPairSearch = false;
        bool spamClearance = true;
        float spamMinCps = 9.0f;
        bool waveSpamFix = true;
        bool doubleclickFix = true;
        bool countWave = true;
        bool shipReleases = true;
        bool orbAwareReleaseSkip = true;
        bool deepShipSim = false;
        bool physicsSim = false;
        int stepBatch = 50;
        int workers = 4;
        bool spareRam = false;
        bool skipSwiftSpam = false;
        bool orbFollowThrough = true;
        bool blendCbfColors = true;
        bool sawtoothDetection = true;
        bool autoComments = true;
        int subframeScanPercent = 2;
        int tightThreshold = 4;
        bool countRange = false;
        float rangeFrom = 0.f, rangeTo = 100.f;
        bool fromStart = false;
    };

    explicit Engine(Config cfg = {}) : cfg_(cfg) { applyPreset(); }

    void applyPreset();
    CountResult run(const std::vector<InputEvent>& inputs);

    // Single-window measurement used by the manual tab.
    WindowMark measure(const std::vector<InputEvent>& inputs, size_t index,
                       const std::vector<int>& forcedShifts = {});

    // Manual placeholder windows: every input gets a 1f window for editing.
    std::vector<WindowMark> placeholderWindows(const std::vector<InputEvent>& inputs);

    // Precision percentage given marks and total inputs.
    float precision(const std::vector<WindowMark>& marks, size_t totalInputs, bool wide) const;

    // Notation string for a mark (compressed swifts/multiclicks).
    std::string notationFor(const WindowMark& m) const;

    const Config& config() const { return cfg_; }
    Config& config() { return cfg_; }

private:
    Config cfg_;

    bool isSpamRegion(const std::vector<InputEvent>& inputs, size_t i) const;
    bool isWaveSpam(const std::vector<InputEvent>& inputs, size_t i) const;
    bool shouldSkipRelease(const InputEvent& ev) const;
    bool isDependentPair(const std::vector<InputEvent>& inputs, size_t i) const;
    WindowMark refineEdges(WindowMark m, const std::vector<InputEvent>& inputs, size_t i) const;
    void annotate(WindowMark& m, const std::vector<InputEvent>& inputs, size_t i) const;
    void detectSawtooth(WindowMark& m, const std::vector<InputEvent>& inputs, size_t i) const;
    void applyAutoComment(WindowMark& m, const std::vector<InputEvent>& inputs, size_t i) const;
};

// Manual tab model: per-input window editing on a graph.
class ManualSession {
public:
    void load(const std::vector<InputEvent>& inputs);
    void setPlaceholder1f(bool on);
    void moveInput(size_t index, int ticks, int subticks);
    void deleteInput(size_t index);           // scrub disconnected releases
    void setWindow(size_t index, double low, double high);
    void setSubframe(size_t index, double sub);
    WindowMark windowAt(size_t index) const;
    const std::vector<WindowMark>& marks() const { return marks_; }
    const std::vector<InputEvent>& inputs() const { return inputs_; }
    void undo();
private:
    std::vector<InputEvent> inputs_;
    std::vector<WindowMark> marks_;
    std::vector<std::vector<WindowMark>> undoStack_;
};

// Session persistence — JSON.
class SessionStore {
public:
    static std::filesystem::path dir();
    static bool save(const std::string& name, const CountResult& r, int tps, bool cbf);
    static bool load(const std::string& name, CountResult& out, int& tps, bool& cbf);
    static bool exportJson(const std::string& path, const CountResult& r);
    static bool exportCsv(const std::string& path, const CountResult& r);
    static std::vector<std::string> list();
};

// Render — FFmpeg MP4/MKV/WebM export.
class Renderer {
public:
    struct Config {
        int width = 1920, height = 1080, fps = 60, bitrate = 30;
        std::string codec = "h264_amf";
        std::string container = "mp4";
        std::string audioCodec = "aac";
        float fadeIn = 1.5f, fadeOut = 1.5f, afterEnd = 5.0f;
        bool useLevelName = true;
        bool exitWhenDone = false;
        float musicVolume = 1.0f, sfxVolume = 1.0f;
        std::string videoName = "render";
    };
    bool start(const Config& cfg, const std::string& replayPath);
    bool stop();
    bool isRunning() const;
    static std::filesystem::path ffmpegBinary();
private:
    Config cfg_;
    bool running_ = false;
};

// Bands — window-size tier definitions.
struct Band {
    int id = 0;
    int minWindow = 0, maxWindow = 0;
    double minCbf = 0.0, maxCbf = 0.0; // used when cbf mode
    std::string text;
    std::string audioPath;
    std::array<float,4> color{1,1,1,1};
    std::array<float,4> markerColor{1,1,1,1};
    bool showInHud = true;
    bool swifts = false;
    std::string hudName;
};

class BandSet {
public:
    std::vector<Band> bands;
    std::vector<Band> cbfBands;
    void loadDefaults(bool cbf);
    const Band* bandFor(int window) const;
    const Band* cbfBandFor(double cbf) const;
};

} // namespace fwc
