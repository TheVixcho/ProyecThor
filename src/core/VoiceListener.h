#pragma once
// Escucha continua para saber qué se está cantando: guarda los últimos segundos
// de audio y los pasa a texto con whisper.cpp (opcional, todo en este equipo).
// Linux (parec) y Windows (WASAPI, lo que suena en el equipo); en el resto falla.
#include <functional>
#include <memory>
#include <string>

namespace ProyecThor::Core {

class VoiceListener {
public:
    // `text`: lo entendido en la ventana; `endMs`: cuándo se grabó su final (reloj steady).
    using Heard = std::function<void(std::string text, long long endMs)>;

    VoiceListener() = default;
    ~VoiceListener() { Stop(); }
    VoiceListener(const VoiceListener&) = delete;
    VoiceListener& operator=(const VoiceListener&) = delete;

    static bool CaptureAvailable();  // ¿se puede escuchar el equipo aquí?
    // whisper-cli descargado en `dir` o, si no, el instalado en el sistema; "" si no hay.
    static std::string FindEngine(const std::string& dir);

    // `onHeard` se llama desde un hilo propio; `language` es "es", "en" o "auto".
    // `device`: origen de parec (en Windows se ignora: salida predeterminada).
    bool Start(const std::string& engine, const std::string& device, const std::string& modelPath,
               const std::string& language, Heard onHeard);
    void Stop();                     // no espera a la transcripción en curso
    bool Running() const { return static_cast<bool>(m_State); }

private:
    struct State;
    std::shared_ptr<State> m_State;
};

} // namespace ProyecThor::Core
