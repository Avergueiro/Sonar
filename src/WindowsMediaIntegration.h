#pragma once
#include <QtGlobal>
#ifdef Q_OS_WIN
#include <QAbstractNativeEventFilter>
#include <QObject>
#include <atomic>
#include <memory>
class QWindow;
class AudioEngine;
class WindowsMediaIntegration final : public QObject, public QAbstractNativeEventFilter {
public:
 explicit WindowsMediaIntegration(QWindow *window,AudioEngine *audio);
 ~WindowsMediaIntegration() override;
 bool hasSystemSession() const;
 // Registers the process shell identity (explicit AppUserModelID + registry
 // DisplayName "Sonar") so Windows shell surfaces — the media flyout and
 // notifications — name the app instead of showing "Unknown app". Idempotent
 // and best effort; called once early in main() and by the constructor.
 static void ensureAppIdentity();
 // Writes the first usable artwork picture of `mediaPath` (embedded TagLib
 // picture or sibling cover image) to a per-content temp PNG (the file name
 // hashes the staged bytes, so identical artwork keeps one stable URI and
 // distinct artwork never races a handle the shell may still hold open) and
 // returns its path; empty string when the track has no artwork. Used for
 // SMTC thumbnail publication and covered directly by the media-integration
 // test suite.
 static QString extractArtworkPng(const QString &mediaPath);
 bool nativeEventFilter(const QByteArray &,void *,qintptr *) override;
private:
 struct State;
 std::unique_ptr<State> m_state;
 // False once the destructor starts: invalidates in-flight async thumbnail
 // publications (StorageFile lookup completions outlive the object).
 std::shared_ptr<std::atomic<bool>> m_artworkAlive;
 void synchronize();
 void publishArtwork(const QString &artworkPath);
};
#endif
