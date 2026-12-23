#include "OverlayDocument.h"

#include "JsonSafe.h"

#include <algorithm>
#include <cmath>

namespace proyecthor::core {

namespace js = jsonsafe;

// ── Geometría pura ──────────────────────────────────────────────────────────

SnapResult snapAxis(float x, float w, float threshold) {
    if (!(threshold > 0.0f)) return {x, -1};
    struct Cand { float pos; int guide; };
    // El centro va primero: en un empate gana la alineación al centro del lienzo.
    const Cand cands[3] = { {0.5f, 1}, {w * 0.5f, 0}, {1.0f - w * 0.5f, 2} };
    float bestDist = threshold + 1.0f;
    SnapResult out{x, -1};
    for (const auto& c : cands) {
        const float d = std::fabs(x - c.pos);
        if (d <= threshold && d < bestDist) { bestDist = d; out = {c.pos, c.guide}; }
    }
    return out;
}

void clampGeometry(float& x, float& y, float& w, float& h) {
    w = std::clamp(w, kOverlayMinSize, 1.0f);
    h = std::clamp(h, kOverlayMinSize, 1.0f);
    x = std::clamp(x, w * 0.5f, 1.0f - w * 0.5f);
    y = std::clamp(y, h * 0.5f, 1.0f - h * 0.5f);
}

// ── Elementos ───────────────────────────────────────────────────────────────

void OverlayDocument::sanitize(OverlayElement& e) {
    const int t = static_cast<int>(e.type);
    e.type = static_cast<ElementType>(std::clamp(t, 0, 2));
    const int f = static_cast<int>(e.imageFit);
    e.imageFit = static_cast<ImageFit>(std::clamp(f, 0, 2));
    if (!std::isfinite(e.x)) e.x = 0.5f;
    if (!std::isfinite(e.y)) e.y = 0.5f;
    if (!std::isfinite(e.w)) e.w = 0.3f;
    if (!std::isfinite(e.h)) e.h = 0.12f;
    clampGeometry(e.x, e.y, e.w, e.h);
    e.fontSize = std::isfinite(e.fontSize) ? std::clamp(e.fontSize, 6.0f, 400.0f) : 48.0f;
    e.opacity  = std::isfinite(e.opacity) ? std::clamp(e.opacity, 0.0f, 1.0f) : 1.0f;
    e.align    = std::clamp(e.align, 0, 2);
    e.clockMode  = std::clamp(e.clockMode, 0, 2);
    e.timeFormat = std::clamp(e.timeFormat, 0, 4);
    e.initialSec = std::max(0, e.initialSec);
    e.currentSec = std::max(0, e.currentSec);
    if (!std::isfinite(e.imageAspect) || e.imageAspect < 0.0f) e.imageAspect = 0.0f;
}

OverlayDocument OverlayDocument::createNew(const std::vector<std::string>& existingNames) {
    OverlayDocument d;
    d.name = uniqueName(existingNames, "Nuevo Overlay");
    d.classic.showClock = false; // lienzo vacío: sin reloj clásico implícito
    return d;
}

const OverlayElement* OverlayDocument::element(int idx) const {
    return validIndex(idx) ? &elements_[static_cast<size_t>(idx)] : nullptr;
}

void OverlayDocument::normalize() {
    if (elements_.empty()) return;
    classic.showClock    = false;
    classic.timerRunning = false;
    classic.titleText.clear();
    classic.subText.clear();
}

void OverlayDocument::setUniqueName(const std::vector<std::string>& existingNames, const std::string& base) {
    name = uniqueName(existingNames, base);
    dirty_ = true;
}

bool OverlayDocument::select(int idx) {
    if (!validIndex(idx)) { selected_ = -1; return false; }
    selected_ = idx;
    return true;
}

// ── Deshacer ────────────────────────────────────────────────────────────────

void OverlayDocument::pushUndo(const char* key) {
    const auto now = now_();
    const bool coalesce = key && !undoKey_.empty() && undoKey_ == key &&
                          (now - undoTime_) < std::chrono::milliseconds(kOverlayUndoCoalesceMs);
    undoTime_ = now;
    undoKey_  = key ? key : "";
    if (!coalesce) {
        undo_.push_back(elements_);
        if (undo_.size() > kOverlayUndoMax) undo_.pop_front();
        redo_.clear();
    }
    dirty_ = true;
}

bool OverlayDocument::undo() {
    if (undo_.empty()) return false;
    redo_.push_back(std::move(elements_));
    if (redo_.size() > kOverlayUndoMax) redo_.pop_front();
    elements_ = std::move(undo_.back());
    undo_.pop_back();
    undoKey_.clear();
    if (selected_ >= static_cast<int>(elements_.size())) selected_ = -1;
    normalize();
    dirty_ = true;
    return true;
}

bool OverlayDocument::redo() {
    if (redo_.empty()) return false;
    undo_.push_back(std::move(elements_));
    if (undo_.size() > kOverlayUndoMax) undo_.pop_front();
    elements_ = std::move(redo_.back());
    redo_.pop_back();
    undoKey_.clear();
    if (selected_ >= static_cast<int>(elements_.size())) selected_ = -1;
    normalize();
    dirty_ = true;
    return true;
}

void OverlayDocument::clearHistory() {
    undo_.clear();
    redo_.clear();
    undoKey_.clear();
}

// ── Operaciones ─────────────────────────────────────────────────────────────

void OverlayDocument::afterStructureChange() { normalize(); }

int OverlayDocument::addText(const std::string& text) {
    pushUndo(nullptr);
    OverlayElement e;
    e.type = ElementType::Text;
    e.text = text;
    e.x = 0.5f; e.y = 0.5f; e.w = 0.4f; e.h = 0.14f;
    e.fontSize = 64.0f;
    elements_.push_back(std::move(e));
    selected_ = static_cast<int>(elements_.size()) - 1;
    afterStructureChange();
    return selected_;
}

int OverlayDocument::addClock() {
    pushUndo(nullptr);
    OverlayElement e;
    e.type = ElementType::Clock;
    e.x = 0.85f; e.y = 0.1f; e.w = 0.22f; e.h = 0.1f;
    e.fontSize = 48.0f;
    e.timerRunning = true; // los modos de cuenta avanzan; hora en vivo lo ignora
    elements_.push_back(std::move(e));
    selected_ = static_cast<int>(elements_.size()) - 1;
    afterStructureChange();
    return selected_;
}

int OverlayDocument::addImage(const std::string& path, float aspect) {
    pushUndo(nullptr);
    OverlayElement e;
    e.type = ElementType::Image;
    e.imagePath = path;
    e.x = 0.5f; e.y = 0.5f; e.w = 0.4f; e.h = 0.4f;
    if (std::isfinite(aspect) && aspect > 0.0f) {
        e.imageAspect = aspect;
        e.w = std::min(0.4f, 0.6f * aspect / kCanvasAspect);
        e.h = e.w * kCanvasAspect / aspect;
        if (e.h > 1.0f) { e.h = 1.0f; e.w = e.h * aspect / kCanvasAspect; }
    }
    sanitize(e);
    elements_.push_back(std::move(e));
    selected_ = static_cast<int>(elements_.size()) - 1;
    afterStructureChange();
    return selected_;
}

bool OverlayDocument::removeElement(int idx) {
    if (!validIndex(idx)) return false;
    pushUndo(nullptr);
    elements_.erase(elements_.begin() + idx);
    selected_ = -1;
    return true;
}

int OverlayDocument::duplicate(int idx) {
    if (!validIndex(idx)) return -1;
    pushUndo(nullptr);
    OverlayElement e = elements_[static_cast<size_t>(idx)];
    e.x = std::clamp(e.x + 0.03f, e.w * 0.5f, 1.0f - e.w * 0.5f);
    e.y = std::clamp(e.y + 0.03f, e.h * 0.5f, 1.0f - e.h * 0.5f);
    e.locked = false;
    elements_.insert(elements_.begin() + idx + 1, std::move(e));
    selected_ = idx + 1;
    return selected_;
}

int OverlayDocument::bringForward(int idx) {
    const int n = static_cast<int>(elements_.size());
    if (!validIndex(idx) || idx + 1 >= n) return -1;
    pushUndo(nullptr);
    std::swap(elements_[static_cast<size_t>(idx)], elements_[static_cast<size_t>(idx) + 1]);
    selected_ = idx + 1;
    return selected_;
}

int OverlayDocument::sendBackward(int idx) {
    if (!validIndex(idx) || idx == 0) return -1;
    pushUndo(nullptr);
    std::swap(elements_[static_cast<size_t>(idx)], elements_[static_cast<size_t>(idx) - 1]);
    selected_ = idx - 1;
    return selected_;
}

int OverlayDocument::bringToFront(int idx) {
    const int n = static_cast<int>(elements_.size());
    if (!validIndex(idx) || idx == n - 1) return -1;
    pushUndo(nullptr);
    OverlayElement e = std::move(elements_[static_cast<size_t>(idx)]);
    elements_.erase(elements_.begin() + idx);
    elements_.push_back(std::move(e));
    selected_ = n - 1;
    return selected_;
}

int OverlayDocument::sendToBack(int idx) {
    if (!validIndex(idx) || idx == 0) return -1;
    pushUndo(nullptr);
    OverlayElement e = std::move(elements_[static_cast<size_t>(idx)]);
    elements_.erase(elements_.begin() + idx);
    elements_.insert(elements_.begin(), std::move(e));
    selected_ = 0;
    return selected_;
}

bool OverlayDocument::setGeometry(int idx, float x, float y, float w, float h, const GeometryOptions& opt) {
    if (!validIndex(idx)) return false;
    auto& e = elements_[static_cast<size_t>(idx)];
    if (e.locked) return false;
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(w) || !std::isfinite(h)) return false;

    float nw = std::clamp(w, kOverlayMinSize, 1.0f);
    float nh = std::clamp(h, kOverlayMinSize, 1.0f);

    if (opt.keepAspect != KeepAspect::None && e.type == ElementType::Image && e.imageAspect > 0.0f) {
        const float ratio = e.imageAspect / kCanvasAspect; // w/h normalizado de la caja
        if (opt.keepAspect == KeepAspect::ByWidth) {
            nh = nw / ratio;
            if (nh > 1.0f)             { nh = 1.0f;            nw = nh * ratio; }
            if (nh < kOverlayMinSize)  { nh = kOverlayMinSize; nw = nh * ratio; }
        } else {
            nw = nh * ratio;
            if (nw > 1.0f)             { nw = 1.0f;            nh = nw / ratio; }
            if (nw < kOverlayMinSize)  { nw = kOverlayMinSize; nh = nw / ratio; }
        }
        nw = std::clamp(nw, kOverlayMinSize, 1.0f);
        nh = std::clamp(nh, kOverlayMinSize, 1.0f);
    }

    float nx = std::clamp(x, nw * 0.5f, 1.0f - nw * 0.5f);
    float ny = std::clamp(y, nh * 0.5f, 1.0f - nh * 0.5f);
    if (opt.snapThreshold > 0.0f) {
        nx = snap(nx, nw, opt.snapThreshold);
        ny = snap(ny, nh, opt.snapThreshold);
        nx = std::clamp(nx, nw * 0.5f, 1.0f - nw * 0.5f);
        ny = std::clamp(ny, nh * 0.5f, 1.0f - nh * 0.5f);
    }

    constexpr float eps = 1e-5f;
    if (std::fabs(nx - e.x) < eps && std::fabs(ny - e.y) < eps &&
        std::fabs(nw - e.w) < eps && std::fabs(nh - e.h) < eps) return false;

    pushUndo("geo");
    e.x = nx; e.y = ny; e.w = nw; e.h = nh;
    return true;
}

bool OverlayDocument::fitBoxToImage(int idx) {
    if (!validIndex(idx)) return false;
    auto& e = elements_[static_cast<size_t>(idx)];
    if (e.type != ElementType::Image || e.imageAspect <= 0.0f) return false;
    pushUndo(nullptr);
    float w = e.w;
    float h = w * kCanvasAspect / e.imageAspect;
    if (h > 1.0f) { h = 1.0f; w = h * e.imageAspect / kCanvasAspect; }
    e.w = std::clamp(w, kOverlayMinSize, 1.0f);
    e.h = std::clamp(h, kOverlayMinSize, 1.0f);
    e.x = std::clamp(e.x, e.w * 0.5f, 1.0f - e.w * 0.5f);
    e.y = std::clamp(e.y, e.h * 0.5f, 1.0f - e.h * 0.5f);
    return true;
}

bool OverlayDocument::setImageAspect(int idx, float aspect) {
    if (!validIndex(idx) || !std::isfinite(aspect) || aspect < 0.0f) return false;
    elements_[static_cast<size_t>(idx)].imageAspect = aspect;
    return true;
}

bool OverlayDocument::setLocked(int idx, bool locked) {
    if (!validIndex(idx)) return false;
    auto& e = elements_[static_cast<size_t>(idx)];
    if (e.locked == locked) return false;
    pushUndo(nullptr);
    e.locked = locked;
    return true;
}

bool OverlayDocument::edit(int idx, const char* undoKey, const std::function<void(OverlayElement&)>& fn) {
    if (!validIndex(idx) || !fn) return false;
    pushUndo(undoKey);
    auto& e = elements_[static_cast<size_t>(idx)];
    fn(e);
    sanitize(e);
    return true;
}

// ── Persistencia ────────────────────────────────────────────────────────────

nlohmann::json OverlayDocument::toJson() const {
    nlohmann::json j;
    j["id"]           = id;
    j["name"]         = name;
    j["showClock"]    = classic.showClock;
    j["clockMode"]    = classic.clockMode;
    j["timeFormat"]   = classic.timeFormat;
    j["initialSec"]   = classic.initialSec;
    j["titleText"]    = classic.titleText;
    j["subText"]      = classic.subText;
    j["textR"] = classic.textR; j["textG"] = classic.textG; j["textB"] = classic.textB;
    j["bgR"]   = classic.bgR;   j["bgG"]   = classic.bgG;   j["bgB"]   = classic.bgB;
    j["bgOpacity"]    = classic.bgOpacity;
    j["showBorder"]   = classic.showBorder;
    j["borderR"] = classic.borderR; j["borderG"] = classic.borderG; j["borderB"] = classic.borderB;
    j["fontSize"]     = classic.fontSize;
    j["borderRadius"] = classic.borderRadius;
    j["boxPadding"]   = classic.boxPadding;
    j["minBoxWidth"]  = classic.minBoxWidth;
    j["posPreset"]    = classic.posPreset;
    j["posX"]         = classic.posX;
    j["posY"]         = classic.posY;

    nlohmann::json elems = nlohmann::json::array();
    for (const auto& e : elements_) {
        nlohmann::json je;
        je["type"] = static_cast<int>(e.type);
        je["x"] = e.x; je["y"] = e.y; je["w"] = e.w; je["h"] = e.h;
        je["text"]     = e.text;
        je["fontSize"] = e.fontSize;
        je["textR"] = e.textR; je["textG"] = e.textG; je["textB"] = e.textB;
        je["align"]    = e.align;
        je["bold"]     = e.bold;
        je["imagePath"] = e.imagePath;
        je["opacity"]  = e.opacity;
        je["imageFit"] = static_cast<int>(e.imageFit);
        je["locked"]   = e.locked;
        je["clockMode"]    = e.clockMode;
        je["timeFormat"]   = e.timeFormat;
        je["initialSec"]   = e.initialSec;
        je["timerRunning"] = e.timerRunning;
        if (e.imageAspect > 0.0f) je["imageAspect"] = e.imageAspect; // extensión opcional; el lector antiguo la ignora
        elems.push_back(std::move(je));
    }
    j["elements"] = std::move(elems);
    return j;
}

std::string OverlayDocument::serialize(int indent) const { return toJson().dump(indent); }

OverlayDocument OverlayDocument::fromJson(const nlohmann::json& j, const std::string& fallbackName) {
    OverlayDocument d;
    d.id   = js::get<std::string>(j, "id", fallbackName);
    d.name = js::get<std::string>(j, "name", fallbackName);
    if (d.name.empty()) d.name = "Overlay Sin Título";

    auto& c = d.classic;
    c.showClock    = js::get<bool>(j, "showClock", true);
    c.clockMode    = std::clamp(js::get<int>(j, "clockMode", 0), 0, 2);
    c.timeFormat   = std::clamp(js::get<int>(j, "timeFormat", 0), 0, 4);
    c.initialSec   = std::max(1, js::get<int>(j, "initialSec", 300));
    c.currentSec   = (c.clockMode == 1) ? c.initialSec : 0;
    c.timerRunning = false;
    c.titleText    = js::get<std::string>(j, "titleText", "");
    c.subText      = js::get<std::string>(j, "subText", "");
    c.textR = js::get<uint8_t>(j, "textR", 255);
    c.textG = js::get<uint8_t>(j, "textG", 255);
    c.textB = js::get<uint8_t>(j, "textB", 255);
    c.bgR = js::get<uint8_t>(j, "bgR", 9);
    c.bgG = js::get<uint8_t>(j, "bgG", 9);
    c.bgB = js::get<uint8_t>(j, "bgB", 11);
    c.bgOpacity    = std::clamp(js::get<float>(j, "bgOpacity", 0.82f), 0.0f, 1.0f);
    c.showBorder   = js::get<bool>(j, "showBorder", true);
    c.borderR = js::get<uint8_t>(j, "borderR", 56);
    c.borderG = js::get<uint8_t>(j, "borderG", 189);
    c.borderB = js::get<uint8_t>(j, "borderB", 248);
    c.fontSize     = std::clamp(js::get<float>(j, "fontSize", 42.0f), 16.0f, 280.0f);
    c.borderRadius = std::clamp(js::get<float>(j, "borderRadius", 12.0f), 0.0f, 48.0f);
    c.boxPadding   = std::clamp(js::get<float>(j, "boxPadding", 16.0f), 6.0f, 100.0f);
    c.minBoxWidth  = std::clamp(js::get<float>(j, "minBoxWidth", 0.0f), 0.0f, 1800.0f);
    c.posPreset    = std::clamp(js::get<int>(j, "posPreset", 3), 0, 7);
    c.posX         = std::clamp(js::get<float>(j, "posX", 0.85f), 0.05f, 0.95f);
    c.posY         = std::clamp(js::get<float>(j, "posY", 0.10f), 0.05f, 0.95f);

    if (j.is_object() && j.contains("elements") && j["elements"].is_array()) {
        for (const auto& je : j["elements"]) {
            if (!je.is_object()) continue;
            if (d.elements_.size() >= kOverlayMaxElements) break;
            OverlayElement e;
            e.type     = static_cast<ElementType>(std::clamp(js::get<int>(je, "type", 0), 0, 2));
            e.x        = js::get<float>(je, "x", 0.5f);
            e.y        = js::get<float>(je, "y", 0.5f);
            e.w        = js::get<float>(je, "w", 0.3f);
            e.h        = js::get<float>(je, "h", 0.12f);
            e.text     = js::get<std::string>(je, "text", "");
            e.fontSize = js::get<float>(je, "fontSize", 48.0f);
            e.textR    = js::get<uint8_t>(je, "textR", 255);
            e.textG    = js::get<uint8_t>(je, "textG", 255);
            e.textB    = js::get<uint8_t>(je, "textB", 255);
            e.align    = js::get<int>(je, "align", 1);
            e.bold     = js::get<bool>(je, "bold", true);
            e.imagePath = js::get<std::string>(je, "imagePath", "");
            e.imageAspect = js::get<float>(je, "imageAspect", 0.0f);
            e.opacity  = js::get<float>(je, "opacity", 1.0f);
            e.imageFit = static_cast<ImageFit>(std::clamp(js::get<int>(je, "imageFit", 0), 0, 2));
            e.locked   = js::get<bool>(je, "locked", false);
            e.clockMode  = js::get<int>(je, "clockMode", 0);
            e.timeFormat = js::get<int>(je, "timeFormat", 0);
            e.initialSec = js::get<int>(je, "initialSec", 300);
            e.currentSec = e.initialSec;
            e.timerRunning = js::get<bool>(je, "timerRunning", false);
            sanitize(e);
            d.elements_.push_back(std::move(e));
        }
    }
    d.normalize();
    return d;
}

bool OverlayDocument::parse(const std::string& text, OverlayDocument& out, const std::string& fallbackName) {
    auto j = nlohmann::json::parse(text, nullptr, /*allow_exceptions=*/false);
    if (j.is_discarded() || !j.is_object()) return false;
    out = fromJson(j, fallbackName);
    return true;
}

} // namespace proyecthor::core
