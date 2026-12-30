#include "AudioFollow.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace proyecthor {
namespace core {

namespace {
constexpr size_t kLiveMax   = 120;   // 12 s de contexto
constexpr size_t kLiveMin   = 60;    // hacen falta 6 s para opinar
constexpr double kLock      = 0.55;  // parecido mínimo para engancharse
constexpr double kKeep      = 0.40;  // y para seguir enganchado
constexpr double kMargin    = 0.04;  // ventaja sobre el segundo mejor sitio
constexpr double kPi        = 3.14159265358979323846;

void Fft(std::vector<float>& re, std::vector<float>& im) {
    const size_t n = re.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j |= bit;
        if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2.0 * kPi / static_cast<double>(len);
        const float wr = static_cast<float>(std::cos(ang)), wi = static_cast<float>(std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            float cr = 1.0f, ci = 0.0f;
            for (size_t k = 0; k < len / 2; ++k) {
                const size_t a = i + k, b = a + len / 2;
                const float tr = re[b] * cr - im[b] * ci, ti = re[b] * ci + im[b] * cr;
                re[b] = re[a] - tr; im[b] = im[a] - ti;
                re[a] += tr;        im[a] += ti;
                const float next = cr * wr - ci * wi;
                ci = cr * wi + ci * wr;
                cr = next;
            }
        }
    }
}

Chroma Analyze12(const int16_t* samples) {
    Chroma c{};
    double energy = 0;
    std::vector<float> re(kFollowWindow), im(kFollowWindow, 0.0f);
    for (int i = 0; i < kFollowWindow; ++i) {
        const float s = static_cast<float>(samples[i]) / 32768.0f;
        energy += s * s;
        re[i] = s * static_cast<float>(0.5 - 0.5 * std::cos(2.0 * kPi * i / (kFollowWindow - 1)));
    }
    if (std::sqrt(energy / kFollowWindow) < 0.003) return c;
    Fft(re, im);
    const double binHz = static_cast<double>(kFollowRate) / kFollowWindow;
    for (int k = static_cast<int>(65.0 / binHz); k * binHz < 2100.0; ++k) {
        const double hz = k * binHz;
        if (hz < 65.0) continue;
        const int note = static_cast<int>(std::lround(12.0 * std::log2(hz / 440.0))) + 69;
        c[static_cast<size_t>(note % 12)] += std::log1p(std::sqrt(re[k] * re[k] + im[k] * im[k]));
    }
    float mean = 0;
    for (float v : c) mean += v / 12.0f;
    float norm = 0;
    for (float& v : c) { v -= mean; norm += v * v; }
    norm = std::sqrt(norm);
    if (norm < 1e-6f) return Chroma{};
    for (float& v : c) v /= norm;
    return c;
}

bool Silent(const Chroma& c) {
    for (float v : c) if (v != 0.0f) return false;
    return true;
}
// Lo oído, `shift` semitonos arriba, contra la referencia.
double Dot(const Chroma& live, const Chroma& ref, int shift) {
    double sum = 0;
    for (int k = 0; k < 12; ++k) sum += live[static_cast<size_t>((k + shift) % 12)] * ref[static_cast<size_t>(k)];
    return sum;
}
} // namespace

void ChromaExtractor::Push(const int16_t* samples, size_t count, std::vector<Chroma>& out) {
    m_Buffer.insert(m_Buffer.end(), samples, samples + count);
    size_t at = 0;
    for (; at + kFollowWindow <= m_Buffer.size(); at += kFollowHop) out.push_back(Analyze12(m_Buffer.data() + at));
    m_Buffer.erase(m_Buffer.begin(), m_Buffer.begin() + static_cast<std::ptrdiff_t>(at));
}

void AudioFollower::SetSongs(std::vector<FollowSong> songs) {
    m_Songs = std::move(songs);
    m_Live.clear();
    m_State = {};
    m_CandSong = -1;
    m_SinceAnalyze = m_Misses = m_Elsewhere = 0;
}

// Mejor final de ventana en [from, to) de una canción (o de todas), probando
// también que suene un poco más lento o más rápido que la referencia.
AudioFollower::Hit AudioFollower::Search(int onlySong, size_t from, size_t to,
                                         const std::vector<int>& shifts) const {
    static constexpr double kScales[] = { 0.94, 1.0, 1.06 };
    struct Point { int song; size_t end; double score; };
    std::vector<Point> points;
    const size_t n = m_Live.size();
    size_t voiced = 0;
    for (const auto& c : m_Live) if (!Silent(c)) ++voiced;
    Hit hit;
    if (voiced < n / 2) return hit;
    for (int s = 0; s < static_cast<int>(m_Songs.size()); ++s) {
        if (onlySong >= 0 && s != onlySong) continue;
        const auto& ref = m_Songs[s].frames;
        for (size_t end = std::max(from, kLiveMin / 2); end < std::min(to, ref.size()); ++end) {
            double best = 0;
            int bestShift = 0;
            for (int shift : shifts) for (double scale : kScales) {
                double sum = 0;
                size_t used = 0;
                for (size_t i = 0; i < n; ++i) {   // i = 0 es lo más reciente
                    const size_t back = static_cast<size_t>(i * scale + 0.5);
                    if (back > end) break;
                    const Chroma& a = m_Live[n - 1 - i];
                    if (Silent(a)) continue;
                    sum += Dot(a, ref[end - back], shift);
                    ++used;
                }
                if (used >= kLiveMin / 2 && sum / static_cast<double>(used) > best) {
                    best = sum / static_cast<double>(used);
                    bestShift = shift;
                }
            }
            points.push_back({ s, end, best });
            if (best > hit.score) hit = { s, end, best, 0, bestShift };
        }
    }
    const size_t near = static_cast<size_t>(3 * kFollowFps);
    for (const auto& p : points) {
        const size_t dist = p.end > hit.end ? p.end - hit.end : hit.end - p.end;
        if (p.song != hit.song || dist > near) hit.rival = std::max(hit.rival, p.score);
    }
    return hit;
}

// Pasada rápida (menos puntos) por los 12 tonos: probar todos a fondo sería caro.
// La banda puede tocar la canción subida o bajada respecto de la grabación.
std::vector<int> AudioFollower::LikelyShifts() const {
    double best[12] = {};
    const size_t n = m_Live.size();
    for (const auto& song : m_Songs) {
        const auto& ref = song.frames;
        for (size_t end = kLiveMin / 2; end < ref.size(); end += 3) {
            for (int shift = 0; shift < 12; ++shift) {
                double sum = 0;
                size_t used = 0;
                for (size_t i = 0; i < n && i <= end; i += 2) {
                    const Chroma& a = m_Live[n - 1 - i];
                    if (Silent(a)) continue;
                    sum += Dot(a, ref[end - i], shift);
                    ++used;
                }
                if (used >= kLiveMin / 4) best[shift] = std::max(best[shift], sum / static_cast<double>(used));
            }
        }
    }
    std::vector<int> order = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
    std::stable_sort(order.begin(), order.end(), [&best](int a, int b) { return best[a] > best[b]; });
    order.resize(2);
    return order;
}

void AudioFollower::Analyze() {
    if (m_Live.size() < kLiveMin || m_Songs.empty()) return;
    if (m_State.song >= 0) {
        // Ya enganchado: se busca cerca de donde debería ir (un estribillo igual más
        // allá no le hace saltar).
        const size_t here = static_cast<size_t>(std::max(0.0, m_State.posSec) * kFollowFps);
        const size_t span = static_cast<size_t>(4 * kFollowFps);
        const Hit near = Search(m_State.song, here > span ? here - span : 0, here + span, { m_State.shift });
        m_State.score = near.score;
        if (near.score >= kKeep) {
            m_Misses = 0;
            m_State.posSec += (near.end / kFollowFps - m_State.posSec) * 0.6;
        } else {
            ++m_Misses;
        }
        // Cada tanto, comprobar que no haya cambiado de canción o saltado de parte.
        if (++m_Elsewhere >= 3 || m_Misses > 0) {
            m_Elsewhere = 0;
            const Hit all = Search(-1, 0, SIZE_MAX, { m_State.shift });
            if (all.song >= 0 && all.score >= kLock && all.score > near.score + 0.12 && all.score - all.rival >= kMargin) {
                m_State.song = all.song;
                m_State.posSec = all.end / kFollowFps;
                m_Misses = 0;
            }
        }
        if (m_Misses >= 8) { m_State = {}; m_CandSong = -1; }
        return;
    }
    const Hit hit = Search(-1, 0, SIZE_MAX, LikelyShifts());
    m_State.score = hit.score;
    if (hit.song < 0 || hit.score < kLock || hit.score - hit.rival < kMargin) { m_CandSong = -1; return; }
    const double pos = hit.end / kFollowFps;
    // Dos análisis seguidos deben coincidir y avanzar como el reloj.
    if (hit.song == m_CandSong && hit.shift == m_CandShift && std::abs(pos - m_CandPos - 1.0) < 1.0) {
        m_State.song = hit.song;
        m_State.posSec = pos;
        m_State.shift = hit.shift;
        m_Misses = m_Elsewhere = 0;
    }
    m_CandSong = hit.song;
    m_CandPos  = pos;
    m_CandShift = hit.shift;
}

const FollowState& AudioFollower::Feed(const std::vector<Chroma>& frames) {
    for (const auto& f : frames) {
        m_Live.push_back(f);
        if (m_Live.size() > kLiveMax) m_Live.erase(m_Live.begin());
        if (m_State.song >= 0) m_State.posSec += 1.0 / kFollowFps;
        if (++m_SinceAnalyze >= static_cast<int>(kFollowFps)) {
            m_SinceAnalyze = 0;
            Analyze();
        }
    }
    return m_State;
}

std::string PickActiveMonitor(const std::string& sinkInputs, const std::string& sinksShort) {
    for (size_t at = sinkInputs.find("Sink Input #"); at != std::string::npos;) {
        const size_t next = sinkInputs.find("Sink Input #", at + 1);
        const std::string block = sinkInputs.substr(at, next == std::string::npos ? next : next - at);
        at = next;
        const size_t sink = block.find("\tSink: ");
        if (sink == std::string::npos || block.find("Corked: yes") != std::string::npos) continue;
        // Los flujos internos (filtros, voz) no son el reproductor.
        if (block.find("application.name = \"") == std::string::npos ||
            block.find("speech-dispatcher") != std::string::npos) continue;
        const std::string id = block.substr(sink + 7, block.find('\n', sink + 7) - sink - 7);
        for (size_t line = 0; line < sinksShort.size();) {
            size_t end = sinksShort.find('\n', line);
            if (end == std::string::npos) end = sinksShort.size();
            const std::string row = sinksShort.substr(line, end - line);
            line = end + 1;
            const size_t a = row.find('\t');
            if (a == std::string::npos || row.substr(0, a) != id) continue;
            const size_t b = row.find('\t', a + 1);
            return row.substr(a + 1, b == std::string::npos ? b : b - a - 1) + ".monitor";
        }
    }
    return {};
}

std::string SerializeChroma(const std::vector<Chroma>& frames) {
    std::string out = "PTCH1";
    out.append(reinterpret_cast<const char*>(frames.data()), frames.size() * sizeof(Chroma));
    return out;
}

bool ParseChroma(const std::string& data, std::vector<Chroma>& out) {
    out.clear();
    if (data.size() < 5 || data.compare(0, 5, "PTCH1") != 0 || (data.size() - 5) % sizeof(Chroma) != 0) return false;
    out.resize((data.size() - 5) / sizeof(Chroma));
    if (!out.empty()) std::memcpy(out.data(), data.data() + 5, data.size() - 5);
    return !out.empty();
}

} // namespace core
} // namespace proyecthor
