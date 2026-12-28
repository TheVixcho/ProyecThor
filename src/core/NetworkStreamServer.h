#pragma once
#include <string>
#include <thread>
#include <atomic>
#include <functional>
#include <mutex>
#include <future>
#include <vector>
#include <cstdint>

#include "ChatMessageStore.h"

namespace ProyecThor::Core {

// ── OverlaySnapshot ───────────────────────────────────────────────────────────
struct OverlaySnapshot {
    bool        active       = false;
    bool        showClock    = false;
    std::string clockText;
    std::string titleText;
    std::string subText;
    float       textColor[3]   = { 1.0f, 1.0f, 1.0f };
    float       bgColor[3]     = { 0.035f, 0.035f, 0.043f };
    float       bgOpacity      = 0.82f;
    bool        showBorder     = true;
    float       borderColor[3] = { 0.22f, 0.74f, 0.97f };
    float       fontSize       = 42.0f;
    float       borderRadius   = 12.0f;
    float       boxPadding     = 16.0f;
    float       minBoxWidth    = 0.0f;
    int         posPreset      = 3;
    float       posX           = 0.85f;
    float       posY           = 0.10f;
};

// ── StreamSnapshot ────────────────────────────────────────────────────────────
struct StreamSnapshot {
    bool        isProjecting   = false;
    std::string currentText;
    bool        showText       = false;
    float       textColor[4]   = { 1.0f, 1.0f, 1.0f, 1.0f };
    float       textSize       = 60.0f;
    int         textAlignment  = 1;
    int         vAlignment     = 1;
    float       margins[4]     = { 50.0f, 50.0f, 50.0f, 50.0f }; // L,T,R,B — igual que PresentationState
    bool        autoScale      = true;
    std::string fontFamily     = "Predeterminada";  // nombre de fuente activo
    int         fontWeight     = 700;               // 400=Normal, 700=Bold, 900=Extra
    bool        textShadow     = true;
    bool        textOutline    = false;
    bool        textGlow       = false;
    bool        textNeon       = false;
    bool        text3d         = false;
    bool        textUnderline  = false;
    bool        textBoxBg      = false;
    float       bgColor[3]     = { 0.0f, 0.0f, 0.0f };
    bool        isBgVideo      = false;
    bool        hasFrame       = false;   // true cuando hay frame JPEG disponible
    int         refW           = 1920;    // resolución real del proyector destino
    int         refH           = 1080;
    uint64_t    version        = 0;
    uint64_t    fontVersion    = 0;       // cambia solo cuando cambia la fuente (evita recargar /font en cada poll)

    // Referencia bíblica (caja propia, igual que en la salida) y aviso en pantalla.
    std::string refText;                 // vacío = no se muestra
    float       refBox[4]  = { 0.5f, 0.86f, 0.50f, 0.14f }; // x, y (centro), ancho, alto (0..1)
    float       refSize    = 30.0f;
    int         refAlign   = 1;
    float       refColor[3] = { 0.98f, 0.75f, 0.14f };
    bool        refShadow  = true;
    bool        refBoxBg   = true;
    int         textFitMode = 0;         // 1 = achicar si no cabe
    // Aspecto del resto de la escena (fondo, filtros, overlay de lienzo, aviso, transición) como objeto JSON.
    std::string lookJson = "{}";
    uint64_t    exactVersion = 0;   // >0: hay una imagen de la escena ya dibujada en /exact (idéntica a la salida)

    bool            showPngOverlay = false;
    uint64_t        overlayVersion = 0;
    OverlaySnapshot overlay;

    uint64_t    transitionTrigger  = 0;
    int         transitionType     = 0;
    float       transitionDuration = 1.0f;
};

// ── StreamConfig ──────────────────────────────────────────────────────────────
// Qué capas transmitir y en qué calidad
struct StreamConfig {
    bool transparentMode = false; // Transparencia / Canal Alpha para OBS (PRO)
    bool sendBackground  = true;  // true = emite fondo / color sólido; false = transparente
    bool sendText        = true;
    bool sendOverlay     = true;

    enum class VideoMode {
        HighQuality,   // MJPEG continuo ~30fps, prioriza latencia baja
        LowLatency,    // JPEG polling ~200ms, menos CPU
        UltraStable    // NUEVO: MJPEG con framerate objetivo fijo (30/60fps),
                       // pacing preciso anti-drift y calidad casi sin perdida.
                       // Acepta mas delay (buffer/timing) a cambio de fluidez
                       // perfecta — pensado para pantallas/proyectores donde
                       // la estabilidad importa mas que la latencia minima.
    };
    VideoMode videoMode = VideoMode::LowLatency;

    int  jpegQuality    = 80;     // 1-100
    int  frameWidth     = 1280;
    int  frameHeight    = 720;

    // Solo aplica cuando videoMode == UltraStable. 30 o 60.
    int  targetFPS      = 60;
};
// ── NetworkStreamServer ───────────────────────────────────────────────────────
// Endpoints:
//   GET /               → HTML interactivo
//   GET /state          → JSON StreamSnapshot (long-poll ?since=<version>)
//   GET /frame          → JPEG único del frame actual  (LowLatency mode)
//   GET /stream         → MJPEG multipart stream       (HighQuality mode)
//   GET /font           → sirve el .ttf/.otf activo, para @font-face en el cliente
//   GET /chat           → HTML del chat de equipo (solo si SetChatStore fue llamado)
//   GET /chat/messages  → JSON mensajes nuevos (long-poll ?since=<id>)
//   POST /chat/send     → form-urlencoded {nickname, text}
//
// El chat vive en ESTE mismo server/puerto (no en uno propio) a proposito:
// asi nunca necesita un permiso de firewall aparte del que ya tiene la
// Transmision en Red — ver ChatMessageStore.h.
class NetworkStreamServer {
public:
    NetworkStreamServer();
    ~NetworkStreamServer();

    NetworkStreamServer(const NetworkStreamServer&)            = delete;
    NetworkStreamServer& operator=(const NetworkStreamServer&) = delete;

    // Provider de estado de texto/color
    using SnapshotProvider = std::function<StreamSnapshot(int room)>;
    void SetSnapshotProvider(SnapshotProvider provider);

    // Provider de frame JPEG comprimido (puede ser nullptr si no hay video)
    // Debe devolver un vector<uint8_t> con los bytes JPEG, o vacío si no hay frame.
    using FrameProvider = std::function<std::vector<uint8_t>()>;
    void SetFrameProvider(FrameProvider provider);

    // Provider de la ruta absoluta al archivo de fuente (.ttf/.otf) activo.
    // Debe devolver "" si se está usando la fuente por defecto del sistema
    // (en ese caso el cliente web simplemente no aplica @font-face y usa
    // su fuente sans-serif habitual).
    using FontPathProvider = std::function<std::string(int room)>;
    void SetFontPathProvider(FontPathProvider provider);

    using OverlayPathProvider = std::function<std::string(int room)>;
    void SetOverlayPathProvider(OverlayPathProvider provider);

    using ExactProvider = std::function<std::vector<uint8_t>(int room)>;
    void SetExactProvider(ExactProvider provider);

    // El estado que recibe la página; SlintApp lo usa además para saber si el contenido ha cambiado.
    std::string SnapshotToJSON(const StreamSnapshot& snap) const;

    // Cada sala tiene su página en /sala/<id>; room = 0 es la salida LAN principal.
    // Archivos que usa la escena (GET /asset?i=N): imágenes del lienzo y la fuente de overlays.
    using AssetPathProvider = std::function<std::string(int room, int index)>;
    void SetAssetPathProvider(AssetPathProvider provider);

    // Feed de mensajes para las rutas /chat*. nullptr (default) = esas rutas
    // devuelven 404, como si no existieran. El puntero es propiedad de quien
    // lo pasa (PresentationCore) — este server solo lo referencia mientras
    // vive, no lo posee.
    void SetChatStore(ChatMessageStore* store);

    // Configuración de capas y calidad
    void SetConfig(const StreamConfig& cfg);
    StreamConfig GetConfig() const;

    bool Start(int port = 8080, const std::string& advertisedIp = "");
    void Stop();

    bool        IsRunning()  const { return m_Running.load(); }
    // true si algún cliente pidió un frame en los últimos `windowMs`: sin
    // demanda, quien produce los frames puede saltarse captura y JPEG.
    bool        HasRecentFrameDemand(int64_t windowMs = 3000) const;
    int         GetPort()    const { return m_Port; }
    std::string GetBaseURL() const { return m_BaseURL; }

private:
    static std::string DetectLocalIP();
    std::string        BuildHTMLPage() const;
    static std::string BuildChatHTMLPage();

    std::string ChatMessagesToJSON(const std::vector<ChatMessage>& msgs) const;

    void ServerThreadFunc(int port, std::promise<bool> startedPromise);

    std::atomic<bool>   m_Running { false };
    int                 m_Port    { 8080 };
    std::string         m_BaseURL;
    std::thread         m_Thread;
double m_LastCaptureTime = 0.0;
    mutable std::mutex  m_ProviderMutex;
    SnapshotProvider    m_SnapshotProvider;
    FrameProvider       m_FrameProvider;
    FontPathProvider    m_FontPathProvider;
    OverlayPathProvider m_OverlayPathProvider;
    AssetPathProvider   m_AssetPathProvider;
    ExactProvider       m_ExactProvider;
    ChatMessageStore*   m_ChatStore { nullptr };

    std::atomic<uint64_t> m_ConfigVersion { 1 };
    mutable std::atomic<int64_t> m_LastFrameRequestMs { 0 };
    void MarkFrameRequested() const;
    mutable std::mutex    m_ConfigMutex;
    StreamConfig          m_Config;
};

} // namespace ProyecThor::Core