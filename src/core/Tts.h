#pragma once
// Texto a voz sin conexión mediante eSpeak NG (GPL-3.0), ejecutado como programa aparte:
// no se enlaza ni se distribuye con ProyecThor.
#include <string>

namespace ProyecThor::Tts {

struct Options {
    std::string language = "es";  // código de voz de eSpeak NG
    bool        female   = false;
    int         wpm      = 160;   // palabras por minuto
    int         pitch    = 50;    // 0..99
};

class Speaker {
public:
    ~Speaker() { Stop(); }
    // Ruta del ejecutable o cadena vacía si eSpeak NG no está instalado.
    static std::string FindEngine();
    bool Speak(const std::string& utf8Text, const Options& opt);
    void Stop();
    bool IsSpeaking();

private:
#ifdef _WIN32
    void* m_Process = nullptr;
#else
    long m_Pid = -1;
#endif
    std::string m_TextFile;
};

} // namespace ProyecThor::Tts
