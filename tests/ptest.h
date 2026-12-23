// ptest.h — mini runner de pruebas, header-only y sin dependencias externas.
//
// Uso:
//   #include "ptest.h"
//   TEST(MiSuite_MiCaso) { CHECK(1 + 1 == 2); CHECK_EQ(a, b); REQUIRE(ptr != nullptr); }
//
// - CHECK*   : registra el fallo y continúa con el resto del caso.
// - REQUIRE* : registra el fallo y aborta SOLO ese caso (retorna).
// - Los casos se registran solos (objeto estático); test_main.cpp aporta main().
// - Código de salida: 0 si todo pasa, 1 si algo falla. Filtro opcional: argv[1] (subcadena).
#pragma once

#include <cstdio>
#include <cstring>
#include <exception>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

namespace ptest {

struct Case {
    const char* name;
    void (*fn)();
};

inline std::vector<Case>& Registry() {
    static std::vector<Case> r;
    return r;
}

struct Registrar {
    Registrar(const char* name, void (*fn)()) { Registry().push_back({name, fn}); }
};

// Estado del caso en ejecución.
inline int& CurrentFailures() { static int n = 0; return n; }

inline void Fail(const char* file, int line, const std::string& msg) {
    ++CurrentFailures();
    std::fprintf(stderr, "    FALLO %s:%d: %s\n", file, line, msg.c_str());
}

template <class T>
std::string Str(const T& v) {
    if constexpr (std::is_same_v<T, bool>) return v ? "true" : "false";
    else if constexpr (std::is_enum_v<T>) return std::to_string(static_cast<long long>(v));
    else if constexpr (std::is_convertible_v<const T&, std::string>) return "\"" + std::string(v) + "\"";
    else if constexpr (std::is_same_v<T, std::nullptr_t>) return "nullptr";
    else { std::ostringstream ss; ss << v; return ss.str(); }
}

template <class A, class B>
bool EqImpl(const A& a, const B& b, const char* file, int line, const char* ea, const char* eb, bool fatal) {
    if (a == b) return true;
    Fail(file, line, std::string(ea) + " == " + eb + "  (" + Str(a) + " vs " + Str(b) + ")");
    (void)fatal;
    return false;
}

struct RequireAbort {};

inline int RunAll(int argc, char** argv) {
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int total = 0, failed = 0;
    std::vector<std::string> failedNames;
    for (const auto& c : Registry()) {
        if (filter && !std::strstr(c.name, filter)) continue;
        ++total;
        CurrentFailures() = 0;
        try {
            c.fn();
        } catch (const RequireAbort&) {
            // REQUIRE ya registró el fallo.
        } catch (const std::exception& e) {
            Fail(__FILE__, __LINE__, std::string("excepción no controlada: ") + e.what());
        } catch (...) {
            Fail(__FILE__, __LINE__, "excepción desconocida");
        }
        const bool ok = CurrentFailures() == 0;
        std::printf("[%s] %s\n", ok ? " OK " : "FAIL", c.name);
        if (!ok) { ++failed; failedNames.push_back(c.name); }
    }
    std::printf("\n%d casos, %d correctos, %d fallidos\n", total, total - failed, failed);
    for (const auto& n : failedNames) std::printf("  - %s\n", n.c_str());
    return failed == 0 ? 0 : 1;
}

} // namespace ptest

#define PT_CAT2(a, b) a##b
#define PT_CAT(a, b) PT_CAT2(a, b)

#define TEST(name)                                                                 \
    static void name();                                                            \
    static ::ptest::Registrar PT_CAT(ptest_reg_, name)(#name, &name);              \
    static void name()

#define CHECK(cond)                                                                \
    do { if (!(cond)) ::ptest::Fail(__FILE__, __LINE__, "CHECK(" #cond ")"); } while (0)

#define CHECK_EQ(a, b)                                                             \
    do { ::ptest::EqImpl((a), (b), __FILE__, __LINE__, #a, #b, false); } while (0)

#define REQUIRE(cond)                                                              \
    do { if (!(cond)) { ::ptest::Fail(__FILE__, __LINE__, "REQUIRE(" #cond ")");   \
                        throw ::ptest::RequireAbort{}; } } while (0)

#define REQUIRE_EQ(a, b)                                                           \
    do { if (!::ptest::EqImpl((a), (b), __FILE__, __LINE__, #a, #b, true))         \
             throw ::ptest::RequireAbort{}; } while (0)
