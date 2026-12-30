#include "UiStrings.h"   // Tr()
// API remota para ProyecThor Mobile (/remote/*). Todo corre en el hilo de UI y
// reutiliza las mismas funciones que los botones del escritorio.
#include "SlintApp.h"

#include "BibleXmlIO.h"
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdlib>
#include <filesystem>

namespace fs = std::filesystem;
using nlohmann::json;

namespace ProyecThor::SlintUI {
namespace {

ApiReply Reply(const json& j, int status = 200) {
    return { status, j.dump(-1, ' ', false, json::error_handler_t::replace) };
}
ApiReply Fail(const std::string& message, int status = 400) { return Reply({{"error", message}}, status); }
ApiReply Ok() { return Reply({{"ok", true}}); }

std::string Param(const ApiParams& p, const char* key) {
    const auto it = p.find(key);
    return it == p.end() ? std::string() : it->second;
}
int IntParam(const ApiParams& p, const char* key, int def = -1) {
    const std::string s = Param(p, key);
    if (s.empty()) return def;
    char* end = nullptr;
    const long v = std::strtol(s.c_str(), &end, 10);
    return (*end == '\0') ? static_cast<int>(v) : def;
}
// Las rutas de la app van en UTF-8 (también en Windows).
fs::path FromUtf8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string ToUtf8(const fs::path& p) { const auto u = p.u8string(); return std::string(u.begin(), u.end()); }
std::string FileName(const std::string& path) { return ToUtf8(FromUtf8(path).filename()); }
std::string Stem(const std::string& path) { return ToUtf8(FromUtf8(path).stem()); }

} // namespace

const std::vector<SlintApp::MediaEntry>& SlintApp::RemoteEntries(int tab) {
    auto it = m_CachedTabEntries.find(tab);
    if (it == m_CachedTabEntries.end()) {
        std::vector<MediaEntry> saved = std::move(m_AllEntries);
        m_AllEntries.clear();
        if (tab == 0)      ScanSongs();
        else if (tab == 2) ScanMedia(false);
        else if (tab == 3) ScanMedia(true);
        it = m_CachedTabEntries.emplace(tab, std::move(m_AllEntries)).first;
        m_AllEntries = std::move(saved);
    }
    return it->second;
}

void SlintApp::RemoteShowTab(int tab) {
    if (m_ActiveTab == tab) return;
    StopHoverVideoPreview();
    m_ActiveTab = tab;
    m_Main->set_active_tab(tab);
    LoadTabData(tab);
}

// Biblia que el celular está leyendo: se carga aparte para no cambiar la del operador.
bool SlintApp::RemoteLoadBible(const std::string& file) {
    if (m_BiblePaths.empty()) ScanBibles();
    for (const auto& path : m_BiblePaths) {
        if (Stem(path) != file) continue;
        if (m_RemoteBiblePath == path) return true;
        ProyecThor::UI::BibleData loaded;
        if (!ProyecThor::UI::XmlIO::LoadBible(path, loaded)) return false;
        m_RemoteBible = std::move(loaded);
        m_RemoteBiblePath = path;
        m_RemoteWordIndex = {};
        return true;
    }
    return false;
}

ApiReply SlintApp::HandleMobileApi(const std::string& method, const std::string& route, const ApiParams& p) {
    const bool post = (method == "POST");

    // ── Lecturas ──
    if (!post) {
        if (route == "status") {
            std::lock_guard<std::mutex> lk(m_LiveSnapMutex);
            return Reply({{"isProjecting", m_LanFeeds[0].snap.isProjecting}, {"currentText", m_LanFeeds[0].snap.currentText}, {"ref", m_LanFeeds[0].snap.refText}});
        }
        if (route == "network-status") {
            const bool lan = IsLanRunning();
            const bool chat = m_ChatServer.IsRunning();
            return Reply({
                {"streaming", {{"active", lan}, {"url", lan ? m_LanServer->GetBaseURL() : std::string()}}},
                {"chat", {{"active", chat}, {"url", chat ? m_ChatServer.GetBaseURL() + "/chat" : std::string()}}}});
        }
        if (route == "songs") {
            json arr = json::array();
            for (const auto& e : RemoteEntries(0)) arr.push_back({{"file", e.path}, {"title", e.title}});
            return Reply(arr);
        }
        if (route == "songs/slides") {
            const std::string file = Param(p, "file");
            for (const auto& e : RemoteEntries(0)) {
                if (e.path == file) return Reply({{"slides", ParseSongStanzas(file)}});
            }
            return Fail(Tr("Canción no encontrada"), 404); // solo rutas de la biblioteca
        }
        if (route == "multimedia") {
            json arr = json::array();
            for (const auto& e : RemoteEntries(2)) {
                arr.push_back({{"filename", FileName(e.path)}, {"type", e.isVideo ? "video" : "image"}});
            }
            return Reply(arr);
        }
        if (route == "backgrounds") {
            json arr = json::array();
            for (const auto& e : RemoteEntries(3)) {
                arr.push_back({{"folder", "backgrounds"}, {"filename", FileName(e.path)}, {"isVideo", e.isVideo}});
            }
            return Reply(arr);
        }
        if (route == "styles") {
            json arr = json::array();
            for (const auto& name : m_StyleStore.names()) arr.push_back({{"name", name}});
            return Reply({{"styles", arr}});
        }
        if (route == "bibles") {
            if (m_BiblePaths.empty()) ScanBibles();
            json arr = json::array();
            for (const auto& path : m_BiblePaths) arr.push_back(Stem(path));
            return Reply(arr);
        }
        if (route.rfind("bibles/", 0) == 0) {
            if (!RemoteLoadBible(Param(p, "file"))) return Fail(Tr("No se pudo abrir la Biblia"), 404);
            const auto& books = m_RemoteBible.books;
            json arr = json::array();
            if (route == "bibles/books") {
                for (size_t i = 0; i < books.size(); ++i) {
                    arr.push_back({{"number", i}, {"name", books[i].name}, {"chapterCount", books[i].chapters.size()}});
                }
                return Reply(arr);
            }
            if (route == "bibles/search") {
                const std::string q = Param(p, "q");
                json reference = nullptr;
                const auto rq = ProyecThor::Bible::ParseReference(m_RemoteBible, q);
                if (rq.looksLikeReference && !rq.bookCandidates.empty()) {
                    const int bi = rq.bookCandidates.front();
                    const int chapter = rq.chapter < 1 ? 1 : rq.chapter;
                    if (chapter <= static_cast<int>(books[bi].chapters.size())) {
                        const auto& verses = books[bi].chapters[chapter - 1].verses;
                        int index = 0;
                        for (size_t v = 0; v < verses.size(); ++v) {
                            if (verses[v].number == rq.verse) index = static_cast<int>(v);
                        }
                        reference = {{"book", bi}, {"bookName", books[bi].name},
                                     {"chapter", rq.chapter < 1 ? json(nullptr) : json(chapter)}, {"verseIndex", index}};
                    }
                }
                if (q.size() >= 2) {
                    int total = 0;
                    for (const auto& h : m_RemoteWordIndex.Search(m_RemoteBible, q, 60, total)) {
                        const auto& verse = books[h.book].chapters[h.chapter].verses[h.verse];
                        arr.push_back({{"book", h.book}, {"bookName", books[h.book].name}, {"chapter", h.chapter + 1},
                                       {"verseNumber", verse.number}, {"verseIndex", h.verse}, {"text", verse.text}});
                    }
                }
                return Reply({{"reference", reference}, {"results", arr}});
            }
            const int bi = IntParam(p, "book");
            if (bi < 0 || bi >= static_cast<int>(books.size())) return Fail(Tr("Libro no válido"));
            if (route == "bibles/chapters") {
                for (size_t c = 0; c < books[bi].chapters.size(); ++c) arr.push_back({{"number", c + 1}});
                return Reply(arr);
            }
            if (route == "bibles/verses") {
                const int ch = IntParam(p, "chapter");
                if (ch < 1 || ch > static_cast<int>(books[bi].chapters.size())) return Fail(Tr("Capítulo no válido"));
                for (const auto& v : books[bi].chapters[ch - 1].verses) {
                    arr.push_back({{"number", v.number}, {"text", v.text}});
                }
                return Reply(arr);
            }
        }
        return Fail(Tr("Función aún no disponible en este PC"), 501);
    }

    // ── Acciones ──
    if (route == "live") {
        if ((Param(p, "on") == "1") != m_ProjectorVisible) ToggleAudienceWindow();
        return Ok();
    }
    if (OutputLockBlocks()) return Fail(Tr("La salida está bloqueada en el PC"), 423);

    if (route == "next" || route == "prev") {
        const int count = static_cast<int>(m_SlidesModel->row_count());
        if (count > 0) {
            const int cur = m_Main->get_active_slide_index();
            const int next = route == "prev" ? std::max(cur - 1, 0)
                                             : (cur < 0 ? 0 : std::min(cur + 1, count - 1));
            m_Main->set_active_slide_index(next);
            ProjectSlide(next);
        }
        return Ok();
    }
    if (route == "blank")     { ClearText(); return Ok(); }
    if (route == "clear-all") { ClearAll();  return Ok(); }
    if (route == "backgrounds/clear" || route == "multimedia/clear") { ClearBackground(); return Ok(); }

    if (route == "songs/select") {
        if (SongEditorDirty()) return Fail(Tr("Hay una canción sin guardar en el PC"), 409);
        const std::string file = Param(p, "file");
        const int index = IntParam(p, "index");
        RemoteShowTab(0);
        m_PlaylistFilterActive = false;
        m_SearchQuery.clear();
        m_Main->set_search_query("");
        RefreshLibraryModel();
        for (size_t i = 0; i < m_FilteredIndices.size(); ++i) {
            if (m_AllEntries[m_FilteredIndices[i]].path != file) continue;
            SelectLibraryItem(static_cast<int>(i));
            if (index < 0 || index >= static_cast<int>(m_SlidesModel->row_count())) return Fail(Tr("Diapositiva no válida"));
            m_Main->set_active_slide_index(index);
            ProjectSlide(index);
            return Ok();
        }
        return Fail(Tr("Canción no encontrada"), 404);
    }

    if (route == "bibles/select") {
        if (!RemoteLoadBible(Param(p, "file"))) return Fail(Tr("No se pudo abrir la Biblia"), 404);
        const int bi = IntParam(p, "book"), ch = IntParam(p, "chapter"), index = IntParam(p, "index");
        const auto& books = m_RemoteBible.books;
        if (bi < 0 || bi >= static_cast<int>(books.size()) ||
            ch < 1 || ch > static_cast<int>(books[bi].chapters.size()) ||
            index < 0 || index >= static_cast<int>(books[bi].chapters[ch - 1].verses.size())) {
            return Fail(Tr("Versículo no válido"));
        }
        RemoteShowTab(1);
        const auto version = std::find(m_BiblePaths.begin(), m_BiblePaths.end(), m_RemoteBiblePath);
        const int versionIdx = static_cast<int>(version - m_BiblePaths.begin());
        if (versionIdx != m_CurrentBibleVersionIdx || m_Bible.books.empty()) {
            LoadSelectedBible(versionIdx);
            m_Main->set_selected_bible_version_idx(versionIdx);
        }
        NavigateBibleTo(bi, ch, books[bi].chapters[ch - 1].verses[index].number);
        ProjectSlide(m_Main->get_active_slide_index());
        return Ok();
    }

    if (route == "multimedia/select" || route == "backgrounds/select") {
        const int tab = route == "multimedia/select" ? 2 : 3;
        const std::string filename = Param(p, "filename");
        for (const auto& e : RemoteEntries(tab)) {
            if (FileName(e.path) != filename) continue;
            const MediaEntry entry = e; // RemoteShowTab puede rehacer la caché
            RemoteShowTab(tab);
            m_SelectedPreviewEntry = entry;
            m_HasSelectedPreviewEntry = true;
            ProjectSelectedMedia();
            return Ok();
        }
        return Fail(Tr("Archivo no encontrado"), 404);
    }

    if (route == "styles/select") {
        const int idx = m_StyleStore.indexOf(Param(p, "name"));
        if (idx < 0) return Fail(Tr("Estilo no encontrado"), 404);
        ApplyCustomStyleToScreen(idx, -1);
        return Ok();
    }

    return Fail(Tr("Función aún no disponible en este PC"), 501);
}

} // namespace ProyecThor::SlintUI
