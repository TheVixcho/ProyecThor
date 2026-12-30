#include "UiStrings.h"   // Tr()
// Biblia: pasaje paralelo (lectura y proyección lado a lado) y texto a voz.
#include "SlintApp.h"
#include "AppPaths.h"
#include "BibleSearch.h"
#include "BibleXmlIO.h"

#include <algorithm>
#include <filesystem>

namespace ProyecThor::SlintUI {
namespace fs = std::filesystem;

void SlintApp::BindBibleExtras() {
    // Solo fuentes libres (OFL); si no están instaladas se usa la predeterminada del sistema.
    m_Main->set_serif_family("Noto Serif");
    m_Main->set_sans_family("Noto Sans");
    m_Main->on_reader_changed([this]() { SavePersistedState(); });
    m_Main->on_bible_fullscreen([this](bool on) { m_Main->window().set_fullscreen(on); });

    m_Main->on_par_opened([this]() {
        if (m_ParVersionIdx < 0 && !m_BiblePaths.empty())
            LoadParallelVersion(m_CurrentBibleVersionIdx);
    });
    m_Main->on_par_cycle_version([this]() {
        if (m_BiblePaths.empty()) return;
        LoadParallelVersion((m_ParVersionIdx + 1) % static_cast<int>(m_BiblePaths.size()));
        SearchParallel(std::string(m_Main->get_par_query()));
    });
    m_Main->on_par_search([this](slint::SharedString q) { SearchParallel(std::string(q)); });
    m_Main->on_par_project([this]() { ProjectParallel(); });

    m_Main->on_tts_opened([this]() {
        m_Main->set_tts_available(!ProyecThor::Tts::Speaker::FindEngine().empty());
        LoadTtsText(0);
    });
    m_Main->on_tts_load([this](int what) { LoadTtsText(what); });
    m_Main->on_tts_play([this]() {
        ProyecThor::Tts::Options opt;
        static const char* kLang[] = { "es", "es-419", "en-us", "pt-br" };
        opt.language = kLang[std::clamp(m_Main->get_tts_language(), 0, 3)];
        opt.female = m_Main->get_tts_voice() == 1;
        opt.wpm = static_cast<int>(m_Main->get_tts_speed());
        opt.pitch = static_cast<int>(m_Main->get_tts_pitch());
        if (!m_Speaker.Speak(std::string(m_Main->get_tts_text()), opt)) {
            ShowToast(Tr("No se pudo leer el texto (¿está instalado eSpeak NG?)"));
            return;
        }
        m_Main->set_tts_speaking(true);
        m_TtsTimer.start(slint::TimerMode::Repeated, std::chrono::milliseconds(300), [this]() {
            if (m_Speaker.IsSpeaking()) return;
            m_Speaker.Stop();
            m_Main->set_tts_speaking(false);
            m_TtsTimer.stop();
        });
    });
    m_Main->on_tts_stop([this]() {
        m_Speaker.Stop();
        m_Main->set_tts_speaking(false);
        m_TtsTimer.stop();
    });
}

void SlintApp::LoadParallelVersion(int idx) {
    if (idx < 0 || idx >= static_cast<int>(m_BiblePaths.size())) return;
    ProyecThor::UI::BibleData loaded;
    if (!ProyecThor::UI::XmlIO::LoadBible(m_BiblePaths[idx], loaded)) {
        ShowToast(Tr("No se pudo abrir esa versión"));
        return;
    }
    m_ParBible = std::move(loaded);
    m_ParVersionIdx = idx;
    m_Main->set_par_version(slint::SharedString(fs::path(m_BiblePaths[idx]).stem().u8string()));
}

void SlintApp::SearchParallel(const std::string& query) {
    if (m_ParVersionIdx < 0) LoadParallelVersion(m_CurrentBibleVersionIdx);
    auto model = std::make_shared<slint::VectorModel<ParallelVerse>>();
    m_ParText.clear();
    m_ParLiveRef.clear();
    // Varias citas separadas por «;» se muestran (y se proyectan) seguidas.
    struct Passage { std::string ref, text; std::vector<std::pair<int, std::string>> verses; };
    std::vector<Passage> passages;
    std::string missing;
    for (size_t start = 0; start <= query.size();) {
        size_t end = query.find(';', start);
        if (end == std::string::npos) end = query.size();
        std::string part = query.substr(start, end - start);
        start = end + 1;
        part.erase(0, part.find_first_not_of(" \t"));
        part.erase(part.find_last_not_of(" \t") + 1);
        if (part.empty()) continue;

        Passage found;
        const auto rq = ProyecThor::Bible::ParseReference(m_ParBible, part);
        if (!rq.bookCandidates.empty() && rq.chapter > 0) {
            const auto& book = m_ParBible.books[rq.bookCandidates.front()];
            const auto wanted = ProyecThor::Bible::ExpandRanges(rq.ranges);
            for (const auto& ch : book.chapters) {
                if (ch.number != rq.chapter) continue;
                std::vector<int> shown;
                for (const auto& v : ch.verses) {
                    if (!wanted.empty() && !std::binary_search(wanted.begin(), wanted.end(), v.number)) continue;
                    found.verses.emplace_back(v.number, v.text);
                    shown.push_back(v.number);
                    if (!found.text.empty()) found.text += " ";
                    if (!wanted.empty() && wanted.size() > 1) found.text += std::to_string(v.number) + " ";
                    found.text += v.text;
                }
                if (!shown.empty()) {
                    found.ref = book.name + " " + std::to_string(ch.number);
                    if (!wanted.empty()) found.ref += ":" + ProyecThor::Bible::FormatVerseList(shown);
                }
            }
        }
        if (found.ref.empty()) missing += (missing.empty() ? "" : "; ") + part;
        else passages.push_back(std::move(found));
    }
    const bool several = passages.size() > 1;
    for (const auto& p : passages) {
        if (several) model->push_back(ParallelVerse{ -1, slint::SharedString(p.ref) });
        for (const auto& [number, text] : p.verses) model->push_back(ParallelVerse{ number, slint::SharedString(text) });
        if (!m_ParText.empty()) m_ParText += "\n";
        m_ParText += several ? p.ref + " — " + p.text : p.text;
        if (!m_ParLiveRef.empty()) m_ParLiveRef += "; ";
        m_ParLiveRef += p.ref;
    }
    if (!m_ParLiveRef.empty()) m_ParLiveRef += " (" + std::string(m_Main->get_par_version()) + ")";
    if (!missing.empty()) ShowToast(Tr("No se encontró la cita «") + missing + "»");
    m_Main->set_par_ref(slint::SharedString(m_ParLiveRef));
    m_Main->set_par_verses(model);
}

void SlintApp::ProjectParallel() {
    if (m_ParText.empty()) { ShowToast(Tr("Busca primero el pasaje paralelo")); return; }
    // El pasaje principal: la selección, o el versículo marcado en la lectura.
    if (m_Main->get_bible_sel_active()) m_Main->invoke_bible_sel_project();
    else m_Main->invoke_slide_clicked(std::max(0, m_Main->get_active_slide_index()));
    if (m_Screens.empty() || m_Screens[0].displayText.empty()) {
        ShowToast(Tr("Proyecta primero el pasaje principal en Público"));
        return;
    }
    m_ParLeft = m_Screens[0].displayText;
    m_ParActive = true;
    SyncScreenOutputs();
}

// Devuelve true si el modo paralelo manda sobre la pantalla dividida.
bool SlintApp::ApplyParallelTiles() {
    if (!m_ParActive) return false;
    if (m_Screens.empty() || m_Screens[0].displayText != m_ParLeft) {
        // Cambió lo proyectado: se vuelve a la configuración de pantalla dividida del usuario.
        m_ParActive = false;
        m_Projector->set_tile2_ref("");
        return false;
    }
    m_Projector->set_tiles_enabled(true);
    m_Projector->set_tiles_layout(0);
    m_Projector->set_tiles_show_divider(true);
    m_Projector->set_tile2_text(slint::SharedString(m_ParText));
    m_Projector->set_tile2_ref(slint::SharedString(m_ParLiveRef));
    m_Main->set_live_tile2_text(slint::SharedString(m_ParText));
    return true;
}

void SlintApp::LoadTtsText(int what) {
    std::string out;
    const auto marks = m_Main->get_bible_multi_sel();
    const int active = m_Main->get_active_slide_index();
    const int count = static_cast<int>(m_SlidesModel->row_count());
    bool anyMarked = false;
    for (int i = 0; marks && i < static_cast<int>(marks->row_count()) && i < count; ++i)
        if (marks->row_data(i).value_or(false)) anyMarked = true;
    for (int i = 0; i < count; ++i) {
        const bool take = what == 1
            || (anyMarked ? marks->row_data(i).value_or(false) : i == active);
        if (!take) continue;
        if (auto s = m_SlidesModel->row_data(i)) {
            if (!out.empty()) out += "\n";
            out += std::string(s->body);
        }
    }
    m_Main->set_tts_text(slint::SharedString(out));
}

} // namespace ProyecThor::SlintUI
