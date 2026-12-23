// ServiceQueue.h — Cola de servicio (culto) en C++ puro: sin Slint ni UI.
//
// Una única lista ordenada de ítems, cada uno con una categoría (Letras, Biblia, Documentos,
// Vídeos, Overlays). Las operaciones de orden (mover arriba/abajo, intercambiar) actúan siempre
// DENTRO de la misma categoría: intercambian con el vecino más próximo de esa categoría, igual
// que hacen hoy prev_idx/next_idx en SlintApp::RefreshQueueModel / MoveQueueItem.
//
// Los índices públicos son siempre índices GLOBALES en items() (como en la UI actual).
// Formato en disco: compatible con SlintApp::SerializeService ("proyecthor-service" v1:
// arrays "queue", "videoQueue" y "overlayQueue"). La lectura tolera campos ausentes, tipos
// incorrectos y UTF-8 inválido sin lanzar excepciones.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace proyecthor::core {

enum class QueueCategory : int {
    Songs     = 0,  // Letras / música
    Bible     = 1,
    Documents = 2,
    Videos    = 3,  // vídeos e imágenes de fondo
    Overlays  = 4,
};
inline constexpr int kQueueCategoryCount = 5;

// Una "familia" comparte el índice de reproducción actual: Letras, Biblia y Documentos forman la
// cola de la lista principal (un solo elemento marcado como actual); Vídeos y Overlays van aparte.
enum class QueueGroup : int { Library = 0, Videos = 1, Overlays = 2 };
inline constexpr int kQueueGroupCount = 3;

struct QueueItem {
    QueueCategory category = QueueCategory::Songs;
    int         tab          = 0;      // pestaña de origen en la UI (0 letras, 1 Biblia, 9 música, 10 docs)
    std::string title;
    std::string subtitle;              // texto secundario opcional (p. ej. autor, "Juan 3")
    std::string kind;                  // etiqueta corta ("CANCIÓN", "VERSÍCULO", ...)
    std::string path;                  // ruta UTF-8 o URI (bookmark://...)
    std::string data;                  // datos extra opacos (p. ej. JSON compacto del overlay)
    int         bibleBookIdx = -1;
    int         bibleChapter = 1;
    std::string bibleRef;              // cita concreta ("Juan 3:16-18"); vacía = capítulo entero
    bool        fromNote     = false;  // la gestiona el pósit de citas: no se guarda en disco
    bool        isImage      = false;  // solo Vídeos: es imagen (avanza por temporizador)
    bool        isCustom     = false;  // solo Overlays: overlay propio del usuario
};

// Opciones de serialización. savedAt/appVersion se inyectan para que el dominio no dependa
// del reloj ni de la versión de la app (y las pruebas sean deterministas).
struct ServiceSerializeOptions {
    std::string name;
    bool        isTemplate      = false;
    std::string savedAt;
    std::string appVersion;
    bool        includePlayback = false;  // añade "playback" (auto-avance, segundos, bucle)
};

class ServiceQueue {
public:
    using ChangeCallback = std::function<void()>;

    // ── Utilidades estáticas ────────────────────────────────────────────────
    static QueueCategory CategoryFromTab(int tab);   // 1→Bible, 10→Documents, resto→Songs
    static QueueGroup    GroupOf(QueueCategory c);
    static constexpr int kMinImageSeconds = 2;
    static constexpr int kMaxImageSeconds = 300;

    // ── Contenido ───────────────────────────────────────────────────────────
    const std::vector<QueueItem>& items() const { return m_Items; }
    int  Size() const { return static_cast<int>(m_Items.size()); }
    bool Empty() const { return m_Items.empty(); }
    const QueueItem* At(int index) const;                 // nullptr si está fuera de rango
    int  Count(QueueCategory c) const { return m_Counts[static_cast<int>(c)]; }

    // Añade al final y devuelve su índice global.
    int  Add(QueueItem item);
    // Inserta en `index` (se acota a [0, Size()]) y devuelve el índice final.
    int  Insert(int index, QueueItem item);
    // Sustituye el contenido de un ítem conservando su posición (la categoría puede cambiar).
    bool Replace(int index, QueueItem item);
    bool Remove(int index);
    void Clear();
    void ClearCategory(QueueCategory c);

    // Cuántos ítems de la categoría hay antes del índice dado (posición dentro de su categoría).
    int  IndexInCategory(int index) const;
    // Vecino anterior / siguiente de la MISMA categoría (índice global) o -1.
    int  PrevInCategory(int index) const;
    int  NextInCategory(int index) const;
    // Índice global del n-ésimo ítem de la categoría (n base 0) o -1.
    int  NthInCategory(QueueCategory c, int n) const;

    // ── Orden (dentro de la misma categoría) ────────────────────────────────
    // Devuelven true si hubo cambio. MoveUp/MoveDown intercambian con el vecino de la categoría.
    bool MoveUp(int index);
    bool MoveDown(int index);
    // Intercambia dos ítems; solo si ambos existen, son distintos y comparten categoría.
    bool Swap(int from, int to);

    // ── Reproducción / avance ───────────────────────────────────────────────
    int  CurrentIndex(QueueGroup g) const { return m_Current[static_cast<int>(g)]; }
    int  CurrentIndex(QueueCategory c) const { return CurrentIndex(GroupOf(c)); }
    // Marca `index` como actual de su grupo (no marca el culto como modificado).
    bool SetCurrent(int index);
    void ClearCurrent(QueueGroup g);
    // Manual (botones Anterior/Siguiente): con bucle da la vuelta; sin bucle se queda en el extremo.
    // Si el actual no pertenece a la categoría, Next → primero, Prev → primero. -1 si no hay ítems.
    int  Next(QueueCategory c) const;
    int  Prev(QueueCategory c) const;
    // Automático (fin de vídeo / temporizador de imagen): como Next, pero sin bucle devuelve -1
    // al llegar al final. No consulta autoAdvance(): decide el llamador.
    int  NextAuto(QueueCategory c) const;
    // NextAuto + SetCurrent; si no hay siguiente, limpia el actual del grupo y devuelve -1.
    int  AdvanceAuto(QueueCategory c);

    bool AutoAdvance() const { return m_AutoAdvance; }
    int  ImageSeconds() const { return m_ImageSeconds; }
    bool Loop() const { return m_Loop; }
    void SetAutoAdvance(bool v) { m_AutoAdvance = v; }
    void SetImageSeconds(int s);          // se acota a [2, 300]
    void SetLoop(bool v) { m_Loop = v; }

    // ── Estado "sucio" y notificación ───────────────────────────────────────
    bool     Dirty() const { return m_Dirty; }
    void     MarkClean() { m_Dirty = false; }
    void     MarkDirty() { m_Dirty = true; }
    // Contador que sube con CUALQUIER cambio (contenido o marca actual): sirve para saber si
    // hay que refrescar la vista sin callbacks.
    uint64_t Revision() const { return m_Revision; }
    // Callback opcional, llamado tras cada cambio (una vez por operación). nullptr para quitarlo.
    void     SetOnChanged(ChangeCallback cb) { m_OnChanged = std::move(cb); }

    // ── Persistencia JSON ───────────────────────────────────────────────────
    std::string ToJson(const ServiceSerializeOptions& opts = {}) const;
    // Sustituye el contenido por el del JSON. false (sin tocar nada) si el texto no es un objeto
    // JSON válido. keepNoteItems conserva los ítems fromNote actuales (citas del pósit).
    // Tras cargar: actual = -1 y Dirty() = false.
    bool LoadJson(std::string_view text, bool keepNoteItems = true);

private:
    void Changed(bool structural);
    void RecountAndNotify(bool structural);

    std::vector<QueueItem>  m_Items;
    std::array<int, kQueueCategoryCount> m_Counts{};
    std::array<int, kQueueGroupCount>    m_Current{-1, -1, -1};
    bool     m_AutoAdvance  = false;
    int      m_ImageSeconds = 10;
    bool     m_Loop         = false;
    bool     m_Dirty        = false;
    uint64_t m_Revision     = 0;
    ChangeCallback m_OnChanged;
};

// Sustituye bytes UTF-8 inválidos por U+FFFD (estricto: sin sobrelargos, sustitutos ni > U+10FFFF).
std::string SanitizeUtf8(std::string_view in);

} // namespace proyecthor::core
