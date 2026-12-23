#pragma once
#include "SongTextCleaner.h"

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <memory>
#include <string>
#include <unordered_map>
#include <set>
#include <thread>
#include <unordered_set>
#include <vector>

#include "main_window.h"
#include "SlintVideoPlayer.h"
#include "core/domain/LyricsSync.h"
#include "SlintWebEngine.h"
#include "SlintMobileServer.h"
#include "SlintBibleRemote.h"
#include "MonitorInfo.h"
#include "Shortcuts.h"
#include "UpdateInstaller.h"
#include "NetworkStreamServer.h"
#include "FrameEncodeWorker.h"
#include "SmartTvCaster.h"
#include "ChatMessageStore.h"
#include "BibleTypes.h"
#include "BibleSearch.h"
#include "domain/ServiceQueue.h"
#include "domain/ScreenRegistry.h"
#include "domain/StyleStore.h"
#include <map>
#include <functional>

namespace ProyecThor::SlintUI {

class SlintApp {
public:
    SlintApp();
    ~SlintApp();

    int Run();

    static std::string FoldKey(const std::string& s);          // minúsculas y sin acentos

private:
    struct MediaEntry {
        std::string title;
        std::string subtitle;
        std::string author;
        std::string path;
        bool        isVideo    = false;
        bool        isAudio    = false;
        bool        isImage    = false;
        bool        isOverlay  = false;
        bool        isCustomOverlay = false;
        int         customOverlayIdx = -1;
        bool        isDocument = false;
        bool        isWeb      = false;
        std::string webUrl;
        // Cachés rellenadas al escanear (se invalidan re-escaneando: guardar/editar/borrar
        // canción hace m_CachedTabEntries.erase(0)). Evitan releer/stat del disco al buscar.
        int64_t     mtime = -1;                   // last_write_time; -1 = desconocido
        bool        stanzasCached = false;        // solo canciones
        std::vector<std::string> lowerStanzas;    // estrofas en minúsculas (búsqueda)
    };

    struct SavedPad {
        bool        assigned = false;
        std::string name;
        std::string text;
        std::string ref;
        std::string bgPath;
        bool        bgIsImage = false;
        bool        bgIsVideo = false;
        float       textSize  = 60.0f;
        int         textAlign = 1;
        int         textValign = 1;
        int         textColorIdx = 0;
    };

    // Parámetros de estilo de texto: tipo del dominio (src/core/domain/TextStyle.h), sin Slint.
    // El alias conserva los nombres usados en SlintApp; la lista de estilos guardados vive en m_StyleStore.
    using SavedTextStyle = proyecthor::core::TextStyle;

    struct SongPlaylist {
        std::string              name;
        std::vector<std::string> songPaths;
    };

    // Un elemento dentro de un overlay (compositor tipo canvas).
    // type: 0=Texto, 1=Imagen PNG, 2=Reloj/Timer
    struct OverlayElement {
        int         type = 0;
        // Geometría normalizada (0..1) sobre el lienzo 16:9. w/h: ancho/alto de la caja.
        float       x = 0.5f, y = 0.5f, w = 0.3f, h = 0.12f;
        // Texto
        std::string text;
        float       fontSize = 48.0f;   // px @ 1080p
        uint8_t     textR = 255, textG = 255, textB = 255;
        int         align = 1;          // 0=izq,1=centro,2=der
        bool        bold = true;
        // Imagen
        std::string imagePath;
        float       opacity = 1.0f;
        int         imageFit = 0;       // 0=contener, 1=cubrir, 2=estirar
        bool        locked = false;     // bloqueado en el editor
        // Reloj/Timer (reusa semántica de CustomOverlayConfig)
        int         clockMode  = 0;
        int         timeFormat = 0;
        int         initialSec = 300;
        int         currentSec = 300;
        bool        timerRunning = false;
    };

    struct CustomOverlayConfig {
        std::string id;
        std::string path;
        std::string name         = "Reloj en Vivo";
        bool        showClock    = true;
        int         clockMode    = 0;     // 0=Hora en Vivo, 1=En Retroceso (↓), 2=Hacia Arriba (↑)
        int         timeFormat   = 0;     // 0=HH:MM:SS, 1=HH:MM, 2=hh:mm AM/PM, 3=hh:mm:ss AM/PM, 4=MM:SS
        int         initialSec   = 300;   // Duración inicial para retroceso (seg)
        int         currentSec   = 300;   // Contador activo (seg)
        bool        timerRunning = false;

        std::string titleText;
        std::string subText;

        uint8_t     textR = 255, textG = 255, textB = 255;
        uint8_t     bgR   = 9,   bgG   = 9,   bgB   = 11;
        float       bgOpacity    = 0.82f;
        bool        showBorder   = true;
        uint8_t     borderR = 56, borderG = 189, borderB = 248;
        float       fontSize     = 42.0f;
        float       borderRadius = 12.0f;
        float       boxPadding   = 16.0f;
        float       minBoxWidth  = 0.0f;
        int         posPreset    = 3;     // 0=Centro, 1=Sup-Izq, 2=Sup-Cen, 3=Sup-Der, 4=Inf-Izq, 5=Inf-Cen, 6=Inf-Der, 7=Custom
        float       posX         = 0.85f;
        float       posY         = 0.10f;

        // Compositor tipo canvas: lista de elementos. Vacío = overlay clásico (reloj/título/sub).
        std::vector<OverlayElement> elements;
    };

    struct ScreenOutputState {
        // Solo PRESENTACIÓN/render. La lógica (existencia, nombre, rol, destino, inspección, estilo
        // propio/asignado) vive en m_Registry (core::ScreenRegistry); `id` es el id ESTABLE del registro
        // (0=Público, 1=LAN, 2=Stage, >=3=sala). Invariante: m_Screens[i].id == m_Registry.screens()[i].id.
        int         id = 0;

        std::string rawText;
        std::string rawRef;
        std::string displayText;
        std::string displayRef;
        bool        isBible = false;

        std::string  bgName = "Sin fondo";
        std::string  bgPath;
        bool         hasBgImage = false;
        bool         bgIsStatic = false;
        bool         bgIsVideo  = false;
        slint::Image bgImage;
        slint::Image bgThumb;
        bool         hasBgThumb = false;
        slint::Color bgSolidColor = slint::Color::from_rgb_uint8(3, 3, 4);
        float        bgSolidRgb[3] = { 0.0f, 0.0f, 0.0f };

        std::string  overlayName = "Sin overlay";
        std::string  overlayPath;
        bool         hasOverlayImage = false;
        slint::Image overlayImage;
        slint::Image overlayThumb;
        bool         hasOverlayThumb = false;
        bool         overlayAboveText = false; // z-order: PNG overlay por encima de las letras

        bool                hasCustomOverlay = false;
        CustomOverlayConfig customOverlay;
        std::string         alertText;
    };

    void InitAssetsAndSplash();
    void FinishSplash();
    bool RunBibleMultiRef(const std::string& query);
    void ApplyBibleHits(std::vector<ProyecThor::Bible::WordHit> hits, int total, bool wordMode, bool selectAll);
    void RunBibleStress();  // PROYECTHOR_PERF=2: estrés de Biblias
    void RunPerfProbe();   // PROYECTHOR_PERF=1: mide el cambio de sección y sale
    void BindCallbacks();
    void LoadTabData(int tab);
    void RefreshLibraryModel();
    void SelectLibraryItem(int index);
    void ProjectSlide(int index);
    void ClearText();
    void ClearBackground();
    void ClearOverlay();
    void ClearAll();

    void SyncProjectorStyle();
    void ScanSystemFonts();
    void RefreshFontPickerModel(const std::string& filter);
    std::string ResolveFontPreset(int presetIdx) const;
    void SyncStageNextSlide();
    void ToggleAudienceWindow();
    void ToggleStageWindow();
    void ToggleFreeze();
    void ResyncProjectorFromLive();
    void ApplyScalingMode(int mode);
    void ApplyOutputResolution(int preset);
    void ApplyTargetFps(int fps);
    // Aplica el idioma de la interfaz (código "es"/"en"/...): selecciona la
    // traducción empaquetada con Slint. Normaliza códigos desconocidos a "es".
    void ApplyUiLanguage(const std::string& code);
    void ApplyGpuAndUpscalerConfig();
    void ApplyLowSpecPreset();
    void PurgeMemoryCaches();
    void DeliverVideoFrameToOutputs();
    void DetectGpuCapabilitiesAsync();
    void GetOutputResolution(int& outW, int& outH) const;
    bool RenderScaledStaticImage(const std::string& path, slint::Image& outImg);
    void ReapplyCurrentStaticImage();
    void UpdatePlayerRenderSize();
    void ScanAllLibrariesManual();
    // Solo lee la caché (disco/RAM). Si falta, encola la extracción en un hilo y devuelve false.
    bool ExtractMusicCoverArt(const std::string& audioPath, slint::Image& outImg);
    void QueueMusicCover(const std::string& audioPath);
    void OnMusicCoverReady(const std::string& audioPath);
    void CreateBgSubfolder(const std::string& folderName);
    void RebuildSlideGridRows();
    void SelectTextColor(int colorIdx);
    void SetTextColorRGB(uint8_t r, uint8_t g, uint8_t b);
    void SelectIndexColor(int colorIdx);
    void SetIndexColorRGB(uint8_t r, uint8_t g, uint8_t b);
    void SyncAlertConfig();
    void OpenNewStyleEditor();
    void OpenEditStyleEditor(int idx);
    void SaveStyleEditor(const std::string& name);
    void CancelStyleEditor();
    void DuplicateCustomStyle(int idx);
    void LoadCustomStyle(int idx);
    void DeleteCustomStyle(int idx);
    void SelectStyleTarget(int targetMode);
    void SetScreenOwnStyle(int screenIdx, bool enabled);
    void ApplyCustomStyleToScreen(int styleIdx, int screenIdx);
    void ApplyStyleToProjector(const SavedTextStyle& st);
    void SyncLanStyleProperties();
    void SetScreenLiveText(ScreenOutputState& sc, const std::string& rawText, const std::string& rawRef, bool isBible);
    std::string ResolveStyleFontName(const SavedTextStyle& st, bool indexBox = false) const;
    std::string ResolveFontFilePath(const std::string& family) const;
    std::string GetStyleTargetShortLabel(int targetMode) const;
    void RefreshSavedStylesModel();
    void LoadThemeFilesFromDisk();
    void SaveThemeFileToDisk(const SavedTextStyle& st);
    // Lee/escribe los estilos de pantalla en settings_slint.json (formato histórico + "screenRegistry").
    void LoadScreenStylesFromJson(const nlohmann::json& j);
    void SaveScreenStylesToJson(nlohmann::json& j) const;
    SavedTextStyle CaptureCurrentStyleFromUI(const std::string& name) const;
    void ApplyStyleStructToUI(const SavedTextStyle& st);

    // Bible Fullscreen helpers
    void RefreshBibleBooks(const std::string& bookFilter = "");
    void SelectBibleBook(int filteredBookIdx);
    void OnBibleSearchEdited(const std::string& query);
    void SearchBible(const std::string& query);
    void AddCurrentVerseToFavorites();
    void PushBibleHistory(const std::string& badge, const std::string& body, const std::string& ref);
    // Buscador de citas (autocompletado) y buscador de palabras
    void UpdateBibleSuggestions(const ProyecThor::Bible::ReferenceQuery& rq);
    void AcceptBibleSuggestion(int idx);
    void RunBibleWordSearch(const std::string& query);
    void OpenBibleWordHit(int idx, bool project);
    // Navega a libro/capítulo/versículo (1-based; verse <= 0 = ninguno). part = trozo
    // del versículo cuando el texto se divide en varias diapositivas.
    void NavigateBibleTo(int bookIdx, int chapter, int verse, int part = 0);
    void ProjectBibleRange(int bookIdx, int chapter, int verseStart, int verseEnd);
    // Selección múltiple de versículos (capítulo abierto) y proyección paginada.
    void SetBibleSelection(std::vector<int> verses, bool explicitSel);
    void BibleSelectClick(int slideIdx, bool shift, bool ctrl);
    void BibleExtendSelection(int delta);
    std::string BibleSelectionLabel() const;
    std::string BibleVersesText(int bookIdx, int chapter, const std::vector<int>& verses) const;
    void ProjectBibleVerses(int bookIdx, int chapter, const std::vector<int>& verses);
    bool ProjectBibleQuery(int bookIdx, const ProyecThor::Bible::ReferenceQuery& rq);
    void ShowBiblePage(int pageIdx);
    bool StepBiblePage(int delta);
    void QueueBibleSelection();
    void FavoriteBibleSelection();
    void BibleChapterStep(int delta);
    void UpdateBibleWordSelection();
    void QueueBibleWordSelection();
    void RefreshLiveBibleText();
    void UpdateBibleLiveIndex();
    // Edición de versículos (correcciones guardadas en <bibles>/edits/*.json)
    void OpenBibleVerseEditor(int slideIdx);
    void SaveBibleVerseEdit(const std::string& newText, bool restoreOriginal);

    // Media Preview & Video Queue (MonitorQueueEngine parity)
    void ProjectSelectedMedia();
    void AddSelectedToVideoQueue();
    void ToggleVideoQueuePlay();
    void PrevVideoQueueItem();
    void NextVideoQueueItem();
    void PlayVideoQueueIndex(int idx);
    void MoveVideoQueueItem(int from, int to);
    void RemoveVideoQueueItem(int idx);
    void ClearVideoQueue();
    void RefreshVideoQueueModel();
    void ApplyShaders();
    void ResetShaders();
    void ApplyEqualizer();
    void ApplyEqPreset(int presetIdx);
    void TriggerSlideTransition();
    void SelectTransitionPreset(int presetIdx);
    void ReplayTransitionPreview();
    void SyncTilesState();
    static std::string ToUpperUtf8(const std::string& s);

    // Song Editor & Playlists
    void OpenNewSongEditor();
    void OpenEditSongEditor();
    void SaveEditedSong(const std::string& title, const std::string& author, const std::string& body);
    static void ReadSongMeta(const std::string& songPath, std::string& outTitle, std::string& outAuthor);
    static void WriteSongMeta(const std::string& songPath, const std::string& title, const std::string& author);

    // Music Player (Tab 9 - independent audio grid + user scan folders)
    void ScanMusicTracks();
    void PlayMusicTrack(int idx);
    void RefreshMusicModel();
    void RebuildMusicGridRows();
    void BrowseMusicFolderAsync();
    void AddMusicScanFolder(const std::string& folderPath);
    void RemoveMusicScanFolder(int idx);
    void RefreshMusicScanFoldersModel();

    // Custom scan folders for new categories (Letras/Multimedia/Backgrounds).
    // A single generic implementation keyed by category avoids duplicating the
    // music logic four times. The per-category methods below are thin wrappers
    // used directly by the Slint callbacks.
    enum class ScanFolderCategory { Song, Media, Background };
    void AddScanFolder(ScanFolderCategory cat, const std::string& folderPath);
    void RemoveScanFolder(ScanFolderCategory cat, int idx);
    void RefreshScanFoldersModel(ScanFolderCategory cat);
    void BrowseScanFolderAsync(ScanFolderCategory cat);
    void ApplyScanFolderChange(ScanFolderCategory cat);
    static const char* ScanFolderCategoryLabel(ScanFolderCategory cat);

    void AddSongScanFolder(const std::string& folderPath)  { AddScanFolder(ScanFolderCategory::Song, folderPath); }
    void RemoveSongScanFolder(int idx)                     { RemoveScanFolder(ScanFolderCategory::Song, idx); }
    void RefreshSongScanFoldersModel()                     { RefreshScanFoldersModel(ScanFolderCategory::Song); }
    void BrowseSongFolderAsync()                           { BrowseScanFolderAsync(ScanFolderCategory::Song); }

    void AddMediaScanFolder(const std::string& folderPath) { AddScanFolder(ScanFolderCategory::Media, folderPath); }
    void RemoveMediaScanFolder(int idx)                    { RemoveScanFolder(ScanFolderCategory::Media, idx); }
    void RefreshMediaScanFoldersModel()                    { RefreshScanFoldersModel(ScanFolderCategory::Media); }
    void BrowseMediaFolderAsync()                          { BrowseScanFolderAsync(ScanFolderCategory::Media); }

    void AddBgScanFolder(const std::string& folderPath)    { AddScanFolder(ScanFolderCategory::Background, folderPath); }
    void RemoveBgScanFolder(int idx)                       { RemoveScanFolder(ScanFolderCategory::Background, idx); }
    void RefreshBgScanFoldersModel()                       { RefreshScanFoldersModel(ScanFolderCategory::Background); }
    void BrowseBgFolderAsync()                             { BrowseScanFolderAsync(ScanFolderCategory::Background); }
    void ExtractMusicWaveformAsync(const std::string& audioPath);
    void UpdateMusicWaveformAndDynamicEq();
    void ApplyMusicEqualizer(bool force = true);
    void ApplyMusicEqPreset(int presetIdx);

    // Library Hub (Tab 13 - main unified landing view / Dashboard Opción A)
    void RefreshLibraryHub();
    void HubApplyFilter(int filter);
    void HubSetSearch(const std::string& q);
    void LoadHubFavorites();
    void SaveHubFavorites();
    bool IsHubFavorite(int kind, const std::string& path) const;
    void ToggleHubFavorite(int kind, const std::string& path);
    void HandleItemOpenFromHub(int kind, const std::string& path);

    // Multi-Screen / Multi-Room Matrix & Photoshop-Style Real Active Layers
    void InitMultiScreens();
    bool IsScreenTargeted(int screenIdx) const;

    // ── Frontera índice ↔ id estable del registro (m_Screens se indexa por posición) ──
    // Invariante: m_Screens y m_Registry.screens() tienen el MISMO orden y tamaño (SyncScreensToRegistry).
    int  ScreenIdAt(int index) const { return m_Registry.idAt(index); }
    int  ScreenIndexOf(int id) const { return m_Registry.indexOf(id); }
    // Estado lógico de la pantalla en la posición `index` / de la salida `sc` (nunca nullptr si hay pantallas).
    const proyecthor::core::ScreenState& ScreenLogic(int index) const { return m_Registry.screens()[static_cast<size_t>(index)]; }
    const proyecthor::core::ScreenState& ScreenLogic(const ScreenOutputState& sc) const { return *m_Registry.find(sc.id); }
    const SavedTextStyle& StyleOf(int index) const { return ScreenLogic(index).style; }
    const SavedTextStyle& StyleOf(const ScreenOutputState& sc) const { return ScreenLogic(sc).style; }
    SavedTextStyle&       StyleOfMut(int index) { return m_Registry.find(m_Registry.idAt(index))->style; }
    // Índice del estilo guardado asignado a la pantalla (-1 = personalizado). Se calcula por NOMBRE.
    int  AssignedStyleIdx(int screenIndex) const { return m_StyleStore.indexOf(ScreenLogic(screenIndex).styleName); }
    bool UsesOwnStyle(int screenIndex) const { return ScreenLogic(screenIndex).ownStyle; }
    // Destino y pantalla inspeccionada en los códigos históricos de la UI (modo 0=Todas, n=índice+1; índice).
    int  OutputTargetMode() const { return m_Registry.legacyTargetMode(); }
    int  InspectedScreenIdx() const { return m_Registry.indexOf(m_Registry.inspected()); }
    // Recalcula displayText/displayRef de una salida tras cambiar su estilo.
    void RefreshScreenDisplay(ScreenOutputState& sc);
    // Alinea m_Screens con el registro (crea/borra/reordena salidas conservando las que ya existen).
    void SyncScreensToRegistry();
    // Vuelve a un destino anterior (modo histórico) SIN cambiar la pantalla inspeccionada.
    void RestoreOutputTarget(int legacyMode);
    bool AudienceFrozen() const { return m_Registry.isFrozen(proyecthor::core::toInt(proyecthor::core::ScreenId::Public)); }
    std::string GetActiveClockOverlayString() const;
    void SyncClockOverlay();
    void SyncScreenOutputs();
    void SyncLanFromScreenState();
    void SyncInspectedScreenToPreview();
    void RefreshActiveLayersModel();
    void RefreshScreenMatrixModel();
    void RemoveActiveLayer(const std::string& layerId);
    void MoveActiveLayer(const std::string& layerId, int dir);

    // ── Editor de Overlays Canvas (tab 15) ──
    void OvCanvasNew();
    void OvCanvasOpen(int overlayIdx);
    void OvCanvasSave();
    void OvCanvasAddText();
    void OvCanvasAddImage();
    void OvCanvasAddClock();
    void OvCanvasDeleteElement(int idx);
    void OvCanvasDuplicateElement(int idx);
    void OvCanvasMoveElementZ(int idx, int dir);
    void OvCanvasSetGeometry(int idx, float x, float y, float w, float h);
    void OvCanvasProject();
    void OvCanvasSendToEdge(int idx, bool toFront);
    void OvCanvasFitBoxToImage(int idx);
    void OvCanvasUndo();
    void OvPushUndo(const char* key);          // instantánea para deshacer (se agrupa por clave)
    void UpdateOvRow(int idx);                 // actualiza solo una fila del modelo (sin reconstruir ni recargar imágenes)
    void RefreshOvClockRows();                 // tick: solo el texto de los relojes del lienzo
    std::string UniqueOverlayName(const std::string& base, int ignoreIdx) const;
    void RefreshOvCanvasModel();
    void PushOvSelectedToUi();
    void FillOvElementModel(std::shared_ptr<slint::VectorModel<OverlayElementItem>>& model, const CustomOverlayConfig& cfg);
    void RemoveLayerOnScreen(int screenIdx, const std::string& layerId);
    void PublishDebugLog();
    // Libera la fuente RGBA cacheada de la imagen estática si ya ninguna pantalla la usa.
    void ReleaseStaticSourceIfUnused();
    void ToggleLayerOnScreen(int screenIdx, const std::string& layerId);
    void SendCurrentSelectionToScreen(int screenIdx);
    void ClonePublicToScreen(int screenIdx);
    void ClearAllOnScreen(int screenIdx);
    void CreateExtraScreen(const std::string& name);
    void DeleteExtraScreen(int screenIdx);

    // Documents (Tab 10 - PDF/Image pages + Navegador HTML/HTTPS)
    void ScanDocuments();
    void OpenDocumentAsync(const std::string& path, bool autoProjectFirst = false);
    void ProjectDocPage(int pageIdx);
    void NavigateWebAsync(const std::string& urlOrPath, bool alsoProject = false);
    void ProjectWebFrameToScreens(const slint::Image& frameImg, const std::string& title);
    void SaveWebBookmark(const std::string& rawUrl);
    void RemoveWebBookmark(const std::string& urlOrPath);

    // Unified File / Library Item Management (Play, Queue, Rename, Delete)
    void HandleItemPlay(int kind, const std::string& path);
    void HandleItemQueue(int kind, const std::string& path);
    void HandleItemRename(int kind, const std::string& path, const std::string& newName);
    void HandleItemDelete(int kind, const std::string& path);
    void RefreshAllLibraryViewsAfterMutation(int kind, const std::string& selectPathAfter = "");

    // Changelog, Debug & Firewall diagnostics
    void LoadChangelogText();
    void MaybeShowWhatsNew();   // abre «¡Bienvenido a la versión X!» una vez por versión
    void AppendDebugLog(const std::string& msg);
    void SampleAppTelemetry();
    void RefreshDebugInfo();
    void CheckFirewallStatusAsync();
    void OpenFirewallPortsAsync();
    void LoadSongPlaylists();
    void SaveSongPlaylists();
    void CreateSongPlaylist(const std::string& name);
    void SelectSongPlaylist(int idx);
    void TogglePlaylistFilter();
    void AddSelectedSongToPlaylist();
    void SendActivePlaylistToQueue();
    void DeleteSongPlaylist(int idx);
    void RefreshSongPlaylistsModel();

    // Service Queue (Letras, Videos, Overlays)
    void AddCurrentToQueue();
    void ActivateQueueItem(int index);
    void RefreshQueueModel();
    void AddSelectedOverlayToQueue();
    void ToggleOverlayQueueItem(int index);
    void RefreshOverlayQueueModel();

    // Hover Video Preview (silent low-res libmpv instance)
    void StartHoverVideoPreview(const std::string& path);
    void StopHoverVideoPreview();

    // Pads
    void SaveToPad(int index);
    void TriggerPad(int index);
    void RefreshPadsModel();

    // Themes (14 ImGui presets), Import, Capture/URL & Network Hub
    void ApplyThemePreset(int themeIdx);
    void ImportFileAsync(bool forceBackgroundFolder = false, bool forceOverlayFolder = false, int explicitTargetTab = -1);
    void RefreshCaptureDevices();
    void StartCaptureDevice(int index);
    void RefreshBgDock();
    void SelectDockBackground(int index);
    void RefreshOverlayLayers();
    void SelectOverlayLayer(int index);
    void AddOverlayLayerToQueue(int index);
    void LoadCustomOverlaysFromDisk();
    bool SaveCustomOverlayToDisk(CustomOverlayConfig& cfg);
    void OpenNewOverlayEditor(bool withClock = true);
    void OpenEditOverlayEditor(int layerIndex);
    void OpenEditActiveScreenOverlay();
    void SyncOverlayEditorUiFromState();
    void SyncOverlayEditorStateFromUi();
    std::string FormatOverlayClockText(const CustomOverlayConfig& cfg) const;
    void ApplyOverlayConfigToTargets(const CustomOverlayConfig& cfg, int explicitTargetMode = -1);
    void SyncOverlayTimerToAll(const CustomOverlayConfig& src);
    void SaveOverlayEditor(bool alsoApply);
    void CancelOverlayEditor();
    void OverlayEditorSetMinutes(int mins);
    void OverlayEditorSetManualTime(const std::string& minStr, const std::string& secStr);
    void OverlayEditorTimerToggle();
    void OverlayEditorTimerReset();
    void SetOverlayEditorTextColorRGB(uint8_t r, uint8_t g, uint8_t b);
    void SetOverlayEditorBgColorRGB(uint8_t r, uint8_t g, uint8_t b);
    void SetOverlayEditorBorderColorRGB(uint8_t r, uint8_t g, uint8_t b);
    void SelectSolidBgColor(int colorIdx);
    void LaunchLegacyImGui();
    bool LoadOrCreateThumbnail(const std::string& path, bool isVideo, slint::Image& outImg);
    // Miniaturas persistentes: se generan en un hilo aparte (y al importar) y
    // se guardan en assets/thumbnails/cache; la UI solo carga el archivo pequeño.
    void QueueThumbnail(const std::string& path, bool isVideo);
    void OnThumbnailReady(const std::string& path, const std::string& thumbFile);
    // Pantalla de carga: deja listas en disco/RAM las miniaturas de multimedia, fondos y overlays.
    void PrewarmThumbnails();
    // Tamaño lógico real de la salida inspeccionada → Vista en vivo a escala exacta.
    void UpdateLiveOutputGeometry();
    void RunDemoScene(const std::string& scene);  // PROYECTHOR_DEMO_SCENE
    bool OutputLockBlocks();   // true (y aviso) si la salida está bloqueada
    int  m_LockHintGen = 0;
    void WireLanServerProviders(ProyecThor::Core::NetworkStreamServer& srv);
    void ToggleLanStream();
    void ApplyLanConfig();
    void UpdateLanFrameCapture();
    void UpdateLanStaticFrame(const slint::Image& img);
    void ClearLanFrame();
    void CopyToClipboard(const std::string& text);
    bool IsLanRunning() const { return m_LanServer && m_LanServer->IsRunning(); }
    void ScanSmartTvsAsync();
    void CastToSmartTv(int index);
    void CastToSmartTvIp(const std::string& ip);
    void StopSmartTvCast(int index);
    void RefreshSmartTvModel();
    void ToggleChatServer();
    void ToggleMobileServer();
    void RegenerateMobilePin();
    // Control remoto web de la Biblia (celular, puerto 8091). Se ejecuta en el hilo de UI.
    void ToggleBibleRemote();
    void SyncBibleNoteToQueue();
    void ActivateBibleRefQueueItem(const proyecthor::core::QueueItem& q);
    std::string HandleBibleRemote(const std::string& action, const std::string& argsJson);
    std::string BibleRemoteStateJson();
    bool EnsureBibleTabForRemote();
    void RefreshChatLog();
    void SendOscCommand(const std::string& host, const std::string& portStr,
                        const std::string& address, const std::string& args);
    static std::string GenerateRandomPin6();

    // Persistence
    void LoadPersistedState();
    void SavePersistedState();

    // Atajos de teclado configurables (Ajustes › Atajos de teclado)
    void RefreshShortcutsUi(const std::string& status);

    // Barra superior personalizable
    static ToolbarConfig DefaultToolbarConfig();
    void ApplyToolbarConfigToUi();
    void ToggleToolbarItem(const std::string& key, bool visible);
    void ResetToolbarDefaults();
    // Reproduce una URL de streaming (HLS/MP4 o YouTube vía yt-dlp de libmpv) como fondo
    void ProjectStreamUrl(const std::string& url, const std::string& displayName);

    // Updater & Tick
    void CheckGitHubUpdatesAsync();
    void StartUpdate();
    std::string m_UpdateTag;
    std::string m_UpdatePageUrl;
    ProyecThor::Update::Asset m_UpdateAsset;
    std::shared_ptr<std::atomic<bool>> m_UpdateCancel;
    void OnTick();
    // Tick adaptativo: frecuencia objetivo (8/16/33 ms) mientras hay algo activo;
    // ~100 ms en reposo. StartTickTimer NO debe llamarse desde dentro de OnTick.
    void StartTickTimer(bool fast);
    bool IsTickBusy() const;
    void RequestFastTick();          // seguro desde cualquier punto del hilo de UI
    void ScheduleTickModeSwitch(bool fast);

    // Library loaders
    void ScanSongs();
    // Partes puras (sin miembros ni modelos Slint): seguras desde un hilo de trabajo.
    static std::vector<MediaEntry> CollectSongEntries(const std::vector<std::string>& customDirs);
    static std::vector<MediaEntry> CollectMusicEntries(const std::vector<std::string>& customDirs);
    void ApplyScannedMusic(std::vector<MediaEntry> entries);
    struct SplashScanResult;                 // definido en SlintApp.cpp
    std::shared_ptr<SplashScanResult> m_SplashScan;
    void ScanBibles();
    void LoadSelectedBible(int versionIdx);
    void LoadBibleChapter(int bookIdx, int chapterOneBased);
    void ScanMedia(bool backgroundsOnly);
    void ScanOverlays();

    // outLabels (opcional): etiqueta de cada estrofa ("Coro", "Verso 2"...) o "" si no tiene.
    static std::vector<std::string> ParseSongStanzas(const std::string& path, std::vector<std::string>* outLabels = nullptr);
    static std::string FormatTimeMs(int64_t ms);
    static std::string FormatCountdownSec(int totalSec);
    static std::string ToLowerUtf8(const std::string& s);
    static void        SortEntriesByTitle(std::vector<MediaEntry>& v);
    static slint::Color TextColorFromIndex(int idx);

    slint::ComponentHandle<SplashWindow>    m_Splash;
    slint::ComponentHandle<MainWindow>      m_Main;
    slint::ComponentHandle<ProjectorWindow> m_Projector;
    slint::ComponentHandle<StageWindow>     m_Stage;

    bool m_ProjectorVisible = false;
    bool m_StageVisible     = false;
    // Congelado de la ventana de audiencia: vive en m_Registry (frozen de Público), ver AudienceFrozen().

    // Monitores físicos detectados y pantallas elegidas para Público y Stage Display.
    std::vector<MonitorInfo> m_Monitors;
    int                      m_ProjectionMonitorIdx        = -1;
    std::string              m_ProjectionMonitorName;
    bool                     m_ProjectionMonitorUserChosen = false;
    int                      m_StageMonitorIdx             = -1;
    std::string              m_StageMonitorName;
    bool                     m_StageMonitorUserChosen      = false;
    void RefreshMonitorList();
    void ResolveSelectedMonitors();
    bool PositionProjectorOnSelectedMonitor(bool wantFullscreen);
    bool PositionStageOnSelectedMonitor(bool wantFullscreen);
    void MoveProjectorToSelectedMonitorLive();
    void MoveStageToSelectedMonitorLive();
    // Coloca la ventana de salida (Público o Stage) en su monitor y SOLO después
    // aplica pantalla completa: en Wayland/Windows el fullscreen se ancla al monitor
    // donde está la ventana en ese instante. Reintenta hasta que la ventana nativa
    // exista; un contador de generación cancela intentos obsoletos.
    void PlaceOutputWindow(bool stage, bool wantFullscreen);
    void PlacementStep(bool stage, bool wantFullscreen, uint64_t gen, int attempt);
    uint64_t m_ProjectorPlaceGen = 0;
    uint64_t m_StagePlaceGen     = 0;
    int  m_BgScaleMode      = 0;
    int  m_OutputResPreset  = 1; // 0=720p, 1=1080p, 2=16:10, 3=4:3, 4=2160p
    int  m_TargetFps        = 60; // 30, 60, 120
    int  m_GpuHwdecMode     = 0;  // 0=Auto, 1=NVIDIA(NVDEC/CUDA), 2=D3D11VA, 3=VAAPI/Vulkan, 4=CPU
    bool m_NvencEnabled     = false;
    bool m_NvencAvailable   = false;
    std::string m_DetectedGpuName = "Detectando GPU...";
    int   m_UpscalerMode      = 2;     // 0=Off(Bilinear), 1=FSR 1.0, 2=FidelityFX CAS+, 3=NVIDIA NIS, 4=LanczosHQ 4K
    float m_UpscalerSharpness = 0.55f; // 0.0 .. 1.0
    bool  m_SmoothMotion60    = false; // Real-time 24/30 -> 60 FPS motion interpolation
    bool  m_EnableGlassTranslucency = true;
    bool  m_EnableGlassSheen        = true;
    bool  m_EnableAnimations        = true;
    bool  m_EnableAmbientBg         = true;
    bool  m_EnableMusicLights       = false;
    int   m_PanelLayout             = 0;
    uint64_t m_DeliveredVideoSeq = 0;
    // Último instante (steady_clock, ms) en que se entregó un cuadro a la
    // vista previa del operador, para respetar el tope de FPS de preview
    // (ver DeliverVideoFrameToOutputs / preview-max-fps / prioritize-output).
    int64_t  m_LastPreviewDeliverMs = 0;
    std::string m_UiLanguage = "es";  // código del idioma de la interfaz activo
    // Novedades de versión: última versión cuyas notas ya vio el usuario y si hay
    // que mostrarlas (config previa existente + versión distinta de la instalada).
    std::string m_LastSeenVersion;
    bool        m_WhatsNewPending = false;
    std::shared_ptr<std::atomic<bool>> m_AppAliveFlag;

    // Hilos desacoplados con contador de vida: el destructor espera (acotado) a que
    // terminen antes de liberar los miembros que usan. Captura excepciones del hilo
    // (un throw en un hilo detached sería std::terminate en directo).
    std::shared_ptr<std::atomic<int>> m_ActiveTasks = std::make_shared<std::atomic<int>>(0);
    template <class F>
    void SpawnTracked(F&& fn) {
        auto counter = m_ActiveTasks;
        counter->fetch_add(1, std::memory_order_acq_rel);
        try {
            std::thread([counter, f = std::forward<F>(fn)]() mutable {
                try { f(); } catch (...) {}
                counter->fetch_sub(1, std::memory_order_acq_rel);
            }).detach();
        } catch (...) {
            counter->fetch_sub(1, std::memory_order_acq_rel);
        }
    }
    void WaitForTrackedTasks(int maxMs);

    // Worker único del navegador embebido (scroll/clic/teclas): una cola ordenada en
    // vez de un hilo por evento; los scrolls consecutivos se fusionan (suma de dy).
    std::thread                           m_WebWorker;
    std::mutex                            m_WebWorkerMutex;
    std::condition_variable               m_WebWorkerCv;
    std::deque<std::function<void()>>     m_WebWorkerQueue;
    int                                   m_WebPendingScrollDy = 0;
    bool                                  m_WebScrollQueued    = false;
    bool                                  m_WebWorkerStop      = false;
    void PostWebTask(std::function<void()> task);
    void PostWebScroll(int dy);
    void StopWebWorker();
    std::atomic<bool> m_BibleRemoteBusy{false};   // Start/Stop del mando bíblico en curso
    std::string          m_StaticSrcPath;
    std::vector<uint8_t> m_StaticSrcRgba;
    int                  m_StaticSrcW = 0;
    int                  m_StaticSrcH = 0;
    std::string          m_BgCurrentRelDir; // relative path inside assets/backgrounds/

    std::shared_ptr<slint::VectorModel<LibraryItem>>   m_LibraryModel;
    std::shared_ptr<slint::VectorModel<SlideItem>>     m_SlidesModel;
    std::shared_ptr<slint::VectorModel<SlideGridRow>>  m_SlideRowsModel;
    std::shared_ptr<slint::VectorModel<MusicTrackItem>> m_MusicTracksModel;
    std::shared_ptr<slint::VectorModel<MusicGridRow>>   m_MusicGridRowsModel;
    std::shared_ptr<slint::VectorModel<slint::SharedString>> m_MusicScanFoldersModel;
    std::shared_ptr<slint::VectorModel<slint::SharedString>> m_SongScanFoldersModel;
    std::shared_ptr<slint::VectorModel<slint::SharedString>> m_MediaScanFoldersModel;
    std::shared_ptr<slint::VectorModel<slint::SharedString>> m_BgScanFoldersModel;
    std::shared_ptr<slint::VectorModel<LibraryItem>>    m_HubSongsModel;
    std::shared_ptr<slint::VectorModel<LibraryItem>>    m_HubMediaModel;
    std::shared_ptr<slint::VectorModel<MusicTrackItem>> m_HubMusicModel;
    std::shared_ptr<slint::VectorModel<LibraryItem>>    m_HubDocsModel;
    std::shared_ptr<slint::VectorModel<HubCollection>>  m_HubCollectionsModel;
    std::shared_ptr<slint::VectorModel<HubItem>>        m_HubResultsModel;
    std::shared_ptr<slint::VectorModel<DocPageItem>>   m_DocPagesModel;
    std::shared_ptr<slint::VectorModel<QueueItem>>         m_QueueModel;
    std::shared_ptr<slint::VectorModel<PadItem>>           m_PadsModel;
    std::shared_ptr<slint::VectorModel<CaptureDeviceItem>>   m_CaptureModel;
    std::shared_ptr<slint::VectorModel<SmartTvItem>>         m_SmartTvModel;
    std::shared_ptr<slint::VectorModel<StyleCardItem>>       m_SavedStyleCardsModel;
    std::shared_ptr<slint::VectorModel<LibraryItem>>         m_BgDockModel;
    std::shared_ptr<slint::VectorModel<BgFolderItem>>        m_BgFoldersModel;
    std::shared_ptr<slint::VectorModel<LibraryItem>>         m_OverlayLayersModel;
    std::shared_ptr<slint::VectorModel<VideoQueueItem>>      m_VideoQueueModel;
    std::shared_ptr<slint::VectorModel<BibleBookItem>>       m_BibleBooksModel;
    std::shared_ptr<slint::VectorModel<int>>                 m_BibleChaptersModel;
    std::shared_ptr<slint::VectorModel<SlideItem>>           m_BibleHistoryModel;
    std::shared_ptr<slint::VectorModel<SlideItem>>           m_BibleFavoritesModel;
    std::shared_ptr<slint::VectorModel<slint::SharedString>> m_BibleVersionNamesModel;
    std::shared_ptr<slint::VectorModel<slint::SharedString>> m_SongPlaylistNamesModel;
    std::shared_ptr<slint::VectorModel<slint::SharedString>> m_SystemFontsModel;
    std::shared_ptr<slint::VectorModel<QueueItem>>           m_OverlayQueueModel;
    std::shared_ptr<slint::VectorModel<ActiveLayerItem>>     m_ActiveLayersModel;
    std::shared_ptr<slint::VectorModel<OverlayElementItem>>  m_OvCanvasModel;
    std::shared_ptr<slint::VectorModel<OverlayElementItem>>  m_ProjOvCanvasModel;
    std::shared_ptr<slint::VectorModel<OverlayElementItem>>  m_PreviewOvCanvasModel;
    std::shared_ptr<slint::VectorModel<ScreenMatrixItem>>    m_ScreenMatrixModel;
    std::shared_ptr<slint::VectorModel<float>>               m_MusicLiveWaveModel;
    std::shared_ptr<slint::VectorModel<float>>               m_MusicTrackWaveModel;

    // Personalización de la barra superior
    ToolbarConfig                             m_ToolbarConfig{};
    proyecthor::ShortcutMap                   m_Shortcuts;

    std::mutex                             m_SpectrumMutex;
    std::vector<std::array<float, 12>>     m_TrackSpectrumFrames; // Real 20Hz (50ms) 12-band FFT spectrum of current song
    float                                  m_TrackSpectrumPeak = 0.08f;
    float                                  m_LiveWaveSmoothed[12] = {};
    std::vector<float>                     m_MusicTrackEnvelope;
    float                                  m_MusicTrackAvgEnergy = 0.5f;
    bool                                   m_WaveIdleSettled     = true;
    float                                  m_DynEqOffsets[5]     = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    float                                  m_DynEqApplied[5]     = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    int                                    m_DynEqTickCounter    = 0;
    float                                  m_DynLowEma = 0.0f, m_DynMidEma = 0.0f, m_DynHighEma = 0.0f; // energía cruda suavizada
    std::string                            m_DynEqMode;                                                   // modo actual del controlador
    std::shared_ptr<slint::VectorModel<float>> m_DynEqOffsetsModel;                                      // correcciones dinámicas por banda (dB)
    slint::Timer                           m_MusicFxTimer;                                                // debounce de efectos
    void ApplyMusicEffects();
    std::atomic<uint64_t>                  m_WaveExtractGen{0};

    // Dominio: pantallas lógicas (ids estables, nombre, rol, destino, inspección, estilo) y estilos guardados.
    proyecthor::core::ScreenRegistry m_Registry;
    proyecthor::core::StyleStore     m_StyleStore;
    // Presentación/render por pantalla (imágenes, thumbnails, buffers), alineado con m_Registry.screens().
    std::vector<ScreenOutputState> m_Screens;
    int                            m_StyleTargetMode    = 0; // 0=Todas, 1=Público, 2=LAN, 3=Stage, >=4=Sala

    std::vector<std::string>       m_AllSystemFonts;
    std::unordered_map<std::string, std::string> m_SystemFontFiles;
    std::string                    m_DefaultSansFont;
    std::string                    m_DefaultSerifFont;
    std::string                    m_DefaultMonoFont;
    std::thread                    m_FontScanThread;     // fc-list diferido (join en destructor)
    std::thread                    m_LibraryScanThread;  // E/S del splash (join en destructor)
    std::unordered_map<std::string, int> m_BgFolderCountCache; // conteo recursivo por subcarpeta
    bool                           m_BgDockNavOnly = false;    // próximo RefreshBgDock reutiliza conteos

    std::vector<SongPlaylist>      m_SongPlaylists;
    int                            m_ActiveSongPlaylistIdx = -1;
    bool                           m_PlaylistFilterActive  = false;
    std::string                    m_ActiveOverlayPath;

    std::vector<MediaEntry>          m_BgDockEntries;
    std::vector<MediaEntry>          m_OverlayLayerEntries;
    std::vector<CustomOverlayConfig> m_CustomOverlays;
    CustomOverlayConfig              m_EditingOverlay;
    int                              m_EditingOverlayIdx  = -1;
    std::vector<std::vector<OverlayElement>> m_OvUndo;   // pila de deshacer del editor de overlays
    std::string                      m_OvUndoKey;
    std::chrono::steady_clock::time_point m_OvUndoTime{};
    bool                             m_OverlayEditorOpen  = false;
    SavedTextStyle               m_StyleBeforeEdit;
    int                          m_EditingStyleIdx = -1; // -1 = new style

    // Media preview selection & Video Queue
    MediaEntry                   m_SelectedPreviewEntry;
    bool                         m_HasSelectedPreviewEntry = false;
    bool                         m_VideoQueuePlaying    = false;   // estado de reproducción (el índice actual vive en m_ServiceQueue)

    // Bible fullscreen filtered books mapping
    std::vector<int>             m_BibleFilteredBookIndices;
    std::string                  m_RawLiveText;
    std::string                  m_RawLiveRef;
    bool                         m_LiveIsBible = false;
    float                        m_AlertTickerPos  = 0.0f;
    float                        m_AlertPulsePhase = 0.0f;

    struct CaptureDev {
        std::string name;
        std::string uri;
    };
    std::vector<CaptureDev> m_CaptureDevices;

    std::vector<ProyecThor::Core::SmartTvDevice> m_SmartTvDevices;
    int                                          m_ActiveSmartTvIdx = -1;

    int         m_ActiveTab = 13; // Opens in Biblioteca Hub
    int         m_BgSubtab  = 0;
    std::string m_SearchQuery;
    std::map<std::string, int>     m_SearchMatchedStanzas;
    std::string m_EditingSongPath;

    std::vector<MediaEntry>        m_AllEntries;
    std::unordered_map<int, std::vector<MediaEntry>> m_CachedTabEntries;
    std::vector<int>               m_FilteredIndices;

    // ── Cola de servicio: dominio en C++ puro (src/core/domain/ServiceQueue) ──
    // Única fuente de verdad: letras/Biblia/documentos, vídeos y overlays, marca "actual" por
    // grupo, avance automático, segundos por imagen, bucle, orden, JSON y estado "sucio".
    // SlintApp solo traduce entre esta cola y los modelos Slint (QueueItemToSlint y compañía).
    proyecthor::core::ServiceQueue m_ServiceQueue;
    // Fila del modelo de la lista principal (m_QueueModel) → índice global en m_ServiceQueue.
    // Los vídeos/overlays no la necesitan: se traducen con NthInCategory/IndexInCategory.
    std::vector<int>               m_QueueRows;
    // Traducción UI ↔ dominio
    static proyecthor::core::QueueItem NewLibraryQueueItem(int tab);   // tab → categoría del dominio
    int  QueueRowOf(int globalIdx) const;                    // -1 si no está en la lista principal
    int  QueueGlobalOfRow(int row) const;                    // -1 si fuera de rango
    int  VideoGlobal(int local) const;
    int  VideoLocal(int global) const;
    int  VideoCurrentLocal() const;                          // -1 si no hay vídeo actual
    int  OverlayGlobal(int local) const;
    void SyncQueueSettingsFromUi();                          // queue-auto-advance / queue-image-secs / video-queue-loop → dominio
    void SetServiceDirty(bool dirty);                        // dominio + indicador "*" de la UI
    bool QueueHasLibraryPath(const std::string& path) const;
    void QueueRemoveByPath(const std::string& path);
    void QueueRepath(const std::string& oldPath, const std::string& newPath, const std::string& newTitle);
    QueueItem QueueItemToSlint(const proyecthor::core::QueueItem& q, int globalIdx) const;  // dominio → fila Slint
    void ResetVideoQueuePlayback();                          // para temporizador + marca "reproduciendo"
    int  AddOverlayQueueEntry(const std::string& title, const std::string& path, bool isCustom);  // global o -1 si ya estaba

    // ── Cultos y plantillas (assets/services, assets/services/templates) ──
    std::string m_CurrentServiceName;            // "" = cola sin guardar
    bool        m_ServiceLoading = false;        // evita marcar cambios al cargar
    void        MarkServiceDirty();
    std::string SerializeService(const std::string& name, bool isTemplate) const;  // JSON
    bool        ApplyServiceJson(const std::string& text);
    bool        SaveServiceFile(const std::string& name, const std::string& folderRel, std::string& outError);
    std::string m_ServiceFolder;                 // carpeta que se está viendo en el diálogo (relativa a services/, con '/')
    std::string m_CurrentServiceFolder;          // carpeta de la playlist abierta/guardada (Ctrl+S)
    void        OpenServiceFolder(const std::string& rel);
    void        OpenServiceFolderPath(const std::string& absPath);
    bool        MoveServiceFile(const std::string& srcPath);
    bool        CreateServiceFolder(const std::string& name);
    bool        OpenServiceFile(const std::string& path, bool asTemplate);
    void        RefreshServiceLists();
    bool        DeleteServiceFile(const std::string& path);
    void        SaveServiceAutosave();
    // Aviso global no bloqueante. kind: 0 info, 1 éxito, 2 aviso, 3 error.
    void        ShowToast(const std::string& text, int kind = 0, int durationMs = 3500);
    slint::Timer m_ToastTimer;
    // Confirmación modal genérica: onOk se ejecuta solo si el usuario acepta.
    void        AskConfirm(const std::string& title, const std::string& message, const std::string& okLabel,
                           bool danger, std::function<void()> onOk, std::function<void()> onCancel = {});
    std::function<void()> m_ConfirmOk;
    std::function<void()> m_ConfirmCancel;
    // Editor de canciones: instantánea al abrir para detectar cambios sin guardar.
    std::string m_EditorSnapTitle, m_EditorSnapAuthor, m_EditorSnapBody;
    // Limpieza de letras: preferencias (copia C++ de las propiedades Slint) y deshacer del último cambio.
    ProyecThor::SongCleanOptions m_SongClean;
    bool        m_SongCleanOnImport = true;
    std::string m_EditorCleanPrev;
    void        SyncSongCleanFromUi();
    void        SyncSongCleanToUi();
    void        CleanEditorSong();
    void        UndoEditorClean();
    bool        SongEditorDirty() const;
    void        CloseSongEditorIfClean();
    void        GuardSongEditor(std::function<void()> proceed);
    // Diapositivas de la canción en vivo: se conservan aunque se cambie de pestaña
    // o de canción en la vista, para que Siguiente/Anterior (pedal) sigan funcionando.
    std::vector<SlideItem> m_LiveSongSlides;
    std::string            m_LiveSongPath;
    int                    m_LiveSongIdx = -1;
    bool        StepLiveSong(int delta);   // true si se manejó con la canción en vivo
    void        ShowLiveSongSlide(int index);

    // ── Letras de internet (lrclib.net) y avance automático ──
    void        SearchSongLyrics();
    void        ApplyLyricsHit(int index);
    void        FillEditorFromHit(const proyecthor::core::LyricsHit& hit);
    void        FetchLyrics(const std::string& query,
                            std::function<void(bool, std::vector<proyecthor::core::LyricsHit>)> done);
    void        SearchOnlineSongs();
    void        OpenOnlineSong(int index);
    void        RefreshEditorBlocks();
    void        UpdateEditorBlock(int index, const std::string& text);
    void        EditorBlockAction(int index, int action);
    std::vector<std::string> m_EditorBlocks;
    std::vector<std::pair<int, std::string>> m_DeletedBlocks;   // para "Recuperar tarjeta"
    void        ApplyEditorBlocks();     // bloques -> texto y modelo
    void        MoveEditorBlock(int from, int to);
    void        RestoreEditorBlock();
    void        UpdateTitleWarning();
    std::vector<proyecthor::core::LyricsHit> m_OnlineHits;
    uint64_t    m_OnlineSearchGen = 0;
    slint::Timer m_OnlineSearchTimer;
    void        ResetLyricsSearch();
    void        ToggleAutoLyrics();
    void        StopAutoLyrics();
    void        UpdateAutoLyrics();        // desde OnTick
    std::vector<proyecthor::core::LyricsHit> m_LyricsHits;
    uint64_t    m_LyricsSearchGen = 0;     // descarta respuestas viejas
    std::string m_EditorLrc;               // tiempos del resultado elegido en el editor
    double      m_EditorLrcSecs = 0;
    bool        m_EditorLrcPicked = false; // false = conservar los ya guardados
    std::vector<proyecthor::core::SlideCue> m_AutoTimeline;
    std::vector<SlideItem> m_AutoSlides;
    std::string m_AutoPath;
    double      m_AutoLrcSecs = 0;
    int         m_AutoSlide = -1;          // último aviso aplicado (un cambio manual dura hasta el siguiente)
    bool        m_AutoLengthChecked = false;
    int         m_LoadedTab = -1;          // pestaña cargada por LoadTabData (para limpiar la búsqueda)
    slint::Timer m_VideoQueueImageTimer;   // avance de imágenes en la cola de vídeos
    void        AdvanceVideoQueue();
    void        ResetMusicNowPlaying();
    int         RandomMusicIndex();
    slint::Timer m_HoverDelayTimer;        // retardo de 300 ms de la vista previa al pasar el ratón
    std::vector<int> m_MusicVisible;       // índices reales visibles en la cuadrícula (búsqueda)
    void        SyncQueueCurrentMarks();
    void        MoveQueueItem(int cat, int from, int to);
    void        RemoveQueueItem(int cat, int idx);
    void        LoadServiceAutosave();
    SavedPad                       m_Pads[8];

    // Dashboard de Biblioteca (Tab 13 - Opción A)
    int                               m_HubFilter = -1;   // -3=Todo, -1=Recientes, -2=Favoritos, 0..4 por categoría
    std::string                       m_HubSearch;
    std::set<std::string>             m_HubFavorites;     // claves "kind|path"
    bool                              m_HubFavoritesLoaded = false;

    // Independent Music player (Tab 9)
    SlintVideoPlayer         m_MusicPlayer;
    std::vector<MediaEntry>  m_MusicEntries;
    std::vector<std::string> m_MusicScanFolders;
    // Custom scan folders for the new categories (same pattern as m_MusicScanFolders)
    std::vector<std::string> m_SongScanFolders;   // Letras / canciones
    std::vector<std::string> m_MediaScanFolders;  // Multimedia (videos + imágenes)
    std::vector<std::string> m_BgScanFolders;     // Backgrounds (fondos de video/imagen)
    int                      m_CurrentMusicIdx = -1;
    bool                     m_MusicScanned    = false;

    // Documents (Tab 10)
    int                      m_DocSubtab = 0; // 0=PDF/Imágenes, 1=Navegador
    std::vector<std::string> m_DocPagePaths;
    int                      m_ActiveDocPageIdx = -1;
    std::atomic<uint64_t>   m_DocOpenGen{0};   // descarta renders de PDF obsoletos
    SlintWebEngine           m_WebEngine;
    slint::Image             m_WebLatestFrame;
    bool                     m_HasWebFrame = false;
    bool                     m_WebLiveActive = false;
    bool                     m_WebProjectFirstFrame = false;  // Sync OFF: proyectar el primer frame
    int                      m_WebZoomPercent = 100;
    std::string              m_WebCurrentTitle;
    std::mutex               m_WebNavMutex;

    // Debug log
    std::vector<std::string> m_DebugLogLines;

    // Bible state
    std::vector<std::string>  m_BiblePaths;
    int                       m_CurrentBibleVersionIdx = 0;
    ProyecThor::UI::BibleData m_Bible;
    int                       m_CurrentBibleBookIdx = -1;
    int                       m_CurrentBibleChapter = 1;
    ProyecThor::Bible::WordIndex          m_BibleWordIndex;
    std::vector<ProyecThor::Bible::WordHit> m_BibleWordHits;
    std::map<std::string, std::string>    m_BibleOriginals;   // clave -> texto original
    std::vector<std::string>              m_BibleSuggestionFills;
    slint::Timer                          m_BibleWordTimer;
    slint::Timer                          m_LibrarySearchTimer;
    slint::Timer                          m_HubSearchTimer;
    // Pósit de citas del sermón
    std::string                           m_BibleNoteText;
    std::set<std::string>                 m_BibleNoteShown;   // citas ya proyectadas (✓)
    slint::Timer                          m_BibleNoteTimer;
    int m_BibleEditBook = -1, m_BibleEditChapter = -1, m_BibleEditVerse = -1; // índices 0-based
    int m_LiveBiblePart = 0; // trozo del versículo en vivo (si se divide en varias diapositivas)
    std::vector<int> m_BibleSelVerses;   // versículos seleccionados del capítulo abierto (ordenados)
    int m_BibleSelAnchor = -1;           // versículo ancla para Mayús+clic / Mayús+flechas
    int m_BibleSelCursor = -1;           // extremo móvil de la selección con teclado
    std::shared_ptr<slint::VectorModel<bool>> m_BibleSelModel;     // por fila de m_SlidesModel
    struct BiblePage { std::string text, ref; };
    std::vector<BiblePage> m_BiblePages; // diapositivas de "Proyectar juntos"
    int m_BiblePageIdx = 0;
    std::vector<char> m_BibleWordSel;    // resultados por palabra marcados
    std::shared_ptr<slint::VectorModel<bool>> m_BibleWordSelModel;

    // Video / Image playback + Hover preview player
    SlintVideoPlayer m_Player;
    SlintVideoPlayer m_HoverPlayer;
    bool             m_HoverVideoActive = false;
    std::string      m_HoverVideoPath;
    std::string      m_CurrentBgPath;
    bool             m_HasStaticImage = false;
    bool             m_HasVideoBg     = false;

    // Network Hub (ImGui StreamingPanel + FrameEncodeWorker parity; Chat LAN & Mobile independent)
    std::unique_ptr<ProyecThor::Core::NetworkStreamServer> m_LanServer;
    ProyecThor::Core::StreamConfig                         m_LanConfig;
    ProyecThor::Core::NetworkStreamServer                  m_ChatServer;
    ProyecThor::Core::ChatMessageStore                     m_ChatStore;
    SlintMobileServer                                      m_MobileServer;
    SlintBibleRemote                                       m_BibleRemote;
    uint64_t                                               m_StreamVersion    = 1;
    uint64_t                                               m_SnapTransTrigger = 0;
    std::mutex                                             m_LiveSnapMutex;
    std::string                                            m_SnapText;
    std::string                                            m_SnapRef;
    bool                                                   m_SnapProjecting = false;
    float                                                  m_SnapTextSize   = 60.0f;
    int                                                    m_SnapTextAlign  = 1;
    int                                                    m_SnapTextValign = 1;
    float                                                  m_SnapTextColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    float                                                  m_SnapBgColor[3]   = { 0.0f, 0.0f, 0.0f };
    float                                                  m_SnapMargins[4]   = { 96.0f, 243.0f, 96.0f, 243.0f };
    std::string                                            m_SnapFontFamily   = "Predeterminada";
    int                                                    m_SnapFontWeight   = 700;
    bool                                                   m_SnapTextShadow   = true;
    bool                                                   m_SnapTextOutline  = false;
    bool                                                   m_SnapTextGlow     = false;
    bool                                                   m_SnapTextNeon     = false;
    bool                                                   m_SnapText3d       = false;
    bool                                                   m_SnapTextUnderline = false;
    bool                                                   m_SnapTextBoxBg    = false;
    std::string                                            m_LanFontCacheName;
    std::string                                            m_LanFontCachePath;
    uint64_t                                               m_LanFontVersion   = 1;
    int                                                    m_SnapTransType    = 1;
    float                                                  m_SnapTransDur     = 0.35f;
    std::mutex                                             m_LanFrameMutex;
    std::vector<uint8_t>                                   m_LanLatestJpeg;
    std::atomic<bool>                                      m_LanHasFrame{false};
    int64_t                                                m_LanLastCaptureMs = 0;
    ProyecThor::Core::OverlaySnapshot                      m_SnapOverlay;
    std::string                                            m_SnapOverlayPngPath;
    uint64_t                                               m_LanOverlayVersion = 1;
    // Declarado DESPUES de m_LanFrameMutex/m_LanLatestJpeg/m_LiveSnapMutex: se destruye antes
    // y su hilo (join en el destructor) no toca mutex ya muertos.
    ProyecThor::Core::FrameEncodeWorker                    m_LanEncodeWorker;
    uint64_t                                               m_LastChatMsgId = 0;
    int                                                    m_ActiveThemeIdx = 0;

    // Performance throttle & alert animation state
    int     m_TickCounter          = 0;
    int     m_AutosaveSecs         = 0;
    bool    m_TickFast             = true;   // modo actual del timer principal
    bool    m_TickSwitchPending    = false;  // cambio de intervalo ya programado
    std::chrono::steady_clock::time_point m_TickLastSecond{};
    std::chrono::steady_clock::time_point m_TickLastGeometry{};
    std::chrono::steady_clock::time_point m_TickLastBusy{};
    bool    m_HasActivePublicAlert = false;

    // Live Telemetry (FPS, CPU %, RAM MB, Threads)
    std::chrono::steady_clock::time_point m_PerfLastSampleTime{};
    int      m_PerfTickFrames     = 0;
    int      m_PerfVideoFrames    = 0;
    uint64_t m_PerfLastCpuNs      = 0;
    double   m_PerfFps            = 0.0;
    double   m_PerfVideoFps       = 0.0;
    double   m_PerfCpuPercent     = 0.0;
    double   m_PerfRamMb          = 0.0;
    double   m_PerfPeakRamMb      = 0.0;
    int      m_PerfThreads        = 0;
    float   m_LastMediaPos         = -1.0f;
    int64_t m_LastMediaSec         = -1;
    int64_t m_LastMediaLenSec      = -1;
    bool    m_LastMediaPaused      = false;
    float   m_LastMusicPos         = -1.0f;
    int64_t m_LastMusicSec         = -1;
    int64_t m_LastMusicLenSec      = -1;
    bool    m_LastMusicPaused      = false;
    std::unordered_map<std::string, slint::Image> m_ThumbCache;
    struct ThumbQueueState;                          // definido en SlintApp.cpp
    std::shared_ptr<ThumbQueueState> m_ThumbQueue;
    std::set<std::string>            m_ThumbPending; // solo hilo de UI
    std::set<std::string>            m_ThumbFailed;  // no reintentar en esta sesión
    struct MusicCoverQueueState;                     // definido en SlintApp.cpp
    std::shared_ptr<MusicCoverQueueState> m_MusicCoverQueue;
    std::set<std::string>            m_MusicCoverTried;   // una extracción por pista y sesión (hilo UI)
    slint::Timer                     m_MusicCoverRefreshTimer;

    // Splash state
    int    m_SplashStep        = 0;
    size_t m_SplashThumbTotal  = 0;
    std::chrono::steady_clock::time_point m_SplashThumbStart;
    size_t m_SplashThumbLastLeft = 0;
    std::unique_ptr<slint::Timer> m_SplashTimer;
    std::unique_ptr<slint::Timer> m_TickTimer;
};

} // namespace ProyecThor::SlintUI
