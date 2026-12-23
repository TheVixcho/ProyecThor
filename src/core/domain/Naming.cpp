#include "Naming.h"

#include "JsonSafe.h"

namespace proyecthor::core {

bool equalsIgnoreCaseAscii(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x = static_cast<char>(x + 32);
        if (y >= 'A' && y <= 'Z') y = static_cast<char>(y + 32);
        if (x != y) return false;
    }
    return true;
}

std::string uniqueName(const std::vector<std::string>& existing, const std::string& baseRaw) {
    std::string base = jsonsafe::trim(baseRaw);
    if (base.empty()) base = "Sin nombre";
    auto taken = [&](const std::string& n) {
        for (const auto& e : existing)
            if (equalsIgnoreCaseAscii(e, n)) return true;
        return false;
    };
    if (!taken(base)) return base;
    for (int n = 2; n < 100000; ++n) {
        std::string cand = base + " (" + std::to_string(n) + ")";
        if (!taken(cand)) return cand;
    }
    return base + " (?)";
}

std::string toUpperUtf8(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c >= 'a' && c <= 'z') {
            out.push_back(static_cast<char>(c - 32));
        } else if (c == 0xC3 && i + 1 < s.size()) {
            // U+00E0..U+00FE (excepto ÷ U+00F7) ↔ U+00C0..U+00DE
            const unsigned char d = static_cast<unsigned char>(s[i + 1]);
            out.push_back(static_cast<char>(c));
            if (d >= 0xA0 && d <= 0xBE && d != 0xB7) out.push_back(static_cast<char>(d - 0x20));
            else out.push_back(static_cast<char>(d));
            ++i;
        } else {
            out.push_back(static_cast<char>(c));
        }
    }
    return out;
}

} // namespace proyecthor::core
