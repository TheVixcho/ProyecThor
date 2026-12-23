#pragma once
// Letra como lista de párrafos (separados por líneas en blanco), para el editor.
#include <string>
#include <vector>

namespace proyecthor {
namespace core {

std::vector<std::string> SplitSongBlocks(const std::string& body);
std::string JoinSongBlocks(const std::vector<std::string>& blocks); // omite los vacíos

} // namespace core
} // namespace proyecthor
