#include "SongBlocks.h"

namespace proyecthor {
namespace core {

std::vector<std::string> SplitSongBlocks(const std::string& body) {
    std::vector<std::string> out;
    std::string block;
    size_t start = 0;
    while (start <= body.size()) {
        size_t end = body.find('\n', start);
        if (end == std::string::npos) end = body.size();
        std::string line = body.substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.find_first_not_of(" \t") == std::string::npos) {
            if (!block.empty()) out.push_back(block);
            block.clear();
        } else {
            if (!block.empty()) block += '\n';
            block += line;
        }
    }
    if (!block.empty()) out.push_back(block);
    return out;
}

std::string JoinSongBlocks(const std::vector<std::string>& blocks) {
    std::string out;
    for (const auto& b : blocks) {
        // Una línea en blanco dentro de un cuadro cuenta como separador.
        for (const auto& part : SplitSongBlocks(b)) {
            if (!out.empty()) out += "\n\n";
            out += part;
        }
    }
    return out;
}

} // namespace core
} // namespace proyecthor
