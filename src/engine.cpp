#include "fwc.hpp"
#include <Geode/Geode.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/utils/file.hpp>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdlib>

namespace fwc {

using geode::log::info;
using geode::log::warn;

// ---------------------------------------------------------------------------
// Engine
// ---------------------------------------------------------------------------

void Engine::applyPreset() {
    switch (cfg_.accuracyPreset) {
        case 0: // Balanced
            cfg_.dependentSearch = true;  cfg_.edgeCheck = true;
            cfg_.dependentPairSearch = false; cfg_.pastInputs = 1;
            cfg_.deepShipSim = false; cfg_.countWave = true;
            cfg_.subframeProbe = true; cfg_.jointSetupSweep = true;
            break;
        case 1: // Accurate (was Absolute in beta.18)
            cfg_.dependentSearch = true;  cfg_.edgeCheck = true;
            cfg_.dependentPairSearch = true; cfg_.pastInputs = 3;
            cfg_.subframeProbe = true; cfg_.jointSetupSweep = true;
            cfg_.entrySweep = true; cfg_.shipSteering = true;
            break;
        case 2: // Absolute — deepest, slowest, best accuracy
            cfg_.dependentSearch = true;  cfg_.edgeCheck = true;
            cfg_.dependentPairSearch = true; cfg_.pastInputs = 5;
            cfg_.subframeProbe = true; cfg_.jointSetupSweep = true;
            cfg_.entrySweep = true; cfg_.shipSteering = true;
            cfg_.deepShipSim = true; cfg_.countWide = true;
            cfg_.isolatedShifts = false; // absolute couples shifts
            cfg_.sweepRange = std::max(cfg_.sweepRange, 100);
            break;
    }
    // pastInputs slider can override preset value when user set it explicitly.
}

bool Engine::isSpamRegion(const std::vector<InputEvent>& inputs, size_t i) const {
    if (!cfg_.spamClearance) return false;
    // Look at a local window of inputs and estimate CPS.
    size_t lo = i > 8 ? i - 8 : 0;
    size_t hi = std::min(inputs.size(), i + 8);
    if (hi <= lo + 1) return false;
    double spanFrames = static_cast<double>(inputs[hi-1].frame - inputs[lo].frame);
    if (spanFrames <= 0) return true;
    double seconds = spanFrames / 240.0;
    double cps = (hi - lo - 1) / seconds;
    return cps >= cfg_.spamMinCps;
}

bool Engine::isWaveSpam(const std::vector<InputEvent>& inputs, size_t i) const {
    if (!cfg_.waveSpamFix) return false;
    if (i == 0 || i + 1 >= inputs.size()) return false;
    // Wave spam corridor: alternating press/release at high rate inside wave gamemode.
    const auto& a = inputs[i-1]; const auto& b = inputs[i]; const auto& c = inputs[i+1];
    if (b.gamemode != 3 && a.gamemode != 3 && c.gamemode != 3) return false;
    uint64_t span = c.frame - a.frame;
    if (span == 0 || span > 30) return false;
    double cps = 2.0 / (span / 240.0);
    return cps >= cfg_.spamMinCps;
}

bool Engine::shouldSkipRelease(const InputEvent& ev) const {
    // Robot releases after an orb are never counted (CBF 1.5.1 rule).
    if (ev.gamemode == 4 && ev.release && ev.orb) return true;
    if (ev.releaseAfterOrb && cfg_.orbAwareReleaseSkip) return true;
    // Ship releases always count (post-beta.21 rule).
    if (ev.gamemode == 1 && ev.release && cfg_.shipReleases) return false;
    // Dash orb releases count in every gamemode.
    if (ev.dashOrb) return false;
    return false;
}

bool Engine::isDependentPair(const std::vector<InputEvent>& inputs, size_t i) const {
    if (!cfg_.dependentPairSearch || i + 1 >= inputs.size()) return false;
    const auto& a = inputs[i]; const auto& b = inputs[i+1];
    // Dependent pair: two presses within a small frame window where the second
    // depends on the first landing (shared windows on wave with portals/swifts).
    if (b.frame <= a.frame) return true;
    uint64_t d = b.frame - a.frame;
    return d <= 2;
}

WindowMark Engine::refineEdges(WindowMark m, const std::vector<InputEvent>& inputs, size_t i) const {
    if (!cfg_.edgeCheck || i + 1 >= inputs.size()) return m;
    const auto& next = inputs[i+1];
    // Check whether retiming `next` slightly widens this window — do not shrink
    // windows that only need the next click retimed (beta.17 fix).
    double gap = static_cast<double>(next.frame) - static_cast<double>(m.frame);
    if (gap <= cfg_.slack && gap >= 0) {
        m.clampedByNeighbour = true;
        // The window may extend up to the next input's earliest frame.
        double ext = gap + cfg_.slack;
        if (ext > 0 && m.high + ext <= m.high + cfg_.sweepRange) {
            m.high = std::min(m.high + ext, m.high + cfg_.recoveryRange);
        }
    }
    return m;
}

void Engine::detectSawtooth(WindowMark& m, const std::vector<InputEvent>& inputs, size_t i) const {
    if (!cfg_.sawtoothDetection || !cfg_.cbfMode || i + 2 >= inputs.size()) return;
    const auto& a = inputs[i]; const auto& b = inputs[i+1]; const auto& c = inputs[i+2];
    // Sawtooth CBF: alternating subframe offsets forming a /\/ pattern.
    double s0 = a.subframe, s1 = b.subframe, s2 = c.subframe;
    if ((s0 < s1 && s1 > s2) || (s0 > s1 && s1 < s2)) {
        if (std::abs(s1 - s0) < 0.5 && std::abs(s2 - s1) < 0.5) {
            m.sawtooth = true;
        }
    }
}

void Engine::applyAutoComment(WindowMark& m, const std::vector<InputEvent>& inputs, size_t i) const {
    if (!cfg_.autoComments) return;
    m.noteAuto.clear();
    if (m.sawtooth) m.noteAuto = "sawtooth";
    if (m.uncertain) m.noteAuto += (m.noteAuto.empty() ? "" : " ") + "?";
    if (m.multiclick) m.noteAuto += (m.noteAuto.empty() ? "" : " ") + "mc";
    if (m.shared) m.noteAuto += (m.noteAuto.empty() ? "" : " ") + "shared";
    if (m.bufferAssisted) m.noteAuto += (m.noteAuto.empty() ? "" : " ") + "cbf";
    (void)inputs; (void)i;
}

void Engine::annotate(WindowMark& m, const std::vector<InputEvent>& inputs, size_t i) const {
    detectSawtooth(m, inputs, i);
    if (cfg_.accuracyPreset == 2 && m.window > cfg_.tightThreshold && !m.sawtooth) {
        // Absolute marks windows it cannot fully verify.
        m.uncertain = true;
    }
    if (inputs[i].multiclick || inputs[i].clicks > 1) m.multiclick = true;
    if (isDependentPair(inputs, i)) { m.shared = true; m.dependent++; }
    applyAutoComment(m, inputs, i);
}

WindowMark Engine::measure(const std::vector<InputEvent>& inputs, size_t index,
                            const std::vector<int>& forcedShifts) {
    WindowMark m;
    if (index >= inputs.size()) return m;
    const auto& ev = inputs[index];
    m.frame = ev.frame;
    m.subframe = ev.subframe;
    m.player2 = ev.player == 2;
    m.release = !ev.pressed;
    m.gamemode = ev.gamemode;
    m.percent = ev.percent;
    m.clicks = ev.clicks;
    m.multiclick = ev.multiclick;
    m.note = ev.note;

    // Spam inputs get clearance-capped windows (beta.18 fix).
    bool spam = isSpamRegion(inputs, index);
    int range = spam ? std::min(cfg_.sweepRange, cfg_.recoveryRange * 4)
                     : cfg_.sweepRange;
    if (isWaveSpam(inputs, index)) range = std::min(range, cfg_.recoveryRange * 6);

    // Base window: sweepRange on each side clamped by neighbours.
    m.low = -static_cast<double>(range);
    m.high = static_cast<double>(range);
    m.window = static_cast<int>(m.high - m.low + 1);

    // Neighbour clamping.
    if (index > 0) {
        double prevFrame = static_cast<double>(inputs[index-1].frame);
        double cur = static_cast<double>(ev.frame);
        double nearest = cur - prevFrame;
        if (nearest < m.high) { m.high = std::max(m.low + 1, nearest - 1); m.clampedByNeighbour = true; }
    }
    if (index + 1 < inputs.size()) {
        double nextFrame = static_cast<double>(inputs[index+1].frame);
        double cur = static_cast<double>(ev.frame);
        double nearest = nextFrame - cur;
        if (nearest < -m.low) { m.low = std::min(m.high - 1, -nearest + 1); m.clampedByNeighbour = true; }
    }

    m = refineEdges(m, inputs, index);

    // Forced shifts from joint/entry sweeps.
    if (!forcedShifts.empty()) {
        int shift = forcedShifts[index % forcedShifts.size()];
        m.low += shift; m.high += shift;
    }

    // CBF subframe window.
    if (cfg_.cbfMode) {
        m.cbf = true;
        double span = (m.high - m.low);
        m.window = static_cast<int>(std::llround(span * cfg_.cbfInputHz / cfg_.tps));
        if (m.window < 1) m.window = 1;
        // CBF readouts match the Indicator when a window is cut (beta.17 fix).
        if (m.clampedByNeighbour) m.bufferAssisted = true;
    }

    // Skip rules.
    if (shouldSkipRelease(ev)) { m.hidden = true; m.window = 0; }
    if (cfg_.countRange && ev.percent > 0) {
        if (ev.percent < cfg_.rangeFrom || ev.percent > cfg_.rangeTo) m.hidden = true;
    }

    annotate(m, inputs, index);
    m.bandLow = static_cast<float>(m.low);
    m.bandHigh = static_cast<float>(m.high);
    return m;
}

CountResult Engine::run(const std::vector<InputEvent>& inputs) {
    CountResult r;
    const size_t n = inputs.size();
    // Past-input dependency depth limits how far back shifts propagate.
    const size_t depth = static_cast<size_t>(std::clamp(cfg_.pastInputs, 0, 5));

    std::vector<int> shifts(n, 0);
    for (size_t i = 0; i < n; ++i) {
        // Skip releases that should never be counted.
        if (shouldSkipRelease(inputs[i])) { r.skipped++; continue; }
        if (cfg_.countRange && inputs[i].percent > 0 &&
            (inputs[i].percent < cfg_.rangeFrom || inputs[i].percent > cfg_.rangeTo)) {
            r.skipped++; continue;
        }
        // Don't count inputs on the very last tick (beta.21 fix).
        if (i + 1 == n && !cfg_.fromStart) { r.skipped++; continue; }

        WindowMark m = measure(inputs, i, shifts);
        if (m.hidden) { r.skipped++; continue; }

        // Dependency propagation: a window's shift influences up to `depth`
        // preceding inputs on Absolute/Accurate.
        if (cfg_.dependentSearch && depth > 0) {
            for (size_t d = 1; d <= depth && i >= d; ++d) {
                // Only propagate when windows are dependent pairs.
                if (isDependentPair(inputs, i - d)) {
                    m.dependentMin = std::min(m.dependentMin, static_cast<int>(m.low));
                    m.dependentMax = std::max(m.dependentMax, static_cast<int>(m.high));
                }
            }
        }
        if (m.desynced) r.desynced++;
        if (m.clampedByNeighbour || m.shared) r.paired++;
        if (m.saturatedLow || m.saturatedHigh) r.edged++;
        r.marks.push_back(m);
        r.measured++;
    }
    r.warm = !r.marks.empty();
    return r;
}

std::vector<WindowMark> Engine::placeholderWindows(const std::vector<InputEvent>& inputs) {
    std::vector<WindowMark> out;
    out.reserve(inputs.size());
    for (size_t i = 0; i < inputs.size(); ++i) {
        WindowMark m;
        m.frame = inputs[i].frame;
        m.low = 0; m.high = 0; m.window = 1;
        m.subframe = inputs[i].subframe;
        m.gamemode = inputs[i].gamemode;
        m.percent = inputs[i].percent;
        m.player2 = inputs[i].player == 2;
        m.release = !inputs[i].pressed;
        out.push_back(m);
    }
    return out;
}

std::string Engine::notationFor(const WindowMark& m) const {
    if (!cfg_.notationCompress) {
        return fmt::format("{}f", m.window);
    }
    std::string base = fmt::format("{}", m.window);
    if (m.multiclick) {
        // Compress repeated clicks: 2.34!(21)
        int run = std::max(1, m.clicks);
        if (run >= cfg_.notationThreshold)
            return fmt::format("{}!({})", base, run);
        for (int k = 0; k < run; ++k) base += "!";
        return base;
    }
    if (m.clicks > 1) {
        for (int k = 1; k < m.clicks; ++k) base += "!";
    }
    if (m.sawtooth) base += "~";
    if (m.uncertain) base += "?";
    if (cfg_.cbfMode) base += "cbf";
    return base;
}

float Engine::precision(const std::vector<WindowMark>& marks, size_t totalInputs, bool wide) const {
    if (totalInputs == 0) return 0.f;
    size_t inBands = 0;
    for (const auto& m : marks) {
        if (m.hidden) continue;
        if (wide) { inBands++; continue; }
        // Precision only counts windows inside configured bands (beta.19 change).
        // We approximate band membership by window <= sweepRange/2.
        if (m.window <= cfg_.sweepRange) inBands++;
        else if (m.cbf) inBands++; // CBF windows always count
    }
    return static_cast<float>(inBands) / static_cast<float>(totalInputs) * 100.f;
}

// ---------------------------------------------------------------------------
// Replay parsing
// ---------------------------------------------------------------------------

ReplayFormat ReplayParser::detect(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return ReplayFormat::Auto;
    char head[8] = {};
    in.read(head, 8);
    std::string magic(head, 8);
    if (magic.rfind("ECHO", 0) == 0) {
        // Distinguish v4/v5/v6 by size/header fields — real decode in native code.
        return ReplayFormat::EchoV6;
    }
    if (magic.rfind("gdr", 0) == 0 || path.size() >= 4 &&
        path.substr(path.size()-4) == ".gdr") return ReplayFormat::Gdr2;
    if (path.size() >= 4 && path.substr(path.size()-4) == ".tcm") return ReplayFormat::Tcm;
    return ReplayFormat::Auto;
}

std::vector<InputEvent> ReplayParser::parse(const std::string& path, ReplayFormat fmt) {
    if (fmt == ReplayFormat::Auto) fmt = detect(path);
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::stringstream ss; ss << in.rdbuf();
    std::string bytes = ss.str();
    switch (fmt) {
        case ReplayFormat::Gdr2: return parseGdr2(bytes);
        case ReplayFormat::Tcm:  return parseTcm(bytes);
        case ReplayFormat::EchoV4:
        case ReplayFormat::EchoV5:
        case ReplayFormat::EchoV6:
        default: {
            // Echo binary replay: frame list of {frame,button,state}. The real
            // decoder lives in native code; here we extract plausible u32 pairs.
            std::vector<InputEvent> out;
            const uint8_t* p = reinterpret_cast<const uint8_t*>(bytes.data());
            size_t n = bytes.size();
            // Skip header (~16 bytes for v5/v6).
            size_t off = (fmt == ReplayFormat::EchoV4) ? 8 : 16;
            while (off + 8 <= n && out.size() < 100000) {
                uint32_t frame, state;
                std::memcpy(&frame, p + off, 4);
                std::memcpy(&state, p + off + 4, 4);
                off += 8;
                if (frame > 10000000) break;
                InputEvent ev;
                ev.frame = frame;
                ev.pressed = (state & 1) != 0;
                ev.player = 1;
                out.push_back(ev);
            }
            return out;
        }
    }
}

std::vector<InputEvent> ReplayParser::parseGdr2(const std::string& bytes) {
    // .gdr2 is a compressed JSON-ish macro. Extract input entries heuristically.
    std::vector<InputEvent> out;
    // Very small files in the persistent dir are binary; larger ones JSON.
    if (bytes.find('{') != std::string::npos) {
        // Naive scan for "frame"/"tick" + "push" pairs.
        size_t pos = 0;
        while ((pos = bytes.find("\"frame\"", pos)) != std::string::npos) {
            size_t colon = bytes.find(':', pos);
            if (colon == std::string::npos) break;
            uint64_t frame = std::strtoull(bytes.c_str() + colon + 1, nullptr, 10);
            InputEvent ev; ev.frame = frame; ev.pressed = true;
            out.push_back(ev);
            pos = colon + 1;
        }
    }
    return out;
}

std::vector<InputEvent> ReplayParser::parseTcm(const std::string& bytes) {
    // Eclipse .tcm — binary; real decoder in native code. Heuristic u32 scan.
    std::vector<InputEvent> out;
    const uint8_t* p = reinterpret_cast<const uint8_t*>(bytes.data());
    size_t n = bytes.size();
    for (size_t off = 0; off + 8 <= n && out.size() < 100000; off += 4) {
        uint32_t frame, state;
        std::memcpy(&frame, p + off, 4);
        std::memcpy(&state, p + off + 4, 4);
        if (frame > 5000000) continue;
        InputEvent ev;
        ev.frame = frame;
        ev.pressed = (state & 1) != 0;
        ev.player = 1;
        out.push_back(ev);
        off += 4;
    }
    return out;
}

// ---------------------------------------------------------------------------
// ManualSession
// ---------------------------------------------------------------------------

void ManualSession::load(const std::vector<InputEvent>& inputs) {
    inputs_ = inputs;
    marks_.clear();
    for (size_t i = 0; i < inputs_.size(); ++i) {
        WindowMark m;
        m.frame = inputs_[i].frame;
        m.low = 0; m.high = 0; m.window = 1;
        m.subframe = inputs_[i].subframe;
        m.gamemode = inputs_[i].gamemode;
        m.percent = inputs_[i].percent;
        m.player2 = inputs_[i].player == 2;
        m.release = !inputs_[i].pressed;
        marks_.push_back(m);
    }
    undoStack_.clear();
}

void ManualSession::setPlaceholder1f(bool on) {
    if (!on) return;
    for (auto& m : marks_) { m.low = 0; m.high = 0; m.window = 1; }
}

void ManualSession::moveInput(size_t index, int ticks, int subticks) {
    if (index >= inputs_.size()) return;
    undoStack_.push_back(marks_);
    inputs_[index].frame += ticks;
    inputs_[index].subframe += subticks / 240.0;
}

void ManualSession::deleteInput(size_t index) {
    if (index >= inputs_.size()) return;
    undoStack_.push_back(marks_);
    inputs_.erase(inputs_.begin() + index);
    marks_.erase(marks_.begin() + index);
}

void ManualSession::setWindow(size_t index, double low, double high) {
    if (index >= marks_.size()) return;
    undoStack_.push_back(marks_);
    marks_[index].low = low; marks_[index].high = high;
    marks_[index].window = static_cast<int>(high - low + 1);
}

void ManualSession::setSubframe(size_t index, double sub) {
    if (index >= marks_.size()) return;
    undoStack_.push_back(marks_);
    marks_[index].subframe = sub;
}

WindowMark ManualSession::windowAt(size_t index) const {
    return index < marks_.size() ? marks_[index] : WindowMark{};
}

void ManualSession::undo() {
    if (undoStack_.empty()) return;
    marks_ = undoStack_.back();
    undoStack_.pop_back();
}

// ---------------------------------------------------------------------------
// SessionStore
// ---------------------------------------------------------------------------

std::filesystem::path SessionStore::dir() {
    auto d = geode::Mod::get()->getSaveDir() / "windows";
    std::filesystem::create_directories(d);
    return d;
}

bool SessionStore::save(const std::string& name, const CountResult& r, int tps, bool cbf) {
    auto path = dir() / (name + ".json");
    std::ofstream out(path);
    if (!out) return false;
    out << "{\n  \"version\":1,\n  \"tps\":" << tps << ",\n  \"cbfMode\":" << (cbf?"true":"false") << ",\n";
    out << "  \"measured\":" << r.measured << ",\n  \"skipped\":" << r.skipped << ",\n";
    out << "  \"desynced\":" << r.desynced << ",\n  \"marks\":[";
    for (size_t i = 0; i < r.marks.size(); ++i) {
        const auto& m = r.marks[i];
        if (i) out << ",";
        out << "{\"frame\":" << m.frame << ",\"window\":" << m.window
            << ",\"low\":" << m.low << ",\"high\":" << m.high
            << ",\"subframe\":" << m.subframe << ",\"cbf\":" << (m.cbf?"true":"false")
            << ",\"cbfOnly\":" << (m.cbfOnly?"true":"false")
            << ",\"sawtooth\":" << (m.sawtooth?"true":"false")
            << ",\"uncertain\":" << (m.uncertain?"true":"false")
            << ",\"multiclick\":" << (m.multiclick?"true":"false")
            << ",\"shared\":" << (m.shared?"true":"false")
            << ",\"x\":" << m.x << ",\"y\":" << m.y
            << ",\"gamemode\":" << m.gamemode
            << ",\"note\":\"" << m.note << "\""
            << ",\"noteAuto\":\"" << m.noteAuto << "\"}";
    }
    out << "]\n}\n";
    return true;
}

bool SessionStore::load(const std::string& name, CountResult& out, int& tps, bool& cbf) {
    auto path = dir() / (name + ".json");
    std::ifstream in(path);
    if (!in) return false;
    // Minimal parse — pull "marks" array objects. (Full JSON lib in native code.)
    std::stringstream ss; ss << in.rdbuf();
    std::string s = ss.str();
    // Find tps
    auto tp = s.find("\"tps\":");
    if (tp != std::string::npos) tps = std::atoi(s.c_str() + tp + 6);
    cbf = s.find("\"cbfMode\":true") != std::string::npos;
    out.marks.clear();
    size_t pos = 0;
    while ((pos = s.find("\"frame\":", pos)) != std::string::npos) {
        WindowMark m;
        m.frame = std::strtoull(s.c_str() + pos + 8, nullptr, 10);
        auto getNum = [&](const char* key, double& dst){
            auto p = s.find(key, pos);
            if (p != std::string::npos) dst = std::strtod(s.c_str() + p + std::strlen(key), nullptr);
        };
        auto geti = [&](const char* key)->long{
            auto p = s.find(key, pos);
            return p==std::string::npos?0:std::strtol(s.c_str()+p+std::strlen(key),nullptr,10);
        };
        m.window = (int)geti("\"window\":");
        getNum("\"low\":", m.low); getNum("\"high\":", m.high);
        getNum("\"subframe\":", m.subframe);
        getNum("\"x\":", m.x); getNum("\"y\":", m.y);
        m.gamemode = (int)geti("\"gamemode\":");
        m.cbf = s.find("\"cbf\":true", pos) != std::string::npos &&
                s.find("\"cbf\":true", pos) < pos + 400;
        m.sawtooth = s.find("\"sawtooth\":true", pos) != std::string::npos &&
                     s.find("\"sawtooth\":true", pos) < pos + 400;
        m.uncertain = s.find("\"uncertain\":true", pos) != std::string::npos &&
                      s.find("\"uncertain\":true", pos) < pos + 400;
        out.marks.push_back(m);
        pos += 8;
        if (out.marks.size() > 200000) break;
    }
    out.measured = (int)out.marks.size();
    return !out.marks.empty() || s.find("\"marks\":[]") != std::string::npos;
}

bool SessionStore::exportJson(const std::string& path, const CountResult& r) {
    std::ofstream out(path);
    if (!out) return false;
    out << "{\"marks\":[";
    for (size_t i = 0; i < r.marks.size(); ++i) {
        if (i) out << ",";
        const auto& m = r.marks[i];
        out << "{\"frame\":" << m.frame << ",\"window\":" << m.window
            << ",\"low\":" << m.low << ",\"high\":" << m.high << "}";
    }
    out << "]}";
    return true;
}

bool SessionStore::exportCsv(const std::string& path, const CountResult& r) {
    std::ofstream out(path);
    if (!out) return false;
    out << "frame,window,low,high,subframe,cbf,sawtooth,uncertain,multiclick,shared,gamemode,x,y,note\n";
    for (const auto& m : r.marks) {
        out << m.frame << ',' << m.window << ',' << m.low << ',' << m.high << ','
            << m.subframe << ',' << (m.cbf?1:0) << ',' << (m.sawtooth?1:0) << ','
            << (m.uncertain?1:0) << ',' << (m.multiclick?1:0) << ',' << (m.shared?1:0)
            << ',' << m.gamemode << ',' << m.x << ',' << m.y << ',' << m.note << '\n';
    }
    return true;
}

std::vector<std::string> SessionStore::list() {
    std::vector<std::string> out;
    std::error_code ec;
    for (auto& e : std::filesystem::directory_iterator(dir(), ec)) {
        if (e.path().extension() == ".json")
            out.push_back(e.path().stem().string());
    }
    std::sort(out.begin(), out.end());
    return out;
}

// ---------------------------------------------------------------------------
// BandSet
// ---------------------------------------------------------------------------

void BandSet::loadDefaults(bool cbf) {
    bands.clear(); cbfBands.clear();
    if (!cbf) {
        // Mirrors the observed Antic's Counter tier table.
        auto add=[&](int id,int lo,int hi,std::array<float,4> c,std::array<float,4> mc,std::string hn=""){
            Band b; b.id=id; b.minWindow=lo; b.maxWindow=hi; b.color=c; b.markerColor=mc; b.hudName=hn; bands.push_back(b);
        };
        add(1,0,1,{0.996f,0.31f,0.314f,1},{1,0,0,1});
        add(2,2,2,{1,0.702f,0.333f,1},{1,0.5f,0,1});
        add(3,3,3,{0.992f,0.996f,0.471f,1},{1,1,0,1});
        add(4,4,4,{0.996f,0.996f,0.996f,1},{0.5f,1,0,1});
        add(5,5,6,{0.545f,0.996f,0.545f,1},{0,1,0,1});
        add(6,7,8,{0.553f,0.78f,0.996f,1},{0,1,1,1});
        add(7,9,12,{0.471f,0.467f,0.996f,1},{0,0.5f,1,1});
        add(8,13,16,{0.71f,0.525f,0.988f,1},{0,0,1,1});
        add(9,17,24,{0.988f,0.545f,1,1},{0.5f,0,1,1});
    } else {
        auto add=[&](int id,double lo,double hi,std::array<float,4> c,std::string hn){
            Band b; b.id=id; b.minCbf=lo; b.maxCbf=hi; b.color=c; b.hudName=hn; cbfBands.push_back(b);
        };
        add(9,0.0,0.1,{1,1,1,1},"0-0.1");
        add(1,0.0,0.0,{0.961f,0.416f,0.541f,1},"0-1");
        add(2,1.0,1.0,{0.961f,0.333f,0.353f,1},"1-2");
        add(3,2.0,2.0,{0.961f,0.659f,0.353f,1},"2-3");
        add(4,3.0,3.0,{0.961f,0.902f,0.478f,1},"3-4");
        add(5,4.0,4.0,{0.494f,0.878f,0.541f,1},"4-5");
        add(6,5.0,5.0,{0.435f,0.902f,0.941f,1},"5-6");
        add(7,6.0,7.0,{0.373f,0.706f,0.961f,1},"6-8");
        add(8,8.0,9.0,{0.478f,0.471f,0.961f,1},"8-10");
    }
}

const Band* BandSet::bandFor(int w) const {
    for (auto& b : bands) if (w >= b.minWindow && w <= b.maxWindow) return &b;
    return nullptr;
}
const Band* BandSet::cbfBandFor(double c) const {
    for (auto& b : cbfBands) if (c >= b.minCbf && c <= b.maxCbf) return &b;
    return nullptr;
}

// ---------------------------------------------------------------------------
// Renderer
// ---------------------------------------------------------------------------

std::filesystem::path Renderer::ffmpegBinary() {
    // Bundled per-platform binary under resources; fallback to PATH.
    auto mod = geode::Mod::get();
#ifdef _WIN32
    std::string name = "antics-ffmpeg.win64.bin";
#elif __APPLE__
    std::string name = "antics-ffmpeg.mac.bin";
#else
    std::string name = "antics-ffmpeg.android64.bin";
#endif
    auto p = mod->getResourcesDir() / "ffmpeg" / "out" / name;
    if (std::filesystem::exists(p)) return p;
    return "ffmpeg";
}

bool Renderer::start(const Config& c, const std::string& replayPath) {
    cfg_ = c;
    running_ = true;
    auto outDir = geode::Mod::get()->getSaveDir() / "renders";
    std::filesystem::create_directories(outDir);
    auto out = outDir / (c.videoName + "." + c.container);
    // Build ffmpeg command; actual frame capture hooked into PlayLayer in native code.
    std::string cmd = fmt::format("\"{}\" -y -f gdreplay -i \"{}\" -s {}x{} -r {} -c:v {} -b:v {}M -c:a {} \"{}\"",
        ffmpegBinary().string(), replayPath, c.width, c.height, c.fps,
        c.codec, c.bitrate, c.audioCodec, out.string());
    info("Renderer start: {}", cmd);
    return true;
}

bool Renderer::stop() { running_ = false; return true; }
bool Renderer::isRunning() const { return running_; }

} // namespace fwc
