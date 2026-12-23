// ServiceQueue.cpp — ver ServiceQueue.h. C++ estándar + nlohmann_json; sin Slint.
#include "ServiceQueue.h"

#include <algorithm>
#include <limits>
#include <utility>

#include <nlohmann/json.hpp>

namespace proyecthor::core {

using nlohmann::json;

// ── Utilidades ──────────────────────────────────────────────────────────────

QueueCategory ServiceQueue::CategoryFromTab(int tab) {
    if (tab == 1)  return QueueCategory::Bible;
    if (tab == 10) return QueueCategory::Documents;
    return QueueCategory::Songs;
}

QueueGroup ServiceQueue::GroupOf(QueueCategory c) {
    switch (c) {
        case QueueCategory::Videos:   return QueueGroup::Videos;
        case QueueCategory::Overlays: return QueueGroup::Overlays;
        default:                      return QueueGroup::Library;
    }
}

std::string SanitizeUtf8(std::string_view in) {
    static constexpr char kRepl[] = "\xEF\xBF\xBD";
    std::string out;
    out.reserve(in.size());
    const size_t n = in.size();
    size_t i = 0;
    auto cont = [&](size_t k) { return k < n && (static_cast<unsigned char>(in[k]) & 0xC0) == 0x80; };
    while (i < n) {
        const unsigned char c = static_cast<unsigned char>(in[i]);
        size_t len = 0;
        if (c < 0x80) {
            len = 1;
        } else if (c >= 0xC2 && c <= 0xDF) {
            if (cont(i + 1)) len = 2;
        } else if (c >= 0xE0 && c <= 0xEF) {
            if (cont(i + 1) && cont(i + 2)) {
                const unsigned char c1 = static_cast<unsigned char>(in[i + 1]);
                const bool overlong  = (c == 0xE0 && c1 < 0xA0);
                const bool surrogate = (c == 0xED && c1 > 0x9F);
                if (!overlong && !surrogate) len = 3;
            }
        } else if (c >= 0xF0 && c <= 0xF4) {
            if (cont(i + 1) && cont(i + 2) && cont(i + 3)) {
                const unsigned char c1 = static_cast<unsigned char>(in[i + 1]);
                const bool overlong = (c == 0xF0 && c1 < 0x90);
                const bool tooBig   = (c == 0xF4 && c1 > 0x8F);
                if (!overlong && !tooBig) len = 4;
            }
        }
        if (len == 0) { out.append(kRepl); ++i; }
        else { out.append(in.substr(i, len)); i += len; }
    }
    return out;
}

// ── Consulta ────────────────────────────────────────────────────────────────

const QueueItem* ServiceQueue::At(int index) const {
    if (index < 0 || index >= Size()) return nullptr;
    return &m_Items[static_cast<size_t>(index)];
}

int ServiceQueue::IndexInCategory(int index) const {
    const QueueItem* it = At(index);
    if (!it) return -1;
    int n = 0;
    for (int i = 0; i < index; ++i) if (m_Items[static_cast<size_t>(i)].category == it->category) ++n;
    return n;
}

int ServiceQueue::PrevInCategory(int index) const {
    const QueueItem* it = At(index);
    if (!it) return -1;
    for (int j = index - 1; j >= 0; --j)
        if (m_Items[static_cast<size_t>(j)].category == it->category) return j;
    return -1;
}

int ServiceQueue::NextInCategory(int index) const {
    const QueueItem* it = At(index);
    if (!it) return -1;
    for (int j = index + 1; j < Size(); ++j)
        if (m_Items[static_cast<size_t>(j)].category == it->category) return j;
    return -1;
}

int ServiceQueue::NthInCategory(QueueCategory c, int n) const {
    if (n < 0) return -1;
    for (int i = 0; i < Size(); ++i) {
        if (m_Items[static_cast<size_t>(i)].category != c) continue;
        if (n-- == 0) return i;
    }
    return -1;
}

// ── Cambios ─────────────────────────────────────────────────────────────────

void ServiceQueue::RecountAndNotify(bool structural) {
    m_Counts.fill(0);
    for (const auto& it : m_Items) {
        const int c = static_cast<int>(it.category);
        if (c >= 0 && c < kQueueCategoryCount) ++m_Counts[static_cast<size_t>(c)];
    }
    Changed(structural);
}

void ServiceQueue::Changed(bool structural) {
    if (structural) m_Dirty = true;
    ++m_Revision;
    if (m_OnChanged) m_OnChanged();
}

int ServiceQueue::Add(QueueItem item) {
    return Insert(Size(), std::move(item));
}

int ServiceQueue::Insert(int index, QueueItem item) {
    index = std::clamp(index, 0, Size());
    m_Items.insert(m_Items.begin() + index, std::move(item));
    for (int& cur : m_Current) if (cur >= index) ++cur;
    RecountAndNotify(true);
    return index;
}

bool ServiceQueue::Replace(int index, QueueItem item) {
    if (!At(index)) return false;
    const QueueGroup oldG = GroupOf(m_Items[static_cast<size_t>(index)].category);
    const QueueGroup newG = GroupOf(item.category);
    if (oldG != newG && m_Current[static_cast<size_t>(oldG)] == index) m_Current[static_cast<size_t>(oldG)] = -1;
    m_Items[static_cast<size_t>(index)] = std::move(item);
    RecountAndNotify(true);
    return true;
}

bool ServiceQueue::Remove(int index) {
    if (!At(index)) return false;
    m_Items.erase(m_Items.begin() + index);
    for (int& cur : m_Current) {
        if (cur == index)     cur = -1;
        else if (cur > index) --cur;
    }
    RecountAndNotify(true);
    return true;
}

void ServiceQueue::Clear() {
    if (m_Items.empty() && m_Current == std::array<int, kQueueGroupCount>{-1, -1, -1}) return;
    m_Items.clear();
    m_Current.fill(-1);
    RecountAndNotify(true);
}

void ServiceQueue::ClearCategory(QueueCategory c) {
    if (Count(c) == 0) return;
    // Reasigna las marcas "actual" al nuevo índice tras compactar.
    std::vector<int> remap(m_Items.size(), -1);
    std::vector<QueueItem> kept;
    kept.reserve(m_Items.size());
    for (size_t i = 0; i < m_Items.size(); ++i) {
        if (m_Items[i].category == c) continue;
        remap[i] = static_cast<int>(kept.size());
        kept.push_back(std::move(m_Items[i]));
    }
    m_Items = std::move(kept);
    for (int& cur : m_Current)
        cur = (cur >= 0 && cur < static_cast<int>(remap.size())) ? remap[static_cast<size_t>(cur)] : -1;
    RecountAndNotify(true);
}

bool ServiceQueue::Swap(int from, int to) {
    const QueueItem* a = At(from);
    const QueueItem* b = At(to);
    if (!a || !b || from == to || a->category != b->category) return false;
    std::swap(m_Items[static_cast<size_t>(from)], m_Items[static_cast<size_t>(to)]);
    for (int& cur : m_Current) {
        if (cur == from)    cur = to;
        else if (cur == to) cur = from;
    }
    RecountAndNotify(true);
    return true;
}

bool ServiceQueue::MoveUp(int index) {
    const int p = PrevInCategory(index);
    return p >= 0 && Swap(index, p);
}

bool ServiceQueue::MoveDown(int index) {
    const int n = NextInCategory(index);
    return n >= 0 && Swap(index, n);
}

// ── Reproducción ────────────────────────────────────────────────────────────

bool ServiceQueue::SetCurrent(int index) {
    const QueueItem* it = At(index);
    if (!it) return false;
    int& cur = m_Current[static_cast<size_t>(GroupOf(it->category))];
    if (cur == index) return true;
    cur = index;
    Changed(false);
    return true;
}

void ServiceQueue::ClearCurrent(QueueGroup g) {
    int& cur = m_Current[static_cast<size_t>(g)];
    if (cur == -1) return;
    cur = -1;
    Changed(false);
}

void ServiceQueue::SetImageSeconds(int s) {
    m_ImageSeconds = std::clamp(s, kMinImageSeconds, kMaxImageSeconds);
}

namespace {
// Actual del grupo de `c` solo si realmente es un ítem de esa categoría; si no, -1.
int CurrentInCategory(const std::vector<QueueItem>& items, int cur, QueueCategory c) {
    if (cur < 0 || cur >= static_cast<int>(items.size())) return -1;
    return items[static_cast<size_t>(cur)].category == c ? cur : -1;
}
} // namespace

int ServiceQueue::Next(QueueCategory c) const {
    const int cur = CurrentInCategory(m_Items, CurrentIndex(c), c);
    if (cur < 0) return NthInCategory(c, 0);
    const int nxt = NextInCategory(cur);
    if (nxt >= 0) return nxt;
    return m_Loop ? NthInCategory(c, 0) : cur;
}

int ServiceQueue::Prev(QueueCategory c) const {
    const int cur = CurrentInCategory(m_Items, CurrentIndex(c), c);
    if (cur < 0) return NthInCategory(c, 0);
    const int prv = PrevInCategory(cur);
    if (prv >= 0) return prv;
    return m_Loop ? NthInCategory(c, Count(c) - 1) : cur;
}

int ServiceQueue::NextAuto(QueueCategory c) const {
    const int cur = CurrentInCategory(m_Items, CurrentIndex(c), c);
    if (cur < 0) return NthInCategory(c, 0);
    const int nxt = NextInCategory(cur);
    if (nxt >= 0) return nxt;
    return m_Loop ? NthInCategory(c, 0) : -1;
}

int ServiceQueue::AdvanceAuto(QueueCategory c) {
    const int nxt = NextAuto(c);
    if (nxt < 0) { ClearCurrent(GroupOf(c)); return -1; }
    SetCurrent(nxt);
    return nxt;
}

// ── JSON ────────────────────────────────────────────────────────────────────

namespace {

std::string GetStr(const json& o, const char* key, const std::string& def = {}) {
    auto it = o.find(key);
    return (it != o.end() && it->is_string()) ? it->get<std::string>() : def;
}

int GetInt(const json& o, const char* key, int def) {
    auto it = o.find(key);
    if (it == o.end()) return def;
    constexpr double lo = std::numeric_limits<int>::min(), hi = std::numeric_limits<int>::max();
    if (it->is_number_integer()) {
        const long long v = it->get<long long>();
        return static_cast<int>(std::clamp<long long>(v, static_cast<long long>(lo), static_cast<long long>(hi)));
    }
    if (it->is_number_float()) {
        const double v = it->get<double>();
        if (v != v) return def;  // NaN
        return static_cast<int>(std::clamp(v, lo, hi));
    }
    return def;
}

bool GetBool(const json& o, const char* key, bool def) {
    auto it = o.find(key);
    return (it != o.end() && it->is_boolean()) ? it->get<bool>() : def;
}

const json* GetArray(const json& o, const char* key) {
    auto it = o.find(key);
    return (it != o.end() && it->is_array()) ? &*it : nullptr;
}

void PutOptional(json& o, const char* key, const std::string& v) {
    if (!v.empty()) o[key] = v;
}

} // namespace

std::string ServiceQueue::ToJson(const ServiceSerializeOptions& opts) const {
    json j;
    j["format"]   = "proyecthor-service";
    j["version"]  = 1;
    j["name"]     = opts.name;
    j["template"] = opts.isTemplate;
    j["savedAt"]  = opts.savedAt;
    j["app"]      = opts.appVersion;
    auto& q = j["queue"]        = json::array();
    auto& v = j["videoQueue"]   = json::array();
    auto& o = j["overlayQueue"] = json::array();
    for (const auto& e : m_Items) {
        if (e.fromNote) continue;  // las citas del pósit se regeneran solas
        switch (e.category) {
            case QueueCategory::Videos: {
                json x = { {"title", e.title}, {"path", e.path}, {"kind", e.kind}, {"isImage", e.isImage} };
                PutOptional(x, "subtitle", e.subtitle);
                PutOptional(x, "data", e.data);
                v.push_back(std::move(x));
                break;
            }
            case QueueCategory::Overlays: {
                json x = { {"title", e.title}, {"path", e.path}, {"isCustom", e.isCustom} };
                PutOptional(x, "subtitle", e.subtitle);
                PutOptional(x, "data", e.data);
                o.push_back(std::move(x));
                break;
            }
            default: {
                // El "tab" decide la categoría al leer: se normaliza para que ida y vuelta coincidan.
                int tab = e.tab;
                if (ServiceQueue::CategoryFromTab(tab) != e.category)
                    tab = e.category == QueueCategory::Bible ? 1 : (e.category == QueueCategory::Documents ? 10 : 0);
                json x = { {"tab", tab}, {"title", e.title}, {"kind", e.kind}, {"path", e.path},
                           {"bibleBookIdx", e.bibleBookIdx}, {"bibleChapter", e.bibleChapter},
                           {"bibleRef", e.bibleRef} };
                PutOptional(x, "subtitle", e.subtitle);
                PutOptional(x, "data", e.data);
                q.push_back(std::move(x));
                break;
            }
        }
    }
    if (opts.includePlayback)
        j["playback"] = { {"autoAdvance", m_AutoAdvance}, {"imageSeconds", m_ImageSeconds}, {"loop", m_Loop} };
    try {
        return j.dump(2, ' ', false, json::error_handler_t::replace);
    } catch (...) {
        return "{}";
    }
}

bool ServiceQueue::LoadJson(std::string_view text, bool keepNoteItems) {
    // BOM UTF-8 inicial (algunos editores de Windows lo añaden).
    if (text.size() >= 3 && text.substr(0, 3) == "\xEF\xBB\xBF") text.remove_prefix(3);

    json j;
    try {
        j = json::parse(text.begin(), text.end(), nullptr, /*allow_exceptions=*/false);
        if (j.is_discarded()) {
            // UTF-8 inválido en alguna cadena: se reemplaza por U+FFFD y se reintenta una vez.
            const std::string clean = SanitizeUtf8(text);
            j = json::parse(clean.begin(), clean.end(), nullptr, false);
        }
    } catch (...) {
        return false;
    }
    if (j.is_discarded() || !j.is_object()) return false;

    std::vector<QueueItem> next;
    try {
        if (const json* arr = GetArray(j, "queue")) {
            for (const auto& it : *arr) {
                if (!it.is_object()) continue;
                QueueItem e;
                e.tab          = std::max(0, GetInt(it, "tab", 0));
                e.category     = CategoryFromTab(e.tab);
                e.title        = GetStr(it, "title");
                e.subtitle     = GetStr(it, "subtitle");
                e.kind         = GetStr(it, "kind");
                e.path         = GetStr(it, "path");
                e.data         = GetStr(it, "data");
                e.bibleBookIdx = GetInt(it, "bibleBookIdx", -1);
                e.bibleChapter = std::max(1, GetInt(it, "bibleChapter", 1));
                e.bibleRef     = GetStr(it, "bibleRef");
                next.push_back(std::move(e));
            }
        }
        if (keepNoteItems)
            for (const auto& e : m_Items) if (e.fromNote) next.push_back(e);
        if (const json* arr = GetArray(j, "videoQueue")) {
            for (const auto& it : *arr) {
                if (!it.is_object()) continue;
                QueueItem e;
                e.category = QueueCategory::Videos;
                e.title    = GetStr(it, "title");
                e.subtitle = GetStr(it, "subtitle");
                e.path     = GetStr(it, "path");
                e.kind     = GetStr(it, "kind");
                e.data     = GetStr(it, "data");
                e.isImage  = GetBool(it, "isImage", false);
                next.push_back(std::move(e));
            }
        }
        if (const json* arr = GetArray(j, "overlayQueue")) {
            for (const auto& it : *arr) {
                if (!it.is_object()) continue;
                QueueItem e;
                e.category = QueueCategory::Overlays;
                e.title    = GetStr(it, "title");
                e.subtitle = GetStr(it, "subtitle");
                e.path     = GetStr(it, "path");
                e.data     = GetStr(it, "data");
                e.isCustom = GetBool(it, "isCustom", false);
                next.push_back(std::move(e));
            }
        }
        auto pb = j.find("playback");
        if (pb != j.end() && pb->is_object()) {
            m_AutoAdvance = GetBool(*pb, "autoAdvance", m_AutoAdvance);
            SetImageSeconds(GetInt(*pb, "imageSeconds", m_ImageSeconds));
            m_Loop        = GetBool(*pb, "loop", m_Loop);
        }
    } catch (...) {
        return false;
    }

    m_Items = std::move(next);
    m_Current.fill(-1);
    RecountAndNotify(false);
    m_Dirty = false;  // cargar un culto no lo deja "modificado"
    return true;
}

} // namespace proyecthor::core
