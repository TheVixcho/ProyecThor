#pragma once
// Descarga e instalación de actualizaciones publicadas en GitHub Releases.
// No depende de Slint: las llamadas bloquean, usarlas fuera del hilo de UI.
#include <cstdint>
#include <functional>
#include <string>

namespace ProyecThor::Update {

struct Asset {
    std::string name;
    std::string url;
    std::string sha256;       // hex (64 car.); obligatorio: Download() rechaza si falta
    std::uint64_t size = 0;
};

// ¿Esta copia puede reemplazarse sola? (instalador de Windows, AppImage o .app)
// Las instalaciones de la distro (deb/rpm/Flatpak) y las compiladas a mano no.
bool CanSelfInstall();

// ¿El archivo publicado corresponde a este sistema operativo y arquitectura?
bool IsAssetForThisPlatform(const std::string& name);

// Descarga y verifica tamaño y SHA-256. `progress` recibe 0..1 unas cinco veces
// por segundo; si devuelve false se cancela. Devuelve la ruta del archivo, o ""
// con el motivo en `error` (vacío si se canceló).
std::string Download(const Asset& asset, const std::function<bool(float)>& progress,
                     std::string& error);

// Lanza un proceso auxiliar que espera a que la app se cierre, instala y la
// vuelve a abrir. Si devuelve true, el llamante debe cerrar la aplicación.
bool LaunchInstaller(const std::string& file, std::string& error);

} // namespace ProyecThor::Update
