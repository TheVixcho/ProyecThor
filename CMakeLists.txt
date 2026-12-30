cmake_minimum_required(VERSION 3.21)

set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

project(ProyecThor
    VERSION 1.1.0
    LANGUAGES C CXX
)

# ── Detección de arquitectura y opciones de targets ───────────────────────────
set(PROYECTHOR_IS_WIN_ARM64 FALSE)
if(WIN32)
    string(TOLOWER "${CMAKE_GENERATOR_PLATFORM};${CMAKE_VS_PLATFORM_NAME};${CMAKE_SYSTEM_PROCESSOR}" _pt_win_arch)
    if(_pt_win_arch MATCHES "arm64|aarch64")
        set(PROYECTHOR_IS_WIN_ARM64 TRUE)
        message(STATUS "Arquitectura detectada: Windows ARM64")
    endif()
endif()

if(APPLE OR PROYECTHOR_IS_WIN_ARM64)
    set(_pt_default_legacy OFF)
else()
    set(_pt_default_legacy ON)
endif()
# NOTA: La interfaz clásica ImGui (target ProyecThor) fue eliminada permanentemente.
# PROYECTHOR_BUILD_LEGACY queda solo como bandera obsoleta (default OFF) por
# compatibilidad con cachés de CMake viejos; el bloque de compilación legacy ya no existe.
option(PROYECTHOR_BUILD_LEGACY "[OBSOLETO/ELIMINADO] La interfaz clásica ImGui (ProyecThor) fue retirada permanentemente" OFF)
option(PROYECTHOR_BUILD_SLINT "Compilar la nueva interfaz moderna con Slint" ON)
option(PROYECTHOR_FETCH_SLINT "Compilar Slint C++ desde fuente (FetchContent) si no hay SDK precompilado" OFF)
set(SLINT_SDK_DIR "" CACHE PATH "Ruta explícita al Slint C++ SDK (opcional)")
set(MPV_SDK_DIR "" CACHE PATH "Ruta explícita al libmpv SDK en Windows (opcional)")

# ── Acelerador de compilación con caché (ccache) para desarrollo y debug ───
# En MSVC (especialmente runners Windows con Strawberry Perl ccache) se omite por
# defecto para evitar incompatibilidades con PCH (/Yu) y PDB (/FS).
option(PROYECTHOR_USE_CCACHE "Usar ccache si esta disponible (no-MSVC)" ON)
if(PROYECTHOR_USE_CCACHE AND NOT MSVC)
    find_program(CCACHE_PROGRAM ccache)
    if(CCACHE_PROGRAM)
        message(STATUS "ccache detectado: ${CCACHE_PROGRAM} (compilación acelerada con caché habilitada)")
        set(CMAKE_C_COMPILER_LAUNCHER   "${CCACHE_PROGRAM}")
        set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
        set(ENV{CCACHE_SLOPPINESS} "pch_defines,time_macros")
        set(ENV{CCACHE_PCH_EXTERNAL_CHECKSUM} "true")
    endif()
endif()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de compilación: Release o Debug" FORCE)
endif()

if(MSVC)
    add_compile_options(/utf-8 /EHsc /MP)
    add_compile_definitions(ssize_t=ptrdiff_t _CRT_SECURE_NO_WARNINGS _USE_MATH_DEFINES)
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        add_compile_definitions(PT_DEBUG)
    endif()
else()
    if(CMAKE_BUILD_TYPE STREQUAL "Release")
        add_compile_options(-O2)
    elseif(CMAKE_BUILD_TYPE STREQUAL "Debug")
        # -Og: Optimizado para compilación ultra-rápida y depuración interactiva (sin pases pesados de optimización)
        # -g1: Información de depuración esencial para stack traces y asserts rápidos sin inflar el tamaño de los .o
        # -pipe: Usa tuberías en memoria entre etapas del compilador evitando I/O de disco
        add_compile_options(-Og -g1 -pipe)
        add_compile_definitions(PT_DEBUG)
    endif()
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

if(NOT DEFINED PROYECTHOR_BUILD_NUMBER)
    set(_build_count_file "${CMAKE_CURRENT_SOURCE_DIR}/build_count.txt")
    set(PROYECTHOR_BUILD_NUMBER 1)
    if(EXISTS "${_build_count_file}")
        file(READ "${_build_count_file}" PROYECTHOR_BUILD_NUMBER)
        string(STRIP "${PROYECTHOR_BUILD_NUMBER}" PROYECTHOR_BUILD_NUMBER)
    endif()
endif()

if(DEFINED PROYECTHOR_VERSION_OVERRIDE AND NOT "${PROYECTHOR_VERSION_OVERRIDE}" STREQUAL "")
    string(REPLACE "." ";" _pt_ver_list "${PROYECTHOR_VERSION_OVERRIDE}")
    list(LENGTH _pt_ver_list _pt_ver_len)
    if(_pt_ver_len GREATER_EQUAL 3)
        list(GET _pt_ver_list 0 PROJECT_VERSION_MAJOR)
        list(GET _pt_ver_list 1 PROJECT_VERSION_MINOR)
        list(GET _pt_ver_list 2 PROJECT_VERSION_PATCH)
        set(PROJECT_VERSION "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}.${PROJECT_VERSION_PATCH}")
    endif()
endif()

# Canal por defecto de las compilaciones locales. Única fuente de la versión:
# project(VERSION) + este sufijo (CI los sobrescribe desde el tag/rama).
set(PROYECTHOR_DEFAULT_SUFFIX "")
if(NOT DEFINED PROYECTHOR_VERSION_SUFFIX)
    set(PROYECTHOR_VERSION_SUFFIX "${PROYECTHOR_DEFAULT_SUFFIX}")
endif()

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/src/Version.h.in"
    "${CMAKE_BINARY_DIR}/generated/Version.h"
)

find_package(nlohmann_json QUIET)
if(NOT nlohmann_json_FOUND)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/vendor/nlohmann/include/nlohmann/json.hpp")
        add_library(nlohmann_json INTERFACE)
        add_library(nlohmann_json::nlohmann_json ALIAS nlohmann_json)
        target_include_directories(nlohmann_json INTERFACE
            "${CMAKE_CURRENT_SOURCE_DIR}/src/vendor/nlohmann/include"
        )
        message(STATUS "nlohmann_json: usando cabecera incluida en src/vendor/nlohmann/include")
    else()
        include(FetchContent)
        FetchContent_Declare(
            json
            GIT_REPOSITORY https://github.com/nlohmann/json.git
            GIT_TAG v3.11.3
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(json)
    endif()
endif()

# ══════════════════════════════════════════════════════════════════════════════
#  Core de dominio (C++ puro, SIN Slint) + pruebas unitarias
#  Los módulos de src/core/domain/*.cpp solo dependen de la biblioteca estándar y
#  nlohmann_json. Las pruebas usan un mini runner propio (tests/ptest.h): sin
#  dependencias externas. OFF por defecto: no afecta al CI ni a Windows/macOS.
#
#  Ejecutar (directorio de build SEPARADO; PROYECTHOR_BUILD_SLINT=OFF evita compilar la app):
#    cmake -S . -B build-tests -DPROYECTHOR_BUILD_TESTS=ON -DPROYECTHOR_BUILD_SLINT=OFF -G Ninja \
#      && cmake --build build-tests && ctest --test-dir build-tests --output-on-failure
#  (Con solo -DPROYECTHOR_BUILD_TESTS=ON también funciona, pero compila además la app:
#   usa --target proyecthor_core_tests para construir únicamente las pruebas.)
#  Un caso concreto: build-tests/proyecthor_core_tests <subcadena-del-nombre>
# ══════════════════════════════════════════════════════════════════════════════
option(PROYECTHOR_BUILD_TESTS "Compilar ProyecThorCore (dominio en C++ puro) y sus pruebas unitarias" OFF)
if(PROYECTHOR_BUILD_TESTS)
    enable_testing()

    file(GLOB PROYECTHOR_CORE_DOMAIN_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/src/core/domain/*.cpp")
    add_library(ProyecThorCore STATIC ${PROYECTHOR_CORE_DOMAIN_SOURCES})
    target_include_directories(ProyecThorCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src/core/domain")
    target_compile_features(ProyecThorCore PUBLIC cxx_std_17)
    target_link_libraries(ProyecThorCore PUBLIC nlohmann_json::nlohmann_json)

    file(GLOB PROYECTHOR_TEST_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp")
    add_executable(proyecthor_core_tests ${PROYECTHOR_TEST_SOURCES})
    target_include_directories(proyecthor_core_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests")
    target_link_libraries(proyecthor_core_tests PRIVATE ProyecThorCore)
    add_test(NAME proyecthor_core_tests COMMAND proyecthor_core_tests)
endif()

# ── SDKs compartidos / usados por ProyecThor ──────────────────────────────────
# libmpv (MPV_SDK) y cpp-httplib (HTTPLIB_DIR) los usa el target ProyecThor.
# Las rutas de IMGUI/GLFW/GLEW de la antigua interfaz ImGui fueron eliminadas.
if(MPV_SDK_DIR)
    set(MPV_SDK "${MPV_SDK_DIR}")
elseif(PROYECTHOR_IS_WIN_ARM64 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/vendor/sdk/mpv-arm64")
    set(MPV_SDK "${CMAKE_CURRENT_SOURCE_DIR}/src/vendor/sdk/mpv-arm64")
else()
    set(MPV_SDK "${CMAKE_CURRENT_SOURCE_DIR}/src/vendor/sdk/mpv")
endif()
set(HTTPLIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/vendor/sdk")

if(WIN32)
    set(RESOURCE_FILE "src/resources.rc")
    if(MINGW)
        set(CMAKE_RC_FLAGS "-O coff --use-temp-file")
    endif()
else()
    set(RESOURCE_FILE "")
endif()

# ── Detección compartida de libmpv (usada por ProyecThor) ─────────────────────
if(WIN32)
    if(MSVC)
        set(MPV_WIN_LIB "${MPV_SDK}/lib/mpv.lib")
    else()
        set(MPV_WIN_LIB "${MPV_SDK}/lib/libmpv.dll.a")
    endif()
    if(NOT EXISTS "${MPV_WIN_LIB}")
        message(FATAL_ERROR
            "No se encontro libmpv en ${MPV_WIN_LIB}\n"
            "Verifica que el SDK de libmpv este en: ${MPV_SDK}"
        )
    endif()
    message(STATUS "libmpv encontrado (Windows): ${MPV_WIN_LIB}")
else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(MPV mpv)
    endif()
    if(MPV_FOUND)
        if(MPV_LINK_LIBRARIES)
            set(MPV_LINK_TARGET ${MPV_LINK_LIBRARIES})
        else()
            find_library(MPV_LIB_FALLBACK NAMES mpv libmpv PATHS ${MPV_LIBRARY_DIRS} /opt/homebrew/lib /opt/homebrew/opt/mpv/lib /usr/local/lib /usr/local/opt/mpv/lib)
            if(MPV_LIB_FALLBACK)
                set(MPV_LINK_TARGET "${MPV_LIB_FALLBACK}")
            else()
                set(MPV_LINK_TARGET ${MPV_LIBRARIES})
            endif()
        endif()
        if(NOT MPV_INCLUDE_DIRS)
            find_path(MPV_INC_FALLBACK
                NAMES mpv/client.h
                PATHS ${MPV_INCLUDEDIR} ${MPV_INCLUDE_DIRS} /opt/homebrew/include /opt/homebrew/opt/mpv/include /usr/local/include /usr/local/opt/mpv/include /usr/include
            )
            if(MPV_INC_FALLBACK)
                set(MPV_INCLUDE_DIRS "${MPV_INC_FALLBACK}")
            endif()
        endif()
        message(STATUS "libmpv encontrado via pkg-config (${MPV_VERSION}): inc=${MPV_INCLUDE_DIRS} lib=${MPV_LINK_TARGET}")
    else()
        find_library(MPV_LIB_UNIX NAMES mpv libmpv PATHS /opt/homebrew/lib /opt/homebrew/opt/mpv/lib /usr/local/lib /usr/local/opt/mpv/lib REQUIRED)
        find_path(MPV_INC_UNIX NAMES mpv/client.h PATHS /opt/homebrew/include /opt/homebrew/opt/mpv/include /usr/local/include /usr/local/opt/mpv/include REQUIRED)
        message(STATUS "libmpv encontrado (Unix/macOS): ${MPV_LIB_UNIX}")
        set(MPV_INCLUDE_DIRS "${MPV_INC_UNIX}")
        set(MPV_LINK_TARGET "${MPV_LIB_UNIX}")
    endif()
    if(APPLE)
        find_path(MPV_INC_MAC NAMES mpv/client.h PATHS ${MPV_INCLUDEDIR} ${MPV_INCLUDE_DIRS} /opt/homebrew/include /opt/homebrew/opt/mpv/include /usr/local/include /usr/local/opt/mpv/include REQUIRED)
        list(APPEND MPV_INCLUDE_DIRS "${MPV_INC_MAC}")
        list(REMOVE_DUPLICATES MPV_INCLUDE_DIRS)
        if(NOT EXISTS "${MPV_LINK_TARGET}")
            find_library(MPV_LIB_MAC NAMES mpv libmpv PATHS ${MPV_LIBRARY_DIRS} /opt/homebrew/lib /opt/homebrew/opt/mpv/lib /usr/local/lib /usr/local/opt/mpv/lib REQUIRED)
            set(MPV_LINK_TARGET "${MPV_LIB_MAC}")
        endif()
    endif()
endif()

# ══════════════════════════════════════════════════════════════════════════════
#  Interfaz clásica ImGui — ELIMINADA PERMANENTEMENTE
#  Toda la lógica de compilación legacy (globs de fuentes, ImGui, GLFW/GLEW,
#  PDFium/WebView2), instalación y empaquetado antiguo fue retirada.
#  Solo queda el target principal ProyecThor, más abajo.
# ══════════════════════════════════════════════════════════════════════════════

if(UNIX AND NOT APPLE AND NOT DEFINED PROYECTHOR_INSTALL_DIR)
    include(GNUInstallDirs)
    set(PROYECTHOR_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/proyecthor")
endif()

# ══════════════════════════════════════════════════════════════════════════════
#  ProyecThor — Interfaz Moderna (Slint + libmpv, Dark Glass)
#  Soporte nativo: Linux x86_64, Windows x64 / ARM64, macOS Apple Silicon & Intel
# ══════════════════════════════════════════════════════════════════════════════
if(PROYECTHOR_BUILD_SLINT)
    set(SLINT_SDK_LINUX "${CMAKE_CURRENT_SOURCE_DIR}/src/vendor/sdk/slint-linux")
    set(SLINT_SDK_MACOS "${CMAKE_CURRENT_SOURCE_DIR}/src/vendor/sdk/slint-macos")
    if(PROYECTHOR_IS_WIN_ARM64 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/vendor/sdk/slint-win-arm64")
        set(SLINT_SDK_WIN "${CMAKE_CURRENT_SOURCE_DIR}/src/vendor/sdk/slint-win-arm64")
    else()
        set(SLINT_SDK_WIN "${CMAKE_CURRENT_SOURCE_DIR}/src/vendor/sdk/slint-win")
    endif()

    set(_pt_slint_search_paths "")
    if(SLINT_SDK_DIR)
        list(APPEND _pt_slint_search_paths "${SLINT_SDK_DIR}")
    endif()
    if(APPLE)
        list(APPEND _pt_slint_search_paths "${SLINT_SDK_MACOS}")
    elseif(WIN32)
        list(APPEND _pt_slint_search_paths "${SLINT_SDK_WIN}")
    else()
        list(APPEND _pt_slint_search_paths "${SLINT_SDK_LINUX}")
    endif()

    # Cross-compilación a Windows desde Linux/macOS: usar el slint-compiler nativo del host
    if(WIN32 AND NOT CMAKE_HOST_WIN32 AND NOT SLINT_COMPILER)
        if(EXISTS "${SLINT_SDK_LINUX}/bin/slint-compiler")
            set(SLINT_COMPILER "${SLINT_SDK_LINUX}/bin/slint-compiler" CACHE STRING "Host slint-compiler for cross-compilation" FORCE)
        elseif(EXISTS "${SLINT_SDK_MACOS}/bin/slint-compiler")
            set(SLINT_COMPILER "${SLINT_SDK_MACOS}/bin/slint-compiler" CACHE STRING "Host slint-compiler for cross-compilation" FORCE)
        endif()
    endif()

    find_package(Slint QUIET PATHS ${_pt_slint_search_paths} NO_CMAKE_FIND_ROOT_PATH)
    if(NOT Slint_FOUND AND PROYECTHOR_FETCH_SLINT)
        message(STATUS "Slint C++ SDK precompilado no encontrado — compilando Slint v1.19.0 desde fuente (FetchContent)...")
        if(APPLE OR PROYECTHOR_IS_WIN_ARM64)
            # Habilitar Skia garantiza Metal (CAMetalLayer) nativo en macOS y Direct3D en Windows ARM64
            set(SLINT_FEATURE_RENDERER_SKIA ON CACHE BOOL "Enable Skia renderer (Metal on macOS / D3D on Windows)" FORCE)
        endif()
        include(FetchContent)
        FetchContent_Declare(
            Slint
            GIT_REPOSITORY https://github.com/slint-ui/slint.git
            GIT_TAG        v1.19.0
            GIT_SHALLOW    TRUE
            SOURCE_SUBDIR  api/cpp
        )
        FetchContent_MakeAvailable(Slint)
        set(Slint_FOUND TRUE)
    endif()

    if(Slint_FOUND)
        message(STATUS "Slint C++ SDK encontrado (${Slint_VERSION}): habilitando target ProyecThor")

        # Biblioteca estática dedicada para el código C++ autogenerado por Slint:
        # - Divide main_window.slint (~228k líneas / 22 MB) en 12 unidades paralelas (evita cuelgues de 15+ min en MSVC).
        # - Embebe los recursos SVG (@image-url) dentro del ejecutable para que funcionen en cualquier PC.
        # - Usa /O1 /Ob1 /bigobj en MSVC y -O1 en GCC/Clang para el pegamento generado por Slint
        #   (el motor gráfico/layout ya corre en Release dentro de slint_cpp.dll / libslint_cpp.so / libslint_cpp.dylib).
        add_library(ProyecThorUI STATIC)
        set_target_properties(ProyecThorUI PROPERTIES
            CXX_STANDARD 20
            CXX_STANDARD_REQUIRED ON
            SLINT_EMBED_RESOURCES "embed-files"
            # ── Traducciones (i18n) ──────────────────────────────────────
            # Las cadenas marcadas con @tr("...") en los .slint se traducen
            # con archivos gettext .po bajo translations/<lang>/LC_MESSAGES/
            # proyecthor.po. Se empaquetan dentro del binario (bundle) y se
            # eligen en runtime con slint::select_bundled_translation(...).
            # El idioma fuente (msgid) es español. Agregar un idioma nuevo =
            # crear translations/<lang>/LC_MESSAGES/proyecthor.po, sin tocar C++.
            SLINT_TRANSLATION_DOMAIN "proyecthor"
            SLINT_BUNDLE_TRANSLATIONS "${CMAKE_CURRENT_SOURCE_DIR}/translations"
            # Las cadenas @tr del .po no llevan msgctxt; sin esta opción Slint
            # usa el nombre del componente como contexto y no encuentra ninguna
            # traducción (todas quedarían sin traducir).
            SLINT_NO_DEFAULT_TRANSLATION_CONTEXT ON
        )
        slint_target_sources(ProyecThorUI src/ui_slint/ui/main_window.slint COMPILATION_UNITS 12 EDITION 1.18)
        target_link_libraries(ProyecThorUI PUBLIC Slint::Slint)
        # Cada unidad generada por Slint ocupa ~3,5 GB con GCC (~1,5 GB con Clang). Sin límite,
        # Ninja lanza una por hilo y agota la RAM: se permite una por cada 7 GB de memoria física.
        cmake_host_system_information(RESULT _pt_ram_mib QUERY TOTAL_PHYSICAL_MEMORY)
        math(EXPR _pt_ui_jobs "(${_pt_ram_mib} + 1024) / 7168")
        if(_pt_ui_jobs LESS 1)
            set(_pt_ui_jobs 1)
        endif()
        set(PROYECTHOR_UI_JOBS ${_pt_ui_jobs} CACHE STRING "Unidades de UI compiladas en paralelo (solo Ninja)")
        set_property(GLOBAL APPEND PROPERTY JOB_POOLS proyecthor_ui=${PROYECTHOR_UI_JOBS})
        set_property(TARGET ProyecThorUI PROPERTY JOB_POOL_COMPILE proyecthor_ui)
        if(MSVC)
            # /O1 /Ob1: optimiza el código generado (con /Od la interfaz iba sin inlining y se
            # notaba lenta al abrir secciones); /Ob1 limita el inlining para que compile rápido.
            target_compile_options(ProyecThorUI PRIVATE /O1 /Ob1 /bigobj /wd4244 /wd4267 /wd4305)
        elseif(MINGW)
            target_compile_options(ProyecThorUI PRIVATE -O1 -Wa,-mbig-obj)
        else()
            target_compile_options(ProyecThorUI PRIVATE -O1)
        endif()

        if(WIN32)
            add_executable(ProyecThor WIN32
                src/ui_slint/main_slint.cpp
                src/ui_slint/SlintApp.cpp
                src/ui_slint/SlintVideoPlayer.cpp
                src/ui_slint/SlintWebEngine.cpp
                src/ui_slint/SlintMobileServer.cpp
                src/ui_slint/SlintMobileApi.cpp
                src/ui_slint/MonitorInfo.cpp
                src/ui_slint/Shortcuts.cpp
                src/ui_slint/SlintAppBibleExtras.cpp
                src/core/Tts.cpp
                src/ui_slint/UpdateInstaller.cpp
                src/core/io/BibleXmlIO.cpp
                src/core/BibleSearch.cpp
                src/core/SongTextCleaner.cpp
                src/core/io/BibleEdits.cpp
                src/core/NetworkStreamServer.cpp
                src/core/FrameEncodeWorker.cpp
                src/core/ChatMessageStore.cpp
                src/core/OSCSender.cpp
                src/core/SmartTvCaster.cpp
                src/core/domain/LyricsSync.cpp
                src/core/domain/LyricsMatch.cpp
                src/core/domain/AudioFollow.cpp
                src/core/LiveListener.cpp
                src/core/VoiceListener.cpp
                src/ui_slint/SlintAppAutoSongs.cpp
                src/core/domain/Naming.cpp
                src/core/domain/OverlayDocument.cpp
                src/core/domain/ScreenRegistry.cpp
                src/core/domain/ScreenSettings.cpp
                src/core/domain/ServiceQueue.cpp
                src/core/domain/SongBlocks.cpp
                src/core/domain/StyleStore.cpp
                src/core/domain/TextStyle.cpp
                src/vendor/qrcodegen/qrcodegen.cpp
                src/vendor/stb/stb_image_write_impl.cpp
                src/vendor/stb/stb_image_impl.cpp
                ${RESOURCE_FILE}
            )
        else()
            add_executable(ProyecThor
                src/ui_slint/main_slint.cpp
                src/ui_slint/SlintApp.cpp
                src/ui_slint/SlintVideoPlayer.cpp
                src/ui_slint/SlintWebEngine.cpp
                src/ui_slint/SlintMobileServer.cpp
                src/ui_slint/SlintMobileApi.cpp
                src/ui_slint/MonitorInfo.cpp
                src/ui_slint/Shortcuts.cpp
                src/ui_slint/SlintAppBibleExtras.cpp
                src/core/Tts.cpp
                src/ui_slint/UpdateInstaller.cpp
                src/core/io/BibleXmlIO.cpp
                src/core/BibleSearch.cpp
                src/core/SongTextCleaner.cpp
                src/core/io/BibleEdits.cpp
                src/core/NetworkStreamServer.cpp
                src/core/FrameEncodeWorker.cpp
                src/core/ChatMessageStore.cpp
                src/core/OSCSender.cpp
                src/core/SmartTvCaster.cpp
                src/core/domain/LyricsSync.cpp
                src/core/domain/LyricsMatch.cpp
                src/core/domain/AudioFollow.cpp
                src/core/LiveListener.cpp
                src/core/VoiceListener.cpp
                src/ui_slint/SlintAppAutoSongs.cpp
                src/core/domain/Naming.cpp
                src/core/domain/OverlayDocument.cpp
                src/core/domain/ScreenRegistry.cpp
                src/core/domain/ScreenSettings.cpp
                src/core/domain/ServiceQueue.cpp
                src/core/domain/SongBlocks.cpp
                src/core/domain/StyleStore.cpp
                src/core/domain/TextStyle.cpp
                src/vendor/qrcodegen/qrcodegen.cpp
                src/vendor/stb/stb_image_write_impl.cpp
                src/vendor/stb/stb_image_impl.cpp
            )
        endif()

        set_target_properties(ProyecThor PROPERTIES
            CXX_STANDARD 20
            CXX_STANDARD_REQUIRED ON
        )
        target_compile_definitions(ProyecThor PRIVATE CPPHTTPLIB_NO_EXCEPTIONS)
        if(MSVC)
            target_compile_options(ProyecThor PRIVATE /bigobj)
        elseif(MINGW)
            target_compile_options(ProyecThor PRIVATE -Wa,-mbig-obj)
        endif()

        target_include_directories(ProyecThor PRIVATE
            "${CMAKE_BINARY_DIR}/generated"
            "${CMAKE_CURRENT_SOURCE_DIR}/src"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/core"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/core/io"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/ui/views/biblia"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/ui_slint"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/vendor/qrcodegen"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/vendor/stb"
            "${HTTPLIB_DIR}"
        )

        target_link_libraries(ProyecThor PRIVATE
            ProyecThorUI
            Slint::Slint
            nlohmann_json::nlohmann_json
        )

        if(WIN32)
            target_compile_definitions(ProyecThor PRIVATE
                NOMINMAX
                WIN32_LEAN_AND_MEAN
            )
            target_include_directories(ProyecThor PRIVATE "${MPV_SDK}/include")
            target_link_libraries(ProyecThor PRIVATE "${MPV_WIN_LIB}" shell32 ws2_32 iphlpapi comdlg32 ole32)
            if(MSVC)
                target_link_options(ProyecThor PRIVATE "/ENTRY:mainCRTStartup")
            elseif(MINGW)
                target_link_options(ProyecThor PRIVATE -static-libgcc -static-libstdc++)
                target_link_libraries(ProyecThor PRIVATE -Wl,-Bstatic,--whole-archive winpthread -Wl,--no-whole-archive,-Bdynamic)
            endif()
            set(SLINT_WIN_DLL "")
            foreach(_d "${SLINT_SDK_DIR}" "${SLINT_SDK_WIN}")
                if(_d AND NOT SLINT_WIN_DLL)
                    if(EXISTS "${_d}/bin/slint_cpp.dll")
                        set(SLINT_WIN_DLL "${_d}/bin/slint_cpp.dll")
                    elseif(EXISTS "${_d}/lib/slint_cpp.dll")
                        set(SLINT_WIN_DLL "${_d}/lib/slint_cpp.dll")
                    endif()
                endif()
            endforeach()
            if(SLINT_WIN_DLL)
                add_custom_command(TARGET ProyecThor POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${SLINT_WIN_DLL}"
                        "$<TARGET_FILE_DIR:ProyecThor>"
                    COMMENT "Copiando slint_cpp.dll al directorio de salida"
                )
            endif()
            if(EXISTS "${MPV_SDK}/libmpv-2.dll")
                add_custom_command(TARGET ProyecThor POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${MPV_SDK}/libmpv-2.dll"
                        "$<TARGET_FILE_DIR:ProyecThor>"
                    COMMENT "Copiando libmpv-2.dll al directorio de salida"
                )
            endif()
            if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/extrabuild")
                add_custom_command(TARGET ProyecThor POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_directory
                        "${CMAKE_CURRENT_SOURCE_DIR}/extrabuild"
                        "$<TARGET_FILE_DIR:ProyecThor>"
                    COMMENT "Copiando extrabuild/ al directorio de salida de ProyecThor"
                )
            endif()
        elseif(APPLE)
            if(MPV_INCLUDE_DIRS)
                target_include_directories(ProyecThor PRIVATE ${MPV_INCLUDE_DIRS})
            endif()
            target_link_libraries(ProyecThor PRIVATE
                ${MPV_LINK_TARGET}
                pthread
                dl
            )
            set_target_properties(ProyecThor PROPERTIES
                INSTALL_RPATH "@executable_path;@executable_path/../Frameworks"
                BUILD_RPATH "@executable_path;@executable_path/../Frameworks"
                BUILD_WITH_INSTALL_RPATH TRUE
                SKIP_BUILD_RPATH FALSE
            )
            set(SLINT_MACOS_DYLIB "")
            foreach(_d "${SLINT_SDK_DIR}" "${SLINT_SDK_MACOS}")
                if(_d AND NOT SLINT_MACOS_DYLIB AND EXISTS "${_d}/lib/libslint_cpp.dylib")
                    set(SLINT_MACOS_DYLIB "${_d}/lib/libslint_cpp.dylib")
                endif()
            endforeach()
            if(SLINT_MACOS_DYLIB)
                add_custom_command(TARGET ProyecThor POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${SLINT_MACOS_DYLIB}"
                        "$<TARGET_FILE_DIR:ProyecThor>"
                    COMMENT "Copiando libslint_cpp.dylib al directorio de salida"
                )
            endif()
        else()
            if(MPV_INCLUDE_DIRS)
                target_include_directories(ProyecThor PRIVATE ${MPV_INCLUDE_DIRS})
            endif()
            target_link_libraries(ProyecThor PRIVATE
                ${MPV_LINK_TARGET}
                pthread
                dl
            )
            set_target_properties(ProyecThor PROPERTIES
                INSTALL_RPATH "$ORIGIN"
                BUILD_WITH_INSTALL_RPATH TRUE
                SKIP_BUILD_RPATH FALSE
            )
            if(EXISTS "${SLINT_SDK_LINUX}/lib/libslint_cpp.so")
                add_custom_command(TARGET ProyecThor POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${SLINT_SDK_LINUX}/lib/libslint_cpp.so"
                        "$<TARGET_FILE_DIR:ProyecThor>"
                    COMMENT "Copiando libslint_cpp.so al directorio de salida"
                )
                install(FILES "${SLINT_SDK_LINUX}/lib/libslint_cpp.so"
                    DESTINATION ${PROYECTHOR_INSTALL_DIR}
                )
            endif()
            install(TARGETS ProyecThor
                RUNTIME DESTINATION ${PROYECTHOR_INSTALL_DIR}
            )
        endif()

        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets")
            add_custom_command(TARGET ProyecThor POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${CMAKE_CURRENT_SOURCE_DIR}/assets"
                    "$<TARGET_FILE_DIR:ProyecThor>"
                COMMENT "Copiando assets/ al directorio de salida de ProyecThor"
            )
        endif()
    else()
        message(STATUS "Slint C++ SDK no encontrado — omitiendo target ProyecThor (usa -DPROYECTHOR_FETCH_SLINT=ON para compilar desde fuente)")
    endif()
endif()
