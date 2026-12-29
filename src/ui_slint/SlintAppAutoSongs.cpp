// Letras que avanzan escuchando: seguimiento por sonido (Canciones › Automático),
// huella de audio al grabar tiempos y CancionesAuto (experimental).
#include "SlintApp.h"
#include "AppPaths.h"
#include "domain/SongBlocks.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>

namespace ProyecThor::SlintUI {
namespace fs = std::filesystem;
namespace pc = proyecthor::core;

namespace {
// Rutas en UTF-8 también en Windows.
fs::path Utf8ToFsPath(const std::string& u8) { return fs::path(std::u8string(u8.begin(), u8.end())); }
std::string PathToUtf8(const fs::path& p) {
    const std::u8string u8 = p.u8string();
    return std::string(u8.begin(), u8.end());
}
int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
fs::path MetaDir() { return Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "songs_meta"; }

fs::path ChromaPath(const std::string& songPath) {
    std::string name = PathToUtf8(Utf8ToFsPath(songPath).filename());
    for (char& c : name) if (c == ':') c = '_';
    return MetaDir() / Utf8ToFsPath(name + ".chroma");
}

std::vector<pc::Chroma> LoadChroma(const fs::path& path) {
    std::ifstream f(path, std::ios::binary);
    const std::string data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    std::vector<pc::Chroma> frames;
    pc::ParseChroma(data, frames);
    return frames;
}

std::string ReadPlayers() {
    std::string out;
#if defined(__linux__)
    if (FILE* p = popen("timeout 2 playerctl -a metadata --format "
                        "'{{status}}\t{{artist}}\t{{title}}\t{{position}}\t{{mpris:length}}' 2>/dev/null", "r")) {
        char buf[512];
        while (std::fgets(buf, sizeof(buf), p)) out += buf;
        pclose(p);
    }
#endif
    return out;
}
} // namespace

// ── Canciones › Automático: seguir esta canción por el sonido ────────────────
bool SlintApp::StartSoundFollow(const std::string& songPath) {
    auto frames = LoadChroma(ChromaPath(songPath));
    if (frames.empty()) return false;
    if (!m_Listener.Start(m_Main->get_listen_mic(), { { songPath, std::move(frames) } })) return false;
    m_ListenMode = ListenMode::Song;
    return true;
}

void SlintApp::StopListening() {
    m_Listener.Stop();
    m_ListenMode = ListenMode::None;
}

// ── Huella de audio al grabar tiempos ───────────────────────────────────────
void SlintApp::StartChromaRecording() {
    if (m_Listener.Start(m_Main->get_listen_mic(), {}, true)) m_ListenMode = ListenMode::Record;
}

// Devuelve true si se guardó una huella utilizable.
bool SlintApp::SaveChromaRecording(const std::string& songPath) {
    if (m_ListenMode != ListenMode::Record) return false;
    m_Listener.Stop();
    const auto frames = m_Listener.TakeFrames();
    m_ListenMode = ListenMode::None;
    const size_t voiced = static_cast<size_t>(std::count_if(frames.begin(), frames.end(), [](const pc::Chroma& c) {
        return std::any_of(c.begin(), c.end(), [](float v) { return v != 0.0f; });
    }));
    std::error_code ec;
    if (voiced < 100 || voiced < frames.size() / 5) {   // casi todo silencio: no sirve
        fs::remove(ChromaPath(songPath), ec);
        return false;
    }
    fs::create_directories(MetaDir(), ec);
    std::ofstream out(ChromaPath(songPath), std::ios::binary | std::ios::trunc);
    const std::string data = pc::SerializeChroma(frames);
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    return static_cast<bool>(out);
}

// ── CancionesAuto ───────────────────────────────────────────────────────────
void SlintApp::BindAutoSongs() {
    m_Main->on_toggle_auto_songs([this]() {
        if (m_AutoOn) StopAutoSongs(true);
        else StartAutoSongs();
    });
    m_Main->on_auto_songs_options_changed([this]() {
        SavePersistedState();
        FillAutoLines();                                   // por si cambió la limpieza
        if (!m_AutoShown.empty()) ShowAutoText(std::string(m_AutoShown));
        const int mode = (m_Main->get_auto_songs_local() ? 1 : 0) + (m_Main->get_auto_songs_choose() ? 2 : 0);
        if (mode != m_AutoSearchMode) m_AutoTrackKey = "\n";   // solo estas opciones obligan a buscar de nuevo
        m_AutoSearchMode = mode;
    });
    m_Main->on_auto_songs_pick([this](int i) {
        if (i < 0 || i >= static_cast<int>(m_AutoChoices.size())) return;
        const pc::LyricsHit hit = m_AutoChoices[i];
        if (!m_Main->get_auto_songs_by_text()) m_AutoPicked[m_AutoTrackKey] = hit;
        ++m_AutoGen;
        m_AutoChoices.clear();
        SetChoiceLabels({});
        ApplyLyricsChoice(hit);
    });
    m_Main->on_auto_songs_search([this]() {
        if (!m_AutoOn) StartAutoSongs();
        SetAutoBlocks({});
        ShowChoices();
    });
    m_Main->on_auto_songs_restart([this]() {
        if (!m_AutoOn || m_AutoBlocks.empty()) return;
        m_AutoPaused = false;
        m_Main->set_auto_songs_paused(false);
        SeekAutoClock(0);
    });
    m_Main->on_auto_songs_play_pause([this]() {
        if (!m_AutoOn || m_AutoBlocks.empty()) return;
        const int64_t pos = AutoClockPos();
        m_AutoPaused = !m_AutoPaused;
        SeekAutoClock(pos);
        m_Main->set_auto_songs_paused(m_AutoPaused);
    });
    // Clic en una línea (modo Texto): la canción va por ahí.
    m_Main->on_auto_songs_jump([this](int i) {
        if (!m_AutoOn || !m_Main->get_auto_songs_by_text() || i < 0 || i >= static_cast<int>(m_AutoBlocks.size())) return;
        SeekAutoClock(m_AutoBlocks[i].timeMs - m_Main->get_auto_songs_lead() * 100);
    });
    m_Main->on_auto_songs_show_choices([this]() {
        if (!m_AutoOn) { m_Main->set_auto_songs_status_code(19); return; }
        m_AutoPicked.erase(m_AutoTrackKey);
        ShowChoices();
    });
    m_Main->on_listen_source_changed([this]() {
        if (m_AutoOn) { StopAutoSongs(true); StartAutoSongs(); }
        else if (m_ListenMode == ListenMode::Song) StopAutoLyrics();
    });
}

void SlintApp::StartAutoSongs() {
    StopAutoLyrics();
    CancelTimingRecord();
    m_AutoOn = true;
    m_AutoOwnClock = false;
    m_AutoTrack = {};
    m_AutoSearchMode = (m_Main->get_auto_songs_local() ? 1 : 0) + (m_Main->get_auto_songs_choose() ? 2 : 0);
    m_AutoTrackKey = "\n";   // fuerza la primera lectura
    m_AutoBlocks.clear();
    m_AutoShown.clear();
    m_AutoPolling = false;
    m_AutoPollAt = 0;
    m_Main->set_auto_songs_on(true);
    m_Main->set_auto_songs_title("");
    m_Main->set_auto_songs_status_code(m_Main->get_auto_songs_by_text()
        ? 2 : 1);
    m_AutoTimer.start(slint::TimerMode::Repeated, std::chrono::milliseconds(200), [this]() { AutoSongsTick(); });
    if (m_Main->get_listen_mic()) StartAutoBySound();
}

// `clearText`: quita de pantalla la línea que puso el modo (al detenerlo a mano).
void SlintApp::StopAutoSongs(bool clearText) {
    if (!m_AutoOn) return;
    m_AutoOn = false;
    ++m_AutoGen;
    m_AutoTimer.stop();
    if (m_ListenMode == ListenMode::Auto) StopListening();
    if (clearText && !m_AutoShown.empty()) ShowAutoText("");
    m_AutoShown.clear();
    m_Main->set_auto_songs_on(false);
    m_Main->set_auto_songs_status_code(0);
}

std::string SlintApp::CleanAuto(const std::string& text) const {
    return pc::CleanLyricText(text, m_Main->get_auto_songs_no_parens(), m_Main->get_auto_songs_no_slashes());
}

void SlintApp::FillAutoLines() {
    auto model = std::make_shared<slint::VectorModel<slint::SharedString>>();
    for (const auto& b : m_AutoBlocks) model->push_back(slint::SharedString(CleanAuto(b.text)));
    m_Main->set_auto_songs_lines(model);
}

void SlintApp::SetAutoBlocks(std::vector<pc::LyricBlock> blocks) {
    m_AutoBlocks = std::move(blocks);
    FillAutoLines();
    m_Main->set_auto_songs_index(-1);
    m_AutoPaused = false;
    m_Main->set_auto_songs_paused(false);
}

int64_t SlintApp::AutoClockPos() const {
    if (m_AutoPaused) return m_AutoPausePos;
    if (m_AutoOwnClock) return NowMs() - m_AutoClockStart;
    return m_AutoTrack.positionMs + (m_AutoTrack.playing ? NowMs() - m_AutoTrackAt : 0);
}

// El operador mueve el reloj: desde aquí manda el propio, no el reproductor.
void SlintApp::SeekAutoClock(int64_t posMs) {
    m_AutoOwnClock = true;
    m_AutoClockStart = NowMs() - posMs;
    m_AutoPausePos = posMs;
}

// Canciones grabadas por el operador (con huella): respaldo cuando no hay letra publicada.
void SlintApp::StartAutoBySound() {
    std::vector<pc::FollowSong> songs;
    m_AutoSound.clear();
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(Utf8ToFsPath(ProyecThor::SongsPath()), ec)) {
        const std::string path = PathToUtf8(entry.path());
        auto frames = LoadChroma(ChromaPath(path));
        if (frames.empty()) continue;
        std::string name = PathToUtf8(entry.path().filename());
        for (char& c : name) if (c == ':') c = '_';
        std::ifstream f(MetaDir() / Utf8ToFsPath(name + ".json"));
        const auto meta = nlohmann::json::parse(f, nullptr, false);
        if (!meta.is_object() || !meta.contains("cues") || !meta["cues"].is_array()) continue;
        std::vector<pc::LyricBlock> blocks;
        for (const auto& c : meta["cues"])
            if (c.is_object() && c.contains("ms") && c["ms"].is_number_integer() && c.contains("text") && c["text"].is_string())
                blocks.push_back({ c["ms"].get<int64_t>(), c["text"].get<std::string>() });
        if (blocks.empty()) continue;
        const std::string title = meta.value("title", PathToUtf8(entry.path().stem()));
        m_AutoSound.push_back({ title, std::move(blocks) });
        songs.push_back({ path, std::move(frames) });
    }
    if (songs.empty()) {
        if (m_Main->get_listen_mic())
            m_Main->set_auto_songs_status_code(3);
        return;
    }
    if (m_Listener.Start(m_Main->get_listen_mic(), std::move(songs))) {
        m_ListenMode = ListenMode::Auto;
        m_AutoSoundSong = -1;
        m_Main->set_auto_songs_status_code(4);
    } else {
        m_Main->set_auto_songs_status_code(5);
    }
}

void SlintApp::ShowAutoText(const std::string& text) {
    if (OutputLockBlocks()) return;
    m_AutoShown = text;   // se guarda sin limpiar: es con lo que se compara
    const std::string clean = CleanAuto(text);
    if (!clean.empty()) EnsureAudienceOutput();
    m_LiveIsBible = false;
    m_RawLiveText = clean;
    m_RawLiveRef.clear();
    m_LiveSongSlides.clear();
    m_LiveSongPath.clear();
    m_LiveSongIdx = -1;
    for (int i = 0; i < static_cast<int>(m_Screens.size()); ++i)
        if (IsScreenTargeted(i)) SetScreenLiveText(m_Screens[i], m_RawLiveText, m_RawLiveRef, false);
    SyncTilesState();
    SyncScreenOutputs();
    if (IsScreenTargeted(0)) TriggerSlideTransition();
}

bool SlintApp::FindLocalSong(const std::string& player) {
    std::error_code ec;
    fs::path bestPath;
    double bestScore = 0;
    for (const auto& entry : fs::directory_iterator(Utf8ToFsPath(ProyecThor::SongsPath()), ec)) {
        std::string name = PathToUtf8(entry.path().filename());
        for (char& c : name) if (c == ':') c = '_';
        std::ifstream mf(MetaDir() / Utf8ToFsPath(name + ".json"));
        const auto meta = nlohmann::json::parse(mf, nullptr, false);
        const std::string title = meta.is_object() && meta.contains("title") && meta["title"].is_string()
            ? meta["title"].get<std::string>() : PathToUtf8(entry.path().stem());
        if (!pc::TitleMatches(player, title)) continue;
        int found = 0;
        const double score = pc::TitleScore(player, title, &found) + found * 0.01;   // a igualdad, la más específica
        if (score > bestScore) { bestScore = score; bestPath = entry.path(); }
    }
    if (!bestPath.empty()) {
        std::ifstream body(bestPath, std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(body)), std::istreambuf_iterator<char>());
        m_AutoLocalSlides = pc::SplitSongBlocks(text);
        m_AutoLocalPath = PathToUtf8(bestPath);
        return !m_AutoLocalSlides.empty();
    }
    return false;
}

void SlintApp::AutoSongsTrackChanged(const pc::PlayerTrack& track) {
    const uint64_t gen = ++m_AutoGen;
    if (m_ListenMode == ListenMode::Auto) StopListening();
    SetAutoBlocks({});
    if (!m_AutoShown.empty()) ShowAutoText("");
    // Cada canción con su delay; las nuevas salen 1 s antes.
    const auto delay = m_AutoDelays.find(m_AutoTrackKey);
    m_Main->set_auto_songs_lead(delay == m_AutoDelays.end() ? 10 : delay->second);
    m_AutoLocalSlides.clear();
    m_AutoLocalPath.clear();
    m_AutoChoices.clear();
    SetChoiceLabels({});
    const std::string label = track.artist.empty() ? track.title : track.artist + " — " + track.title;
    m_Main->set_auto_songs_title(slint::SharedString(label));
    if (track.title.empty()) {
        m_Main->set_auto_songs_status_code(6);
        StartAutoBySound();
        return;
    }
    // Primero mis canciones: su letra, con sus tiempos si los tiene.
    if (m_Main->get_auto_songs_local() && FindLocalSong(label)) {
        std::string name = PathToUtf8(Utf8ToFsPath(m_AutoLocalPath).filename());
        for (char& c : name) if (c == ':') c = '_';
        std::ifstream f(MetaDir() / Utf8ToFsPath(name + ".json"));
        const auto meta = nlohmann::json::parse(f, nullptr, false);
        if (meta.is_object() && meta.contains("lrc") && meta["lrc"].is_string()) {
            auto blocks = pc::BlocksFromSlides(pc::ParseLrc(meta["lrc"].get<std::string>()), m_AutoLocalSlides);
            if (!blocks.empty()) {
                SetAutoBlocks(std::move(blocks));
                m_Main->set_auto_songs_status_code(7);
                return;
            }
        }
        // Tiempos grabados por mí: se sigue por el sonido (van referidos a esa grabación).
        if (meta.is_object() && meta.contains("cues") && !LoadChroma(ChromaPath(m_AutoLocalPath)).empty()) {
            StartAutoBySound();
            return;
        }
    }
    if (const auto it = m_AutoPicked.find(m_AutoTrackKey); it != m_AutoPicked.end()) {
        ApplyLyricsChoice(it->second);
        return;
    }
    if (m_Main->get_auto_songs_choose()) {
        ShowChoices();
        return;
    }
    m_Main->set_auto_songs_status_code(8);
    SearchAutoLyrics(pc::LyricsQueries(track.artist, track.title), 0, gen, label, track.lengthMs / 1000.0);
}

void SlintApp::SetChoiceLabels(const std::vector<pc::LyricsHit>& hits) {
    auto model = std::make_shared<slint::VectorModel<slint::SharedString>>();
    for (const auto& h : hits) {
        const int secs = static_cast<int>(h.durationSec);
        char length[16] = "";
        if (secs > 0) std::snprintf(length, sizeof(length), "  ·  %d:%02d", secs / 60, secs % 60);
        const std::string artist = h.artist != "Mi canción" ? h.artist : (m_UiLanguage == "en" ? "My song" : h.artist);
        model->push_back(slint::SharedString(h.title + " — " + artist + length));
    }
    m_Main->set_auto_songs_choices(model);
}

// Todas las letras con tiempos que salgan de las búsquedas, para que elija el operador.
void SlintApp::ShowChoices() {
    const bool byText = m_Main->get_auto_songs_by_text();
    const std::string typed = std::string(m_Main->get_auto_songs_query());
    std::vector<std::string> queries;
    if (byText) {
        if (typed.find_first_not_of(" \t") == std::string::npos) {
            m_Main->set_auto_songs_status_code(2);
            return;
        }
        m_AutoLabel = typed;
        m_AutoLength = m_AutoTrack.playing ? m_AutoTrack.lengthMs / 1000.0 : 0;
        queries = pc::LyricsQueries("", typed);
        if (queries.empty()) queries = { typed };
        m_AutoLocalSlides.clear();
        m_AutoLocalPath.clear();
        m_Main->set_auto_songs_title(slint::SharedString(typed));
    } else {
        if (m_AutoTrack.title.empty()) { m_Main->set_auto_songs_status_code(20); return; }
        m_AutoLabel = m_AutoTrack.artist + " " + m_AutoTrack.title;
        m_AutoLength = m_AutoTrack.lengthMs / 1000.0;
        queries = pc::LyricsQueries(m_AutoTrack.artist, m_AutoTrack.title);
    }
    m_AutoChoices.clear();
    SetChoiceLabels({});
    SetAutoBlocks({});
    if (!m_AutoShown.empty()) ShowAutoText("");
    m_Main->set_auto_songs_status_code(9);
    // Mi canción con sus propios tiempos va primera.
    if (byText && m_Main->get_auto_songs_local() && FindLocalSong(typed)) {
        std::string name = PathToUtf8(Utf8ToFsPath(m_AutoLocalPath).filename());
        for (char& ch : name) if (ch == ':') ch = '_';
        std::ifstream f(MetaDir() / Utf8ToFsPath(name + ".json"));
        const auto meta = nlohmann::json::parse(f, nullptr, false);
        if (meta.is_object() && meta.contains("lrc") && meta["lrc"].is_string()) {
            pc::LyricsHit mine;
            mine.title = PathToUtf8(Utf8ToFsPath(m_AutoLocalPath).stem());
            mine.artist = "Mi canción";
            mine.synced = meta["lrc"].get<std::string>();
            m_AutoChoices.push_back(std::move(mine));
        }
    }
    CollectChoices(std::move(queries), 0, ++m_AutoGen);
}

void SlintApp::CollectChoices(std::vector<std::string> queries, size_t next, uint64_t gen) {
    if (next >= queries.size() || m_AutoChoices.size() >= 20) {
        // Primero las que mejor cuadran por título y duración.
        const std::string label = m_AutoLabel;
        const double length = m_AutoLength;
        const auto score = [&](const pc::LyricsHit& h) {
            if (h.artist == "Mi canción") return 10.0;
            const double diff = length > 0 ? std::abs(h.durationSec - length) : 0;
            return pc::TitleScore(label, h.title) + pc::TitleScore(label, h.artist) * 0.5 - std::min(diff, 120.0) / 120.0;
        };
        std::stable_sort(m_AutoChoices.begin(), m_AutoChoices.end(),
                         [&](const pc::LyricsHit& a, const pc::LyricsHit& b) { return score(a) > score(b); });
        SetChoiceLabels(m_AutoChoices);
        m_Main->set_auto_songs_status_code(m_AutoChoices.empty() ? 10
                                                            : 11);
        return;
    }
    const std::string query = queries[next];
    FetchLyrics(query, [this, queries = std::move(queries), next, gen](bool, std::vector<pc::LyricsHit> hits) {
        if (gen != m_AutoGen || !m_AutoOn) return;
        for (auto& h : hits) {
            if (h.synced.empty()) continue;
            const bool seen = std::any_of(m_AutoChoices.begin(), m_AutoChoices.end(),
                                          [&h](const pc::LyricsHit& o) { return o.synced == h.synced; });
            if (!seen) m_AutoChoices.push_back(std::move(h));
        }
        CollectChoices(queries, next + 1, gen);
    });
}

void SlintApp::ApplyLyricsChoice(const pc::LyricsHit& hit) {
    if (m_ListenMode == ListenMode::Auto) StopListening();
    // Sin reproductor sonando, la canción empieza a contar al elegirla.
    m_AutoOwnClock = m_Main->get_auto_songs_by_text() && !m_AutoTrack.playing;
    m_AutoClockStart = NowMs();
    const auto lines = pc::ParseLrc(hit.synced);
    auto mine = pc::BlocksFromSlides(lines, m_AutoLocalSlides);
    const bool own = !mine.empty();
    SetAutoBlocks(own ? std::move(mine) : pc::BuildLyricBlocks(lines));
    m_Main->set_auto_songs_status_code(own ? 12 : 13);
}

// Prueba cada búsqueda hasta dar con una letra cuyo título cuadre con lo que suena.
void SlintApp::SearchAutoLyrics(std::vector<std::string> queries, size_t next, uint64_t gen,
                                std::string label, double lengthSec) {
    if (next >= queries.size()) {
        m_Main->set_auto_songs_status_code(14);
        StartAutoBySound();
        return;
    }
    const std::string query = queries[next];
    FetchLyrics(query, [this, queries = std::move(queries), next, gen, label, lengthSec]
                       (bool ok, std::vector<pc::LyricsHit> hits) {
        if (gen != m_AutoGen || !m_AutoOn) return;
        if (!ok) {
            m_Main->set_auto_songs_status_code(15);
            StartAutoBySound();
            return;
        }
        // Con búsquedas cortas salen otras canciones: el título tiene que cuadrar.
        hits.erase(std::remove_if(hits.begin(), hits.end(), [&label](const pc::LyricsHit& h) {
            return !pc::HitMatches(label, h.title, h.artist);
        }), hits.end());
        const int best = pc::PickSyncedHit(hits, lengthSec);
        if (best < 0) {
            SearchAutoLyrics(queries, next + 1, gen, label, lengthSec);
            return;
        }
        const auto lines = pc::ParseLrc(hits[best].synced);
        auto mine = pc::BlocksFromSlides(lines, m_AutoLocalSlides);
        const bool own = !mine.empty();
        SetAutoBlocks(own ? std::move(mine) : pc::BuildLyricBlocks(lines));
        m_Main->set_auto_songs_status_code(own ? 12 : 16);
    });
}

void SlintApp::AutoSongsTick() {
    if (!m_AutoOn) return;
    const int64_t now = NowMs();
    const bool mic = m_Main->get_listen_mic();

    // Qué dice el reproductor (una vez por segundo, fuera del hilo de interfaz).
    if (!mic && !m_AutoPolling && now - m_AutoPollAt >= 1000) {
        m_AutoPolling = true;
        m_AutoPollAt = now;
        auto alive = m_AppAliveFlag;
        SpawnTracked([this, alive]() {
            const std::string out = ReadPlayers();
            slint::invoke_from_event_loop([this, alive, out]() {
                if (!*alive || !m_AutoOn) return;
                m_AutoPolling = false;
                m_AutoTrack = pc::PickPlayerTrack(out);
                m_AutoTrackAt = NowMs();
                const std::string key = m_AutoTrack.artist + "\n" + m_AutoTrack.title;
                if (key != m_AutoTrackKey) {
                    const bool first = m_AutoTrackKey == "\n";
                    m_AutoTrackKey = key;
                    if (!m_Main->get_auto_songs_by_text()) {
                        AutoSongsTrackChanged(m_AutoTrack);
                    } else if (!first && !m_AutoOwnClock && !m_AutoBlocks.empty()) {
                        SetAutoBlocks({});
                        if (!m_AutoShown.empty()) ShowAutoText("");
                        m_Main->set_auto_songs_status_code(17);
                    }
                }
            });
        });
    }

    // Delay en décimas de segundo; se recuerda para esta canción.
    const int lead = m_Main->get_auto_songs_lead();
    if (!m_AutoTrack.title.empty()) m_AutoDelays[m_AutoTrackKey] = lead;
    const int64_t leadMs = lead * 100;

    int index = -1;
    if (m_ListenMode == ListenMode::Auto) {
        const auto state = m_Listener.State();
        if (state.song < 0 || state.song >= static_cast<int>(m_AutoSound.size())) return;
        if (state.song != m_AutoSoundSong || m_AutoBlocks.empty()) {
            m_AutoSoundSong = state.song;
            SetAutoBlocks(m_AutoSound[state.song].blocks);
            m_Main->set_auto_songs_title(slint::SharedString(m_AutoSound[state.song].title));
            m_Main->set_auto_songs_status_code(18);
        }
        const int64_t pos = static_cast<int64_t>(state.posSec * 1000) + leadMs;
        for (int i = 0; i < static_cast<int>(m_AutoBlocks.size()) && m_AutoBlocks[i].timeMs <= pos; ++i) index = i;
    } else {
        if (m_AutoBlocks.empty() || (!m_AutoOwnClock && !m_AutoPaused && !m_AutoTrack.playing)) return;
        const int64_t pos = AutoClockPos() + leadMs;
        for (int i = 0; i < static_cast<int>(m_AutoBlocks.size()) && m_AutoBlocks[i].timeMs <= pos; ++i) index = i;
    }
    const std::string text = index < 0 ? std::string() : m_AutoBlocks[index].text;
    m_Main->set_auto_songs_index(index);
    if (text != m_AutoShown) ShowAutoText(text);
}

} // namespace ProyecThor::SlintUI
