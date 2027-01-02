// AppState.qml — application-level UI state seam (Phase 2I).
// Extracted from Main.qml without behavior change: the library tab/browser-view
// state and the track-selection state move here verbatim (declaration order and
// initializers preserved). Per ARCHITECTURE_DECISION.md (AppState node) the
// "library view / seleção / abas" responsibilities live here; the mode/game
// responsibilities stay in Main.qml because they are platform behavior
// (window masks, geometry, snap — boundary rule "platform-specific behavior →
// Main.qml/DesktopServices only"), and library rows/sorting stay presentation
// state over the Catalog backend ("QML nunca duplica estado de faixas").
// The component owns the state; Main.qml keeps the instance (id/objectName
// "appState"), the public aliases (tab, selectedId, selectedIds,
// selectionAnchor, browserStates, previousBrowserTab, restoringBrowser,
// pendingBrowserState) and the thin isSelected delegate, so every existing
// read/write, binding, Connections handler and C++/UiTest property access
// (setProperty("tab"…)/setProperty("selectedIds"…)) keeps working unchanged.
// This component holds no duplicate playback, queue, session or persistence
// state — those remain owned by PlaybackControls (2D), QueueController (2G)
// and SettingsBridge (2B). Parameterized by the injected `host`
// (composition-root ApplicationWindow), mirroring QueueController's seam.
import QtQml

QtObject {
 // The composition root (ApplicationWindow "win"). Injected by Main.qml.
 property var host:null
 // --- library tab / browser-view state (moved verbatim from Main.qml) ---
 property int tab: 0
 // --- track-selection state (moved verbatim from Main.qml) ---
 property string selectedId: ""
 property var selectedIds: []
 property string selectionAnchor: ""
 property var browserStates:({})
 property int previousBrowserTab:0
 property bool restoringBrowser:false
 property var pendingBrowserState:null
 // --- pure selection helper over the state above (verbatim) ---
 function isSelected(id){return selectedIds.includes(id)||(selectedIds.length===0&&selectedId===id)}
}