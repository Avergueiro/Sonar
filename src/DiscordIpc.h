#pragma once

// Phase 3E — Discord Rich Presence transport over the officially documented
// local RPC/IPC protocol (Discord desktop client named pipes
// `\\.\pipe\discord-ipc-{0..9}`, JSON frames with opcodes
// 0=HANDSHAKE 1=FRAME 2=CLOSE 3=PING 4=PONG).
//
// Why not the Discord Social/Game SDK: the Windows binaries of the SDK exist
// (DiscordSocialSdk-1.11.25943.zip -> discord_partner_sdk.dll ~10 MB +
// discord_krisp.dll ~15 MB), but bundling them next to the exe would require
// installer/packaging changes that are out of scope for Phase 3E, and the
// project dependency policy is "use installed SDKs, never download". RPC over
// IPC is the same wire protocol the SDK uses internally, needs no binaries,
// and is explicitly anticipated by WINDOWS_IMPLEMENTATION_PLAN.md ("SDK
// Windows ou IPC próprio").
//
// Thread model: ALL pipe I/O runs on an internal worker thread, so callers
// (the UI thread) never block. Public methods are safe from any thread.
// Status is published through a thread-safe mailbox (status()/errorMessage()/
// statusSeq()) that the UI-side owner polls from its own thread — there are
// no cross-thread object posts, hence no lifetime hazards.

#include <QObject>
#include <QJsonObject>
#include <QString>

#include <functional>
#include <memory>

class DiscordIpc final {
 public:
  using StatusCallback = std::function<void(const QString &status, const QString &error)>;

  DiscordIpc(QString applicationId);
  ~DiscordIpc();

  DiscordIpc(const DiscordIpc &) = delete;
  DiscordIpc &operator=(const DiscordIpc &) = delete;

  // Optional callback invoked on the WORKER thread for every status
  // transition. May be null; the mailbox below is the primary channel.
  void setStatusCallback(StatusCallback callback);

  // Test/diagnostic seam: pipe-name template with %1 for the instance index
  // (0..9). Default: "\\\\.\\pipe\\discord-ipc-%1" (Discord's documented path).
  void setPipeTemplate(QString template_);

  // Test seam: retry interval (ms) used while Discord is unavailable.
  // Default 15000. Ignored once start() has been called.
  void setRetryInterval(int milliseconds);

  // Spawns the worker thread and returns immediately. Never blocks the UI.
  void start();

  // Queues a SET_ACTIVITY frame. Latest wins: a pending activity is replaced
  // by the next one, which bounds the update rate ("avoid excessive presence
  // updates"). The activity object is serialized as-is into
  // {"cmd":"SET_ACTIVITY","args":{"pid":<pid>,"activity":<activity>},"nonce":...}.
  void publishActivity(const QJsonObject &activity);

  // Queues a SET_ACTIVITY frame without activity (clears the presence).
  void clearActivity();

  bool isConnected() const;

  // Thread-safe status mailbox. statusSeq increments on every transition;
  // status/errorMessage are the latest values. Vocabulary:
  //   waiting     – probing/connecting (or retrying after a failure)
  //   connected   – handshake accepted (READY received)
  //   unavailable – Discord client not reachable (pipe absent / broke)
  //   error       – Discord rejected the session (ERROR frame)
  //   sent        – last activity/clear frame written successfully
  QString status() const;
  QString errorMessage() const;
  quint64 statusSeq() const;

  // Idempotent, safe from any thread: signals the worker to send a best-
  // effort clear + CLOSE frame, then joins it. Safe to call twice / after
  // start() was never called.
  void shutdown();

 private:
  struct Impl;
  std::unique_ptr<Impl> m_impl;
};