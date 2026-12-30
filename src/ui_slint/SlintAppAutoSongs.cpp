// Letras que avanzan escuchando: seguimiento por sonido (Canciones › Automático),
// huella de audio al grabar tiempos y CancionesAuto (experimental).
#include "SlintApp.h"
#include "AppPaths.h"
#include "domain/SongBlocks.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <thread>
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

// PROYECTHOR_AUTO_LOG=1: cuenta en la consola qué decide CancionesAuto.
void AutoLog(const std::string& line) {
    static const bool on = std::getenv("PROYECTHOR_AUTO_LOG") != nullptr;
    if (!on) return;
    static std::string last;
    if (line == last) return;
    last = line;
    std::fprintf(stderr, "[auto %lld] %s\n", static_cast<long long>(std::time(nullptr)), line.c_str());
}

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
#if defined(__linux__)
bool HasSongRec() { return std::system("command -v songrec >/dev/null 2>&1 && command -v parec >/dev/null 2>&1") == 0; }

// Graba 10 s del micrófono y devuelve lo que contesta SongRec. Solo sale del
// equipo la huella que calcula SongRec; el audio temporal se borra enseguida.
std::string RecordAndRecognize(bool microphone, int seconds, const std::string& wavPath, bool& heard) {
    heard = false;
    std::string pcm;
    const std::string record = "timeout " + std::to_string(seconds) + " parec --raw --format=s16le --rate=16000 --channels=1 -d '"
        + ProyecThor::Core::LiveListener::CaptureDevice(microphone) + "' 2>/dev/null";
    if (FILE* p = popen(record.c_str(), "r")) {
        char buf[4096];
        for (size_t n; (n = std::fread(buf, 1, sizeof(buf), p)) > 0;) pcm.append(buf, n);
        pclose(p);
    }
    double sum = 0;
    const size_t samples = pcm.size() / 2;
    for (size_t i = 0; i < samples; ++i) {
        const auto v = static_cast<int16_t>(static_cast<unsigned char>(pcm[2 * i]) |
                                            (static_cast<unsigned char>(pcm[2 * i + 1]) << 8));
        sum += static_cast<double>(v) * v;
    }
    // Silencio (o casi): no se envía nada.
    if (samples < 16000 * 5 || sum / static_cast<double>(samples) < 100.0 * 100.0) return {};
    heard = true;
    {
        std::ofstream out(wavPath, std::ios::binary | std::ios::trunc);
        const auto le = [&out](uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) out.put(static_cast<char>(v >> (8 * i))); };
        const uint32_t size = static_cast<uint32_t>(samples * 2);
        out << "RIFF"; le(36 + size, 4); out << "WAVEfmt "; le(16, 4); le(1, 2); le(1, 2);
        le(16000, 4); le(32000, 4); le(2, 2); le(16, 2); out << "data"; le(size, 4);
        out.write(pcm.data(), size);
    }
    std::string result;
    const std::string cmd = "timeout 15 songrec audio-file-to-recognized-song '" + wavPath + "' 2>/dev/null";
    if (FILE* p = popen(cmd.c_str(), "r")) {
        char buf[4096];
        for (size_t n; (n = std::fread(buf, 1, sizeof(buf), p)) > 0;) result.append(buf, n);
        pclose(p);
    }
    std::error_code ec;
    fs::remove(wavPath, ec);
    return result;
}
#else
bool HasSongRec() { return false; }
#endif

// Reconocimiento de voz: ni el motor ni el modelo vienen con el programa; se bajan
// si se piden, de las publicaciones oficiales y comprobando su huella.
constexpr const char*   kModelName = "ggml-base-q5_1.bin";
constexpr const char*   kModelHash = "422f1ae452ade6f30a004d7e5c6a43195e4433bc370bf23fac9cc591f01a8898";
constexpr std::uint64_t kModelSize = 59707625;
struct EnginePackage { const char* file; const char* sha256; std::uint64_t size; };
#if defined(_WIN32) && (defined(__aarch64__) || defined(_M_ARM64))
constexpr EnginePackage kEngine { "whisper-bin-win-cpu-arm64.zip",
    "4e522946827dcbc517d3cd7ee8d6cfe760e8143076924ac8513622694aa3ccfd", 4379517 };
#elif defined(_WIN32)
constexpr EnginePackage kEngine { "whisper-bin-x64.zip",
    "ecca07b277d943e9b9f4712856a144b857271a6b333104e511e1988e80db582b", 9168428 };
#elif defined(__aarch64__)
constexpr EnginePackage kEngine { "whisper-bin-ubuntu-arm64.tar.gz",
    "da2e86ac058e1db0281167355428665b82c0d92e4506d186a3894bec55ceefef", 4623550 };
#else
constexpr EnginePackage kEngine { "whisper-bin-ubuntu-x64.tar.gz",
    "a6199027fe5b4239c84171d2bca4c0ff44ec86a515494d5a39b237b212d429bd", 10413708 };
#endif
constexpr const char* kEngineUrl = "https://github.com/ggml-org/whisper.cpp/releases/download/b5907/";

fs::path ModelsDir() { return Utf8ToFsPath(ProyecThor::GetAssetsPath()) / "models"; }
std::string EngineDir() { return PathToUtf8(ModelsDir() / "whisper"); }
std::string VoiceModelPath() {
    std::error_code ec;
    for (const char* name : { kModelName, "ggml-small-q5_1.bin" })
        if (fs::exists(ModelsDir() / name, ec)) return PathToUtf8(ModelsDir() / name);
    return {};
}
fs::path MemoryPath(const std::string& key) { return MetaDir() / "auto" / pc::SongMemoryFile(key); }
} // namespace

bool SlintApp::LoadAutoMemory(const std::string& key) {
    m_AutoMemKey = key;
    std::ifstream f(MemoryPath(key), std::ios::binary);
    const std::string data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return pc::ParseSongMemory(data, key, m_AutoMem);
}

void SlintApp::SaveAutoMemory() const {
    if (m_AutoMemKey.empty()) return;
    std::error_code ec;
    fs::create_directories(MetaDir() / "auto", ec);
    std::ofstream out(MemoryPath(m_AutoMemKey), std::ios::binary | std::ios::trunc);
    out << pc::SerializeSongMemory(m_AutoMemKey, m_AutoMem);
}

// Lo escrito en modo Texto, sin mayúsculas ni espacios de más.
std::string SlintApp::TextMemoryKey() const {
    std::string typed = std::string(m_Main->get_auto_songs_query()), out = "t\n";
    for (unsigned char c : typed) {
        if (c == ' ' || c == '\t') { if (out.back() != ' ' && out.back() != '\n') out += ' '; }
        else out += static_cast<char>(c < 128 ? std::tolower(c) : c);
    }
    while (out.back() == ' ') out.pop_back();
    return out;
}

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
bool SlintApp::LocalOnly() const {
    return m_Main->get_auto_songs_by_text() && m_Main->get_auto_songs_local_only();
}

// Mis canciones con título parecido a lo escrito (todas si no hay nada escrito).
void SlintApp::ShowLocalSongs() {
    ++m_AutoGen;
    m_AutoTempo = false;
    m_AutoChoices.clear();
    m_AutoLocalChoices.clear();
    m_Main->set_auto_songs_can_tempo(false);
    SetAutoBlocks({});
    if (!m_AutoShown.empty()) ShowAutoText("");

    const auto lower = [](std::string s) {
        for (char& c : s) if (static_cast<unsigned char>(c) < 128) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    const std::string typed = std::string(m_Main->get_auto_songs_query());
    const bool all = typed.find_first_not_of(" \t") == std::string::npos;
    struct Found { double score; std::string title, path; bool timed; };
    std::vector<Found> found;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(Utf8ToFsPath(ProyecThor::SongsPath()), ec)) {
        if (!entry.is_regular_file(ec)) continue;
        const std::string path = PathToUtf8(entry.path());
        std::string name = PathToUtf8(entry.path().filename());
        for (char& c : name) if (c == ':') c = '_';
        std::ifstream mf(MetaDir() / Utf8ToFsPath(name + ".json"));
        const auto meta = nlohmann::json::parse(mf, nullptr, false);
        const std::string title = meta.is_object() && meta.contains("title") && meta["title"].is_string()
            ? meta["title"].get<std::string>() : PathToUtf8(entry.path().stem());
        const double score = all ? 0.0 : pc::TitleScore(typed, title) + (lower(title).find(lower(typed)) != std::string::npos ? 1.0 : 0.0);
        if (!all && score < 0.5) continue;
        found.push_back({ score, title, path, meta.is_object() && (meta.contains("lrc") || meta.contains("cues")) });
    }
    std::sort(found.begin(), found.end(), [](const Found& a, const Found& b) {
        return a.score != b.score ? a.score > b.score : a.title < b.title;
    });
    if (found.size() > 60) found.resize(60);
    auto model = std::make_shared<slint::VectorModel<slint::SharedString>>();
    for (const auto& s : found) {
        m_AutoLocalChoices.push_back(s.path);
        model->push_back(slint::SharedString(s.title + "  ·  " + (s.timed ? UiText("con tiempos", "timed") : UiText("sin tiempos", "no timings"))));
    }
    m_Main->set_auto_songs_choices(model);
    m_Main->set_auto_songs_status_code(found.empty() ? 24 : 23);
    m_Main->set_auto_songs_not_found(found.empty());
}

void SlintApp::PickLocalSong(const std::string& path) {
    std::ifstream body(Utf8ToFsPath(path), std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(body)), std::istreambuf_iterator<char>());
    m_AutoLocalSlides = pc::SplitSongBlocks(text);
    m_AutoLocalPath = path;
    m_AutoLocalChoices.clear();
    SetChoiceLabels({});
    std::string name = PathToUtf8(Utf8ToFsPath(path).filename());
    for (char& c : name) if (c == ':') c = '_';
    std::ifstream mf(MetaDir() / Utf8ToFsPath(name + ".json"));
    const auto meta = nlohmann::json::parse(mf, nullptr, false);
    const std::string title = meta.is_object() && meta.contains("title") && meta["title"].is_string()
        ? meta["title"].get<std::string>() : PathToUtf8(Utf8ToFsPath(path).stem());
    m_AutoLabel = title;
    m_Main->set_auto_songs_title(slint::SharedString(title));
    if (LoadAutoMemory("t\nlocal\n" + title)) m_Main->set_auto_songs_lead(m_AutoMem.delay);
    else m_AutoMem.delay = m_Main->get_auto_songs_lead();
    m_Main->set_auto_songs_can_tempo(true);

    std::vector<pc::LyricBlock> blocks;
    if (meta.is_object() && meta.contains("lrc") && meta["lrc"].is_string())
        blocks = pc::BlocksFromSlides(pc::ParseLrc(meta["lrc"].get<std::string>()), m_AutoLocalSlides);
    if (blocks.empty() && meta.is_object() && meta.contains("cues") && meta["cues"].is_array())
        for (const auto& c : meta["cues"])   // tiempos grabados por mí
            if (c.is_object() && c.contains("ms") && c["ms"].is_number_integer() && c.contains("text") && c["text"].is_string())
                blocks.push_back({ c["ms"].get<int64_t>(), c["text"].get<std::string>() });
    if (blocks.empty()) {
        m_Main->set_auto_songs_status_code(25);
        return;
    }
    m_AutoOwnClock = true;
    m_AutoClockStart = NowMs();
    SetAutoBlocks(std::move(blocks));
    m_Main->set_auto_songs_status_code(7);
}

bool SlintApp::TempoFits(const pc::LyricsHit& hit) const {
    return !pc::BlocksFromSlides(pc::ParseLrc(hit.synced), m_AutoLocalSlides).empty();
}

// Letras con tiempos de título parecido; de ellas solo se usan los tiempos.
void SlintApp::SearchTempo() {
    if (!m_AutoOn || m_AutoLocalPath.empty()) return;
    m_AutoTempo = true;
    m_AutoLength = 0;
    m_AutoChoices.clear();
    m_AutoLocalChoices.clear();
    SetChoiceLabels({});
    SetAutoBlocks({});
    if (!m_AutoShown.empty()) ShowAutoText("");
    m_Main->set_auto_songs_status_code(9);
    auto queries = pc::LyricsQueries("", m_AutoLabel);
    if (queries.empty()) queries = { m_AutoLabel };
    CollectChoices(std::move(queries), 0, ++m_AutoGen);
}

void SlintApp::ApplyTempo(const pc::LyricsHit& hit) {
    auto blocks = pc::BlocksFromSlides(pc::ParseLrc(hit.synced), m_AutoLocalSlides);
    if (blocks.empty()) {          // la lista sigue a la vista para probar otra
        m_Main->set_auto_songs_status_code(26);
        return;
    }
    std::string name = PathToUtf8(Utf8ToFsPath(m_AutoLocalPath).filename());
    for (char& c : name) if (c == ':') c = '_';
    const fs::path file = MetaDir() / Utf8ToFsPath(name + ".json");
    nlohmann::json meta;
    {
        std::ifstream in(file);
        meta = nlohmann::json::parse(in, nullptr, false);
    }
    if (!meta.is_object()) meta = nlohmann::json::object();
    meta["lrc"] = hit.synced;
    meta["lrcDuration"] = hit.durationSec;
    std::error_code ec;
    fs::create_directories(MetaDir(), ec);
    std::ofstream(file, std::ios::binary | std::ios::trunc) << meta.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
    m_AutoTempo = false;
    ++m_AutoGen;
    m_AutoChoices.clear();
    SetChoiceLabels({});
    m_AutoOwnClock = true;
    m_AutoClockStart = NowMs();
    SetAutoBlocks(std::move(blocks));
    m_Main->set_auto_songs_status_code(27);
}

// El reloj sigue al reproductor / reconocimiento (no empieza a contar aquí).
bool SlintApp::UseLocalForDetection(const std::string& label) {
    if (!FindLocalSong(label)) return false;
    ++m_AutoGen;
    if (m_ListenMode == ListenMode::Auto) StopListening();
    if (!m_AutoShown.empty()) ShowAutoText("");
    PickLocalSong(std::string(m_AutoLocalPath));
    m_AutoOwnClock = false;
    if (m_AutoBlocks.empty()) {          // tengo la letra pero no los tiempos
        m_Main->set_auto_songs_status_code(9);
        auto queries = pc::LyricsQueries("", m_AutoLabel);
        if (queries.empty()) queries = { m_AutoLabel };
        FetchLocalTempo(std::move(queries), 0, m_AutoGen);
    }
    return true;
}

// La primera letra cuyos tiempos cuadren con la mía; si ninguna, la de internet.
void SlintApp::FetchLocalTempo(std::vector<std::string> queries, size_t next, uint64_t gen) {
    if (next >= queries.size()) {
        const std::string label = m_AutoTrack.artist.empty() ? m_AutoTrack.title
                                                             : m_AutoTrack.artist + " — " + m_AutoTrack.title;
        m_AutoLocalSlides.clear();
        m_AutoLocalPath.clear();
        SearchAutoLyrics(pc::LyricsQueries(m_AutoTrack.artist, m_AutoTrack.title), 0, gen, label,
                         m_AutoTrack.lengthMs / 1000.0);
        return;
    }
    const std::string query = queries[next];
    FetchLyrics(query, [this, queries = std::move(queries), next, gen](bool, std::vector<pc::LyricsHit> hits) {
        if (gen != m_AutoGen || !m_AutoOn) return;
        for (const auto& h : hits)
            if (!h.synced.empty() && TempoFits(h)) {
                ApplyTempo(h);
                m_AutoOwnClock = false;
                return;
            }
        FetchLocalTempo(queries, next + 1, gen);
    });
}

// Siempre en internet (lo escribió el operador); se elige de la lista.
void SlintApp::ManualAutoSearch() {
    const std::string typed = std::string(m_Main->get_auto_songs_manual_query());
    if (typed.find_first_not_of(" \t") == std::string::npos) return;
    if (!m_AutoOn) StartAutoSongs();
    if (m_ListenMode == ListenMode::Auto) StopListening();
    m_AutoTempo = false;
    m_AutoLocalChoices.clear();
    m_AutoChoices.clear();
    SetChoiceLabels({});
    SetAutoBlocks({});
    m_AutoLocalSlides.clear();
    m_AutoLocalPath.clear();
    if (m_Main->get_auto_songs_local()) FindLocalSong(typed);   // mi letra, si la tengo
    m_AutoLabel = typed;
    m_AutoLength = m_AutoTrack.playing ? m_AutoTrack.lengthMs / 1000.0 : 0;
    m_Main->set_auto_songs_title(slint::SharedString(typed));
    m_Main->set_auto_songs_status_code(9);
    auto queries = pc::LyricsQueries("", typed);
    if (queries.empty()) queries = { typed };
    CollectChoices(std::move(queries), 0, ++m_AutoGen);
}

// 0 lista, 1 falta descargar, 2 descargando, 3 no se puede escuchar aquí, 4 falló
void SlintApp::UpdateVoiceState() {
    const bool capture = ProyecThor::Core::VoiceListener::CaptureAvailable();
    const bool ready = !VoiceModelPath().empty() && !ProyecThor::Core::VoiceListener::FindEngine(EngineDir()).empty();
    m_Main->set_auto_songs_voice_state(!capture ? 3 : m_VoiceDownloading ? 2 : ready ? 0 : 1);
}

void SlintApp::DownloadVoiceModel() {
    if (m_VoiceDownloading) return;
    m_VoiceDownloading = true;
    m_Main->set_auto_songs_voice_progress(0);
    UpdateVoiceState();
    const bool needEngine = ProyecThor::Core::VoiceListener::FindEngine(EngineDir()).empty();
    const bool needModel = VoiceModelPath().empty();
    const std::string dir = PathToUtf8(ModelsDir()), engineDir = EngineDir();
    auto alive = m_AppAliveFlag;
    std::thread([this, alive, dir, engineDir, needEngine, needModel]() {
        const double total = static_cast<double>((needEngine ? kEngine.size : 0) + (needModel ? kModelSize : 0));
        double done = 0;
        int shown = 0;
        const auto progress = [&](std::uint64_t size) {
            return [&, size](float part) {
                const int percent = static_cast<int>(100 * (done + part * static_cast<double>(size)) / total);
                if (percent != shown) {
                    shown = percent;
                    slint::invoke_from_event_loop([this, alive, percent]() {
                        if (*alive) m_Main->set_auto_songs_voice_progress(percent);
                    });
                }
                return alive->load();
            };
        };
        bool ok = true;
        if (needEngine) {
            const std::string archive = dir + "/" + kEngine.file;
            ok = ProyecThor::Update::FetchFile(std::string(kEngineUrl) + kEngine.file, kEngine.sha256,
                                               kEngine.size, archive, progress(kEngine.size))
              && ProyecThor::Update::ExtractArchive(archive, engineDir);
            std::error_code ec;
            fs::remove(Utf8ToFsPath(archive), ec);
            done += static_cast<double>(kEngine.size);
        }
        if (ok && needModel)
            ok = ProyecThor::Update::FetchFile(
                std::string("https://huggingface.co/ggerganov/whisper.cpp/resolve/main/") + kModelName,
                kModelHash, kModelSize, dir + "/" + kModelName, progress(kModelSize));
        slint::invoke_from_event_loop([this, alive, ok]() {
            if (!*alive) return;
            m_VoiceDownloading = false;
            UpdateVoiceState();
            if (!ok) m_Main->set_auto_songs_voice_state(4);
            else if (m_AutoOn && DetectAuto()) StartVoice();
        });
    }).detach();
}

void SlintApp::StartVoice() {
    StopVoice();
    const std::string model = VoiceModelPath();
    const std::string engine = ProyecThor::Core::VoiceListener::FindEngine(EngineDir());
    if (model.empty() || engine.empty()) return;
    std::vector<pc::MatchSong> songs;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(Utf8ToFsPath(ProyecThor::SongsPath()), ec)) {
        if (!entry.is_regular_file(ec)) continue;
        std::ifstream body(entry.path(), std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(body)), std::istreambuf_iterator<char>());
        auto blocks = pc::SplitSongBlocks(text);
        if (!blocks.empty()) songs.push_back({ PathToUtf8(entry.path().stem()), std::move(blocks) });
    }
    if (songs.empty()) return;
    m_Matcher.SetSongs(std::move(songs));
    const uint64_t run = m_VoiceRun;
    auto alive = m_AppAliveFlag;
    const char* language = m_Main->get_auto_songs_language() == 2 ? "en" : "es";
    m_Voice.Start(engine, ProyecThor::Core::LiveListener::CaptureDevice(false), model, language,
                  [this, alive, run](std::string text, long long) {
        slint::invoke_from_event_loop([this, alive, run, text = std::move(text)]() {
            if (*alive && run == m_VoiceRun && m_AutoOn) OnVoice(text);
        });
    });
}

void SlintApp::StopVoice() {
    ++m_VoiceRun;
    m_Voice.Stop();
    m_VoiceSong = m_VoiceCandidate = m_VoicePos = -1;
}

void SlintApp::OnVoice(const std::string& heard) {
    const auto hit = m_Matcher.Find(heard, m_VoiceSong, m_VoicePos);
    AutoLog("voz: " + heard);
    if (hit.song >= 0)
        AutoLog("voz→ " + m_Matcher.Song(hit.song).name + " estrofa=" + std::to_string(hit.block) + " palabras="
                + std::to_string(hit.words) + " conf=" + std::to_string(hit.confidence) + " ventaja=" + std::to_string(hit.margin));
    const bool same = hit.song == m_VoiceSong && hit.song >= 0;
    // La canción que ya suena se sigue con menos exigencia.
    if (!(same ? hit.words >= 3 && hit.confidence >= 0.2 : hit.Sure())) return;
    if (!same) {
        const bool clear = hit.words >= 7 && hit.confidence >= 0.6 && hit.margin >= 0.2;
        if (!clear && m_VoiceCandidate != hit.song) { m_VoiceCandidate = hit.song; return; }
        const auto& song = m_Matcher.Song(hit.song);
        ++m_AutoGen;
        if (m_ListenMode == ListenMode::Auto) StopListening();
        m_AutoTempo = false;
        m_AutoChoices.clear();
        m_AutoLocalChoices.clear();
        SetChoiceLabels({});
        m_AutoMemKey.clear();
        m_AutoLocalSlides.clear();
        m_AutoLocalPath.clear();
        std::vector<pc::LyricBlock> blocks;
        for (size_t i = 0; i < song.blocks.size(); ++i) blocks.push_back({ static_cast<int64_t>(i), song.blocks[i] });
        m_VoiceSong = hit.song;
        SetAutoBlocks(std::move(blocks));
        m_Main->set_auto_songs_can_tempo(false);
        m_Main->set_auto_songs_title(slint::SharedString(song.name));
        m_Main->set_auto_songs_status_code(28);
    }
    m_VoiceCandidate = -1;
    m_VoicePos = hit.position;
    // Entender lleva un par de segundos: al final de una estrofa se pasa a la siguiente.
    m_VoiceBlock = hit.block;
    if (hit.wordsLeft <= 2 && hit.block + 1 < static_cast<int>(m_AutoBlocks.size())) ++m_VoiceBlock;
}

void SlintApp::BindAutoSongs() {
    m_Main->on_auto_songs_manual_search([this]() { ManualAutoSearch(); });
    m_Main->on_auto_songs_local_only_changed([this]() {
        SavePersistedState();
        if (m_AutoOn) { StopAutoSongs(true); StartAutoSongs(); }
    });
    m_Main->on_auto_songs_search_tempo([this]() { SearchTempo(); });
    m_Main->set_recognize_available(HasSongRec());
    m_Main->set_detect_available(HasSongRec() || ProyecThor::Core::VoiceListener::CaptureAvailable());
    UpdateVoiceState();
    m_Main->on_auto_songs_download_voice([this]() { DownloadVoiceModel(); });
    m_Main->on_auto_songs_recognize_changed([this]() {
        SavePersistedState();
        if (m_AutoOn) { StopAutoSongs(true); StartAutoSongs(); }
    });
    m_Main->on_toggle_auto_songs([this]() {
        if (m_AutoOn) StopAutoSongs(true);
        else StartAutoSongs();
    });
    m_Main->on_auto_songs_options_changed([this]() {
        SavePersistedState();
        FillAutoLines();                                   // por si cambió la limpieza
        if (!m_AutoShown.empty()) ShowAutoText(std::string(m_AutoShown));
        const int mode = (m_Main->get_auto_songs_local() ? 1 : 0) + (m_Main->get_auto_songs_choose() ? 2 : 0) + 4 * m_Main->get_auto_songs_language();
        // Solo estas opciones obligan a buscar de nuevo.
        if (mode != m_AutoSearchMode) {
            m_AutoTrackKey = "\n";
            m_RecognizeAt = 0;
        }
        m_AutoSearchMode = mode;
    });
    m_Main->on_auto_songs_pick([this](int i) {
        StopVoice();   // lo elegido a mano manda
        if (i >= 0 && i < static_cast<int>(m_AutoLocalChoices.size())) {
            PickLocalSong(std::string(m_AutoLocalChoices[static_cast<size_t>(i)]));
            return;
        }
        if (m_AutoTempo) {
            if (i >= 0 && i < static_cast<int>(m_AutoChoices.size())) ApplyTempo(pc::LyricsHit(m_AutoChoices[i]));
            return;
        }
        if (i < 0 || i >= static_cast<int>(m_AutoChoices.size())) return;
        const pc::LyricsHit hit = m_AutoChoices[i];
        m_AutoMem = { m_Main->get_auto_songs_lead(), true, hit };
        SaveAutoMemory();
        ++m_AutoGen;
        m_AutoChoices.clear();
        SetChoiceLabels({});
        ApplyLyricsChoice(hit);
    });
    m_Main->on_auto_songs_search([this]() {
        if (!m_AutoOn) StartAutoSongs();
        if (LocalOnly()) { ShowLocalSongs(); return; }
        SetAutoBlocks({});
        // Si esta canción ya se buscó antes, sale directa (y sin internet).
        const std::string typed = std::string(m_Main->get_auto_songs_query());
        if (m_Main->get_auto_songs_by_text() && typed.find_first_not_of(" \t") != std::string::npos
            && LoadAutoMemory(TextMemoryKey()) && !m_AutoMem.hit.synced.empty()) {
            ++m_AutoGen;
            m_AutoChoices.clear();
            SetChoiceLabels({});
            if (!m_AutoShown.empty()) ShowAutoText("");
            m_AutoLocalSlides.clear();
            m_AutoLocalPath.clear();
            if (m_Main->get_auto_songs_local()) FindLocalSong(typed);
            m_Main->set_auto_songs_lead(m_AutoMem.delay);
            m_Main->set_auto_songs_title(slint::SharedString(typed));
            ApplyLyricsChoice(m_AutoMem.hit);
            return;
        }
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
        if (m_AutoOn && m_VoiceSong >= 0 && i >= 0 && i < static_cast<int>(m_AutoBlocks.size())) {
            m_VoiceBlock = i;
            m_VoicePos = -1;
            return;
        }
        if (!m_AutoOn || !m_Main->get_auto_songs_by_text() || i < 0 || i >= static_cast<int>(m_AutoBlocks.size())) return;
        SeekAutoClock(m_AutoBlocks[i].timeMs - m_Main->get_auto_songs_lead() * 100);
    });
    m_Main->on_auto_songs_show_choices([this]() {
        if (!m_AutoOn) { m_Main->set_auto_songs_status_code(19); return; }
        if (LocalOnly()) { ShowLocalSongs(); return; }
        m_AutoMem.hit = {};
        m_AutoMem.chosen = false;
        SaveAutoMemory();
        ShowChoices();
    });
    m_Main->on_listen_source_changed([this]() {
        SavePersistedState();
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
    m_AutoMemKey.clear();
    m_AutoMem = {};
    m_AutoSearchMode = (m_Main->get_auto_songs_local() ? 1 : 0) + (m_Main->get_auto_songs_choose() ? 2 : 0) + 4 * m_Main->get_auto_songs_language();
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
    m_RecognizeAt = 0;
    m_AutoPlayer = {};
    m_PlayerChangedAt = 0;
    m_RecognizeFails = 0;
    UpdateVoiceState();
    if (DetectAuto()) StartVoice();
    if (DetectAuto()) m_Main->set_auto_songs_status_code(21);
    else if (UsesRecognize()) m_Main->set_auto_songs_status_code(21);
    else if (m_Main->get_listen_mic()) StartAutoBySound();
}

bool SlintApp::DetectAuto() const {
    return m_Main->get_auto_songs_detect_auto() && m_Main->get_detect_available()
        && !m_Main->get_listen_mic() && !m_Main->get_auto_songs_by_text();
}

bool SlintApp::UsesRecognize() const {
    if (!m_Main->get_recognize_available()) return false;
    return (m_Main->get_listen_mic() && m_Main->get_auto_songs_recognize()) || DetectAuto();
}

// El reproductor solo avisa de cambios y pausas; la canción la dice el sonido.
void SlintApp::OnPlayerForDetection(const pc::PlayerTrack& player) {
    const bool changed = player.title != m_AutoPlayer.title || player.artist != m_AutoPlayer.artist;
    const bool resumed = player.playing && !m_AutoPlayer.playing;
    const bool paused  = !player.playing && m_AutoPlayer.playing;
    m_AutoPlayer = player;
    const int64_t now = NowMs();
    if (changed) {
        m_PlayerChangedAt = now;
        m_RecognizeAt = 0;
        m_RecognizeFails = 0;
        m_AutoTrackKey = "\n";
        ++m_AutoGen;
        m_VoiceSong = m_VoiceCandidate = m_VoicePos = -1;   // otro video
        if (m_ListenMode == ListenMode::Auto) StopListening();
        SetAutoBlocks({});
        if (!m_AutoShown.empty()) ShowAutoText("");
        m_Main->set_auto_songs_title(slint::SharedString(player.title));
        m_Main->set_auto_songs_status_code(21);
        if (!player.title.empty()) {
            m_AutoTrack = player;
            m_AutoTrackAt = now;
            m_AutoTrackKey = player.artist + "\n" + player.title;
            UseLocalForDetection(player.artist.empty() ? player.title : player.artist + " — " + player.title);
        }
        return;
    }
    if (paused && m_AutoTrack.playing) {          // el reloj se queda donde iba
        m_AutoTrack.positionMs += now - m_AutoTrackAt;
        m_AutoTrack.playing = false;
    } else if (resumed && !m_AutoTrack.title.empty()) {
        m_AutoTrackAt = now;
        m_AutoTrack.playing = true;
        m_RecognizeAt = 0;                        // puede haber saltado: comprobar
    }
}

void SlintApp::RecognizeTick(int64_t nowMs) {
#if defined(__linux__)
    if (!UsesRecognize() || m_Recognizing || nowMs < m_RecognizeAt) return;
    // Con el reproductor en pausa no hay nada que reconocer.
    if (DetectAuto() && !m_AutoPlayer.playing) return;
    const bool microphone = m_Main->get_listen_mic();
    // El primer intento es corto para salir rápido; si falla, se escucha más.
    const int seconds = m_AutoBlocks.empty() && m_RecognizeFails == 0 ? 6 : 10;
    m_Recognizing = true;
    // Ya sonando una letra, el micrófono queda para SongRec.
    if (m_ListenMode == ListenMode::Auto && m_AutoBlocks.empty()) StopListening();
    std::error_code ec;
    const std::string wav = PathToUtf8(fs::temp_directory_path(ec) /
        ("proyecthor-reconocer-" + std::to_string(NowMs()) + ".wav"));
    auto alive = m_AppAliveFlag;
    // Suelto a propósito: cerrar la app no debe esperar a la red.
    std::thread([this, alive, wav, nowMs, microphone, seconds]() {
        bool heard = false;
        const std::string out = RecordAndRecognize(microphone, seconds, wav, heard);
        slint::invoke_from_event_loop([this, alive, out, heard, nowMs]() {
            if (*alive) OnRecognized(out, heard, nowMs);
        });
    }).detach();
#else
    (void)nowMs;
#endif
}

void SlintApp::OnRecognized(const std::string& output, bool heard, int64_t startedMs) {
    m_Recognizing = false;
    m_RecognizeAt = NowMs() + 2000;
    if (!m_AutoOn || !UsesRecognize()) return;
    if (DetectAuto() && startedMs < m_PlayerChangedAt) { m_RecognizeAt = 0; return; }   // grabó la anterior
    if (m_VoiceSong >= 0) return;          // ya la sigo por la voz
    pc::RecognizedSong song;
    const bool recognized = pc::ParseSongRec(output, song);
    AutoLog(recognized ? "ritmo: " + song.artist + " — " + song.title + " @" + std::to_string(static_cast<int>(song.offsetSec))
                       : std::string(heard ? "ritmo: sin coincidencia" : "ritmo: silencio"));
    if (!recognized) {
        // Con una letra ya puesta se deja como está.
        if (m_AutoBlocks.empty()) m_Main->set_auto_songs_status_code(heard ? 22 : 21);
        // Sin ritmo: enseguida se busca la letra con el título del reproductor.
        ++m_RecognizeFails;
        if (DetectAuto() && m_RecognizeFails == 1 && m_AutoBlocks.empty() && !m_AutoPlayer.title.empty()) {
            m_AutoTrack = m_AutoPlayer;
            m_AutoTrackAt = NowMs();
            m_AutoTrackKey = m_AutoTrack.artist + "\n" + m_AutoTrack.title;
            AutoSongsTrackChanged(m_AutoTrack);
        } else if (m_RecognizeFails >= 2 && m_AutoBlocks.empty() && (!DetectAuto() || m_AutoPlayer.title.empty())) {
            m_Main->set_auto_songs_not_found(true);   // no queda nada más que probar
        }
        return;
    }
    m_RecognizeAt = NowMs() + 30000;   // más tarde: cambio de canción o desfase
    m_RecognizeFails = 0;
    const std::string key = song.artist + "\n" + song.title;
    // Como si fuera un reproductor: iba por `offset` cuando empezamos a grabar.
    const int64_t position = static_cast<int64_t>(song.offsetSec * 1000);
    if (key == m_AutoTrackKey) {
        const int64_t drift = position - (m_AutoTrack.positionMs + startedMs - m_AutoTrackAt);
        if (std::abs(drift) > 1500) { m_AutoTrack.positionMs = position; m_AutoTrackAt = startedMs; }
        return;
    }
    const std::string label = song.artist.empty() ? song.title : song.artist + " — " + song.title;
    if (DetectAuto() && !m_AutoBlocks.empty() && !m_AutoLocalPath.empty()) {
        const std::string shown = m_AutoLocalPath;
        const auto slides = m_AutoLocalSlides;
        if (FindLocalSong(label) && m_AutoLocalPath == shown) {   // el título ya había acertado
            m_AutoTrack.positionMs = position;
            m_AutoTrackAt = startedMs;
            m_AutoTrack.playing = true;
            m_AutoTrackKey = key;
            return;
        }
        m_AutoLocalPath = shown;
        m_AutoLocalSlides = slides;
    }
    m_AutoTrack = {};
    m_AutoTrack.title      = song.title;
    m_AutoTrack.artist     = song.artist;
    m_AutoTrack.playing    = true;
    m_AutoTrack.positionMs = position;
    m_AutoTrackAt          = startedMs;
    m_AutoTrackKey         = key;
    m_AutoOwnClock         = false;
    if (DetectAuto() && UseLocalForDetection(label)) return;
    AutoSongsTrackChanged(m_AutoTrack);
}

// `clearText`: quita de pantalla la línea que puso el modo (al detenerlo a mano).
void SlintApp::StopAutoSongs(bool clearText) {
    if (!m_AutoOn) return;
    m_AutoOn = false;
    ++m_AutoGen;
    m_AutoTempo = false;
    m_AutoLocalChoices.clear();
    m_AutoChoices.clear();
    SetChoiceLabels({});
    m_Main->set_auto_songs_can_tempo(false);
    m_AutoTimer.stop();
    StopVoice();
    if (m_ListenMode == ListenMode::Auto) StopListening();
    if (clearText && !m_AutoShown.empty()) ShowAutoText("");
    m_AutoShown.clear();
    m_Main->set_auto_songs_on(false);
    SetAutoCountdown({});
    m_Main->set_auto_songs_not_found(false);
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
    if (!m_AutoBlocks.empty()) m_Main->set_auto_songs_not_found(false);
    SetAutoCountdown({});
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
    m_Main->set_auto_songs_not_found(false);
    m_Main->set_auto_songs_manual_query("");
    if (!m_AutoShown.empty()) ShowAutoText("");
    // Cada canción con su delay; las nuevas salen 1 s antes.
    m_AutoMemKey.clear();
    m_AutoMem = {};
    if (!track.title.empty()) LoadAutoMemory("p\n" + m_AutoTrackKey);
    m_Main->set_auto_songs_lead(m_AutoMem.delay);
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
    // La que ya elegí manda; una encontrada sola vale salvo que ahora quiera elegir.
    const int language = m_Main->get_auto_songs_language();
    const bool languageOk = language == 0 || pc::LyricsLanguage(m_AutoMem.hit.synced) == language;
    if (!m_AutoMem.hit.synced.empty() && (m_AutoMem.chosen || (!m_Main->get_auto_songs_choose() && languageOk))) {
        ApplyLyricsChoice(m_AutoMem.hit);
        if (!m_AutoMem.chosen) m_Main->set_auto_songs_status_code(16);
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
        const std::string fits = m_AutoTempo && TempoFits(h) ? UiText("  ·  cuadra con tu letra", "  ·  matches your lyrics") : "";
        model->push_back(slint::SharedString(h.title + " — " + artist + length + fits));
    }
    m_Main->set_auto_songs_choices(model);
}

// Todas las letras con tiempos que salgan de las búsquedas, para que elija el operador.
void SlintApp::ShowChoices() {
    m_AutoTempo = false;
    m_AutoLocalChoices.clear();
    m_Main->set_auto_songs_can_tempo(false);
    const bool byText = m_Main->get_auto_songs_by_text();
    const std::string typed = std::string(m_Main->get_auto_songs_query());
    std::vector<std::string> queries;
    if (byText) {
        if (typed.find_first_not_of(" \t") == std::string::npos) {
            m_Main->set_auto_songs_status_code(2);
            return;
        }
        m_AutoLabel = typed;
        if (LoadAutoMemory(TextMemoryKey())) m_Main->set_auto_songs_lead(m_AutoMem.delay);
        else m_AutoMem.delay = m_Main->get_auto_songs_lead();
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
                         [&](const pc::LyricsHit& a, const pc::LyricsHit& b) {
                             // Buscando tempo, primero las que cuadran con mi letra.
                             if (m_AutoTempo && TempoFits(a) != TempoFits(b)) return TempoFits(a);
                             return score(a) > score(b);
                         });
        SetChoiceLabels(m_AutoChoices);
        m_Main->set_auto_songs_status_code(m_AutoChoices.empty() ? 10
                                                            : 11);
        if (m_AutoChoices.empty()) m_Main->set_auto_songs_not_found(true);
        return;
    }
    const std::string query = queries[next];
    FetchLyrics(query, [this, queries = std::move(queries), next, gen](bool, std::vector<pc::LyricsHit> hits) {
        if (gen != m_AutoGen || !m_AutoOn) return;
        if (!m_AutoTempo) pc::KeepLanguage(hits, m_Main->get_auto_songs_language());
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
    // Sin título de reproductor no hay a quién seguir.
    m_AutoOwnClock = !m_AutoTrack.playing && (m_Main->get_auto_songs_by_text() || m_AutoTrack.title.empty());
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
        m_Main->set_auto_songs_not_found(true);
        return;
    }
    const std::string query = queries[next];
    FetchLyrics(query, [this, queries = std::move(queries), next, gen, label, lengthSec]
                       (bool ok, std::vector<pc::LyricsHit> hits) {
        if (gen != m_AutoGen || !m_AutoOn) return;
        if (!ok) {
            m_Main->set_auto_songs_status_code(15);
            StartAutoBySound();
            m_Main->set_auto_songs_not_found(true);
            return;
        }
        // Con búsquedas cortas salen otras canciones: el título tiene que cuadrar.
        hits.erase(std::remove_if(hits.begin(), hits.end(), [&label](const pc::LyricsHit& h) {
            return !pc::HitMatches(label, h.title, h.artist);
        }), hits.end());
        pc::KeepLanguage(hits, m_Main->get_auto_songs_language());
        const int best = pc::PickSyncedHit(hits, lengthSec);
        if (best < 0) {
            SearchAutoLyrics(queries, next + 1, gen, label, lengthSec);
            return;
        }
        m_AutoMem.hit = hits[best];
        m_AutoMem.chosen = false;
        SaveAutoMemory();
        const auto lines = pc::ParseLrc(hits[best].synced);
        auto mine = pc::BlocksFromSlides(lines, m_AutoLocalSlides);
        const bool own = !mine.empty();
        SetAutoBlocks(own ? std::move(mine) : pc::BuildLyricBlocks(lines));
        m_Main->set_auto_songs_status_code(own ? 12 : 16);
    });
}

void SlintApp::SetAutoCountdown(const std::string& info, const std::string& preview) {
    if (std::string(m_Main->get_auto_songs_next()) != info) m_Main->set_auto_songs_next(slint::SharedString(info));
    if (std::string(m_Main->get_auto_songs_next_text()) != preview)
        m_Main->set_auto_songs_next_text(slint::SharedString(preview));
}

// `posMs` ya lleva el delay; `stopped`: el reloj está parado.
void SlintApp::UpdateAutoCountdown(int index, int64_t posMs, bool stopped) {
    size_t next = static_cast<size_t>(index + 1);
    while (next < m_AutoBlocks.size() && CleanAuto(m_AutoBlocks[next].text).empty()) ++next;
    if (next >= m_AutoBlocks.size()) {
        SetAutoCountdown(UiText("Última estrofa", "Last stanza"));
        return;
    }
    const int64_t secs = std::max<int64_t>(0, (m_AutoBlocks[next].timeMs - posMs + 999) / 1000);
    char clock[16];
    std::snprintf(clock, sizeof(clock), "%d:%02d", static_cast<int>(secs / 60), static_cast<int>(secs % 60));
    std::string info = std::string(index < 0 ? UiText("Primera estrofa en ", "First stanza in ")
                                             : UiText("Siguiente estrofa en ", "Next stanza in ")) + clock;
    if (stopped) info += UiText("  ·  detenido", "  ·  stopped");
    SetAutoCountdown(info, CleanAuto(m_AutoBlocks[next].text));
}

void SlintApp::AutoSongsTick() {
    if (!m_AutoOn) return;
    AutoLog("estado=" + std::to_string(m_Main->get_auto_songs_status_code()) + " titulo=" +
            std::string(m_Main->get_auto_songs_title()) + " bloques=" + std::to_string(m_AutoBlocks.size()) +
            " linea=" + std::to_string(m_Main->get_auto_songs_index()) + " mostrado=" + std::string(m_AutoShown));
    const int64_t now = NowMs();
    const bool mic = m_Main->get_listen_mic();
    RecognizeTick(now);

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
                if (DetectAuto()) {
                    OnPlayerForDetection(pc::PickPlayerTrack(out));
                    return;
                }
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
    if (!m_AutoMemKey.empty() && lead != m_AutoMem.delay) {
        m_AutoMem.delay = lead;
        SaveAutoMemory();
    }
    const int64_t leadMs = lead * 100;

    int index = -1;
    if (m_VoiceSong >= 0 && !m_AutoBlocks.empty()) {
        index = std::min(m_VoiceBlock, static_cast<int>(m_AutoBlocks.size()) - 1);
        SetAutoCountdown({});
    } else if (m_ListenMode == ListenMode::Auto) {
        const auto state = m_Listener.State();
        if (state.song < 0 || state.song >= static_cast<int>(m_AutoSound.size())) {
            SetAutoCountdown({});
            return;
        }
        if (state.song != m_AutoSoundSong || m_AutoBlocks.empty()) {
            m_AutoSoundSong = state.song;
            SetAutoBlocks(m_AutoSound[state.song].blocks);
            m_Main->set_auto_songs_title(slint::SharedString(m_AutoSound[state.song].title));
            m_Main->set_auto_songs_status_code(18);
        }
        const int64_t pos = static_cast<int64_t>(state.posSec * 1000) + leadMs;
        for (int i = 0; i < static_cast<int>(m_AutoBlocks.size()) && m_AutoBlocks[i].timeMs <= pos; ++i) index = i;
        UpdateAutoCountdown(index, pos, false);
    } else {
        if (m_AutoBlocks.empty()) {
            SetAutoCountdown({});
            return;
        }
        const bool stopped = m_AutoPaused || (!m_AutoOwnClock && !m_AutoTrack.playing);
        const int64_t pos = AutoClockPos() + leadMs;
        for (int i = 0; i < static_cast<int>(m_AutoBlocks.size()) && m_AutoBlocks[i].timeMs <= pos; ++i) index = i;
        UpdateAutoCountdown(index, pos, stopped);
        if (!m_AutoOwnClock && !m_AutoPaused && !m_AutoTrack.playing) return;
    }
    const std::string text = index < 0 ? std::string() : m_AutoBlocks[index].text;
    m_Main->set_auto_songs_index(index);
    if (text != m_AutoShown) ShowAutoText(text);
}

} // namespace ProyecThor::SlintUI
