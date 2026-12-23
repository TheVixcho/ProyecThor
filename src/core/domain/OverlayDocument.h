#pragma once
// Documento de overlay de lienzo (C++ puro, sin Slint). Sustituye a CustomOverlayConfig.elements +
// m_OvUndo/OvPushUndo + OvCanvas* + NormalizeCanvasOverlay y a la (de)serialización del .ptoverlay.
//
// Geometría normalizada sobre el lienzo 16:9: (x,y) = CENTRO del elemento, (w,h) = tamaño, todo en [0,1].
// El orden del vector es el z-order: el último se dibuja encima.
#include "Naming.h"

#include <nlohmann/json.hpp>

#include <chrono>
#include <deque>
#include <functional>
#include <string>
#include <vector>

namespace proyecthor::core {

enum class ElementType : int { Text = 0, Image = 1, Clock = 2 };
enum class ImageFit : int { Contain = 0, Cover = 1, Stretch = 2 };

constexpr float kOverlayMinSize  = 0.02f;       // tamaño mínimo de un elemento (normalizado)
constexpr float kCanvasAspect    = 16.0f / 9.0f; // relación del lienzo
constexpr size_t kOverlayUndoMax = 50;
constexpr int    kOverlayUndoCoalesceMs = 900;
constexpr size_t kOverlayMaxElements = 256;      // tope al cargar archivos corruptos

struct OverlayElement {
    ElementType type = ElementType::Text;
    float x = 0.5f, y = 0.5f, w = 0.3f, h = 0.12f;
    // Texto
    std::string text;
    float       fontSize = 48.0f; // px @ 1080p
    uint8_t     textR = 255, textG = 255, textB = 255;
    int         align = 1;        // 0=izq, 1=centro, 2=der
    bool        bold  = true;
    // Imagen
    std::string imagePath;
    float       imageAspect = 0.0f; // ancho/alto en píxeles de la imagen; 0 = desconocido
    ImageFit    imageFit = ImageFit::Contain;
    // Común
    float       opacity = 1.0f;
    bool        locked  = false;
    // Reloj/Timer
    int         clockMode  = 0;   // 0=hora en vivo, 1=retroceso, 2=ascendente
    int         timeFormat = 0;   // 0..4
    int         initialSec = 300;
    int         currentSec = 300;
    bool        timerRunning = false;
};

// Reloj/título clásicos (overlays antiguos sin elementos).
struct OverlayClassic {
    bool        showClock    = true;
    int         clockMode    = 0;
    int         timeFormat   = 0;
    int         initialSec   = 300;
    int         currentSec   = 300;
    bool        timerRunning = false;
    std::string titleText, subText;
    uint8_t     textR = 255, textG = 255, textB = 255;
    uint8_t     bgR = 9, bgG = 9, bgB = 11;
    float       bgOpacity = 0.82f;
    bool        showBorder = true;
    uint8_t     borderR = 56, borderG = 189, borderB = 248;
    float       fontSize = 42.0f;
    float       borderRadius = 12.0f;
    float       boxPadding = 16.0f;
    float       minBoxWidth = 0.0f;
    int         posPreset = 3;
    float       posX = 0.85f, posY = 0.10f;
};

// ── Funciones puras de geometría ────────────────────────────────────────────

// Resultado del imán: nuevo centro y guía activa (-1 ninguna, 0 borde inicial al 0, 1 centro al 0.5, 2 borde final al 1).
struct SnapResult { float x; int guide; };
// Imanta el centro `x` de un elemento de tamaño `w` a los bordes del lienzo y a su centro si alguna
// referencia queda a menos de `threshold`. Elige la más cercana. threshold <= 0 desactiva.
SnapResult snapAxis(float x, float w, float threshold);
inline float snap(float x, float w, float threshold) { return snapAxis(x, w, threshold).x; }

// Fuerza que la caja quede dentro del lienzo y con tamaño >= kOverlayMinSize.
void clampGeometry(float& x, float& y, float& w, float& h);

enum class KeepAspect { None, ByWidth, ByHeight };

struct GeometryOptions {
    KeepAspect keepAspect    = KeepAspect::None; // solo aplica a imágenes con imageAspect conocido
    float      snapThreshold = 0.0f;             // 0 = sin imán
};

class OverlayDocument {
public:
    using Clock = std::chrono::steady_clock;

    // Documento nuevo: nombre único a partir de "Nuevo Overlay" y sin reloj clásico.
    static OverlayDocument createNew(const std::vector<std::string>& existingNames);

    // ── Datos ───────────────────────────────────────────────────────────────
    std::string    id, path, name = "Overlay Sin Título";
    OverlayClassic classic;

    const std::vector<OverlayElement>& elements() const { return elements_; }
    size_t size() const { return elements_.size(); }
    const OverlayElement* element(int idx) const;
    bool validIndex(int idx) const { return idx >= 0 && idx < static_cast<int>(elements_.size()); }

    // Si hay elementos apaga reloj clásico, timer y textos clásicos (regla de NormalizeCanvasOverlay).
    void normalize();
    void setUniqueName(const std::vector<std::string>& existingNames, const std::string& base);

    // ── Selección ───────────────────────────────────────────────────────────
    int  selected() const { return selected_; }
    bool select(int idx); // idx fuera de rango → deselecciona y devuelve false
    void clearSelection() { selected_ = -1; }

    // ── Operaciones sobre elementos (todas apuntan a un paso de deshacer y marcan sucio) ──
    int addText(const std::string& text = "Texto");
    int addClock();
    // aspect = ancho/alto en px (0 = desconocido: caja 0.4×0.4). Con aspecto la caja respeta la proporción.
    int addImage(const std::string& path, float aspect = 0.0f);
    bool removeElement(int idx);
    int  duplicate(int idx); // devuelve el índice de la copia (idx+1) o -1
    // z-order: devuelven el nuevo índice o -1 si no hubo cambio.
    int  bringForward(int idx);
    int  sendBackward(int idx);
    int  bringToFront(int idx);
    int  sendToBack(int idx);
    // Cambia la geometría (centro/tamaño). Ignora elementos bloqueados. Devuelve true si cambió algo.
    bool setGeometry(int idx, float x, float y, float w, float h, const GeometryOptions& opt = {});
    // Ajusta la caja de una imagen a su proporción real (conserva el ancho si cabe).
    bool fitBoxToImage(int idx);
    bool setImageAspect(int idx, float aspect); // no cuenta como cambio de usuario (sin undo/sucio)
    bool setLocked(int idx, bool locked);
    // Edición genérica: `undoKey` agrupa cambios consecutivos de la misma propiedad (nullptr = paso propio).
    bool edit(int idx, const char* undoKey, const std::function<void(OverlayElement&)>& fn);

    // ── Deshacer / rehacer ─────────────────────────────────────────────────
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    size_t undoDepth() const { return undo_.size(); }
    bool undo();
    bool redo();
    void clearHistory();
    // Inyección del reloj para pruebas deterministas.
    void setTimeSource(std::function<Clock::time_point()> fn) { now_ = std::move(fn); }

    // ── Sucio ───────────────────────────────────────────────────────────────
    bool dirty() const { return dirty_; }
    void markDirty() { dirty_ = true; }
    void markSaved() { dirty_ = false; }

    // ── Persistencia (.ptoverlay, compatible con el formato actual) ─────────
    nlohmann::json toJson() const;
    std::string    serialize(int indent = 2) const;
    // Tolerante a campos ausentes o de tipo erróneo. `fallbackName` se usa si el JSON no trae nombre.
    static OverlayDocument fromJson(const nlohmann::json& j, const std::string& fallbackName = "");
    // Devuelve false (y deja `out` intacto) si el texto no es un objeto JSON válido.
    static bool parse(const std::string& text, OverlayDocument& out, const std::string& fallbackName = "");

private:
    void pushUndo(const char* key);
    void afterStructureChange();
    static void sanitize(OverlayElement& e);

    std::vector<OverlayElement>             elements_;
    std::deque<std::vector<OverlayElement>> undo_, redo_;
    std::string                             undoKey_;
    Clock::time_point                       undoTime_{};
    std::function<Clock::time_point()>      now_ = [] { return Clock::now(); };
    int  selected_ = -1;
    bool dirty_    = false;
};

} // namespace proyecthor::core
