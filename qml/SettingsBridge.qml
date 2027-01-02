// SettingsBridge.qml — project-owned settings seam (Phase 2B extraction).
// Single QML entry point for desktop settings persistence: every settings
// read/write in the composition root goes through this object instead of
// touching `desktop.read/write` directly. The bridge deliberately holds NO
// state of its own (no duplicate cache): DesktopServices remains the sole
// source of truth, so behavior and property contracts are unchanged.
import QtQml

QtObject {
    // The DesktopServices instance exposed as the "desktop" context
    // property. Injected once by the composition root (Main.qml).
    property var service: null

    // Read a setting; falls back when no service is attached yet.
    function read(key, fallback) {
        return service ? service.read(key, fallback) : fallback
    }

    // Persist a setting through the service; no-op without a service.
    function write(key, value) {
        if (service) service.write(key, value)
    }
}