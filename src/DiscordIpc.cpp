#include "DiscordIpc.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace {

constexpr int kPipeInstanceCount = 10;  // Discord probes discord-ipc-0..9.
constexpr int kHandshakeTimeoutMs = 5000;
constexpr qint64 kMaxFrameBytes = 10 * 1024 * 1024;  // Sanity cap.

void putLe32(char *destination, quint32 value) {
  destination[0] = static_cast<char>(value & 0xFF);
  destination[1] = static_cast<char>((value >> 8) & 0xFF);
  destination[2] = static_cast<char>((value >> 16) & 0xFF);
  destination[3] = static_cast<char>((value >> 24) & 0xFF);
}

quint32 le32(const char *source) {
  return static_cast<quint32>(static_cast<quint8>(source[0])) |
         (static_cast<quint32>(static_cast<quint8>(source[1])) << 8) |
         (static_cast<quint32>(static_cast<quint8>(source[2])) << 16) |
         (static_cast<quint32>(static_cast<quint8>(source[3])) << 24);
}

QByteArray compactJson(const QJsonObject &object) {
  return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

QString newNonce() {
  return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

// Assembles one frame: [int32 LE opcode][int32 LE length][payload].
QByteArray encodeFrame(int opcode, const QByteArray &payload) {
  QByteArray frame;
  frame.resize(8 + payload.size());
  char *raw = frame.data();
  putLe32(raw, static_cast<quint32>(opcode));
  putLe32(raw + 4, static_cast<quint32>(payload.size()));
  if (!payload.isEmpty())
    memcpy(raw + 8, payload.constData(), static_cast<size_t>(payload.size()));
  return frame;
}

// Synchronous write with partial-write loop. Returns false on a broken pipe
// (the caller then treats the session as disconnected and reconnects later).
bool writeFully(HANDLE pipe, const char *data, qint64 size) {
  qint64 written = 0;
  while (written < size) {
    DWORD chunk = 0;
    if (!WriteFile(pipe, data + written, static_cast<DWORD>(size - written), &chunk, nullptr))
      return false;
    if (chunk == 0)
      return false;
    written += chunk;
  }
  return true;
}

bool writeFrame(HANDLE pipe, int opcode, const QByteArray &payload) {
  const QByteArray frame = encodeFrame(opcode, payload);
  return writeFully(pipe, frame.constData(), frame.size());
}

QJsonObject setActivityJson(qint64 pid, const QJsonObject &activity, bool clear) {
  QJsonObject args;
  args.insert(QStringLiteral("pid"), static_cast<double>(pid));
  if (!clear)
    args.insert(QStringLiteral("activity"), activity);
  QJsonObject command;
  command.insert(QStringLiteral("cmd"), QStringLiteral("SET_ACTIVITY"));
  command.insert(QStringLiteral("args"), args);
  command.insert(QStringLiteral("nonce"), newNonce());
  return command;
}

QString errorTextFromFrame(const QJsonObject &object) {
  const QJsonValue message = object.value(QStringLiteral("message"));
  if (message.isString() && !message.toString().trimmed().isEmpty())
    return message.toString().trimmed();
  const QJsonValue data = object.value(QStringLiteral("data"));
  if (data.isObject()) {
    const QJsonValue nested = data.toObject().value(QStringLiteral("message"));
    if (nested.isString() && !nested.toString().trimmed().isEmpty())
      return nested.toString().trimmed();
  }
  return QStringLiteral("Discord rejeitou a sessão de RPC");
}

}  // namespace
struct DiscordIpc::Impl {
  enum class ReadOutcome { Frame, Partial, Error };

  struct ReadState {
    QByteArray header;
    QByteArray payload;
    qint64 headerPos = 0;
    qint64 payloadPos = 0;
    qint64 frameBytes = 0;  // Payload length from the header.
    int opcode = 0;
    bool failed = false;
    OVERLAPPED overlapped = {};
    HANDLE event = nullptr;
  };

  explicit Impl(QString applicationId_) : applicationId(std::move(applicationId_)) {
    commandEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    quitEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  }
  ~Impl() {
    if (commandEvent)
      CloseHandle(commandEvent);
    if (quitEvent)
      CloseHandle(quitEvent);
  }

  // Configuration (set before start()).
  QString applicationId;
  QString pipeTemplate = QStringLiteral("\\\\.\\pipe\\discord-ipc-%1");
  int retryIntervalMs = 15000;
  StatusCallback statusCallback;

  // Worker lifecycle.
  std::thread worker;
  std::atomic<bool> quit{false};
  std::atomic<bool> connected{false};
  bool lastAttemptRejected = false;  // Worker thread only: handshake got an ERROR frame.
  HANDLE commandEvent = nullptr;  // Auto-reset: a command was queued.
  HANDLE quitEvent = nullptr;     // Manual-reset: shutdown requested.

  // Command queue (latest wins).
  std::mutex queueMutex;
  QJsonObject pendingActivity;
  bool hasPendingActivity = false;
  bool pendingClear = false;

  // Retry wait (interruptible by shutdown()).
  std::mutex retryMutex;
  std::condition_variable retryCv;

  // Status mailbox (latest transition wins; polled by the owner thread).
  mutable std::mutex statusMutex;
  quint64 statusSeqValue = 0;
  QString statusValue;
  QString statusError;

  void emitStatus(const QString &status, const QString &error = QString()) {
    StatusCallback callback;
    {
      std::lock_guard<std::mutex> lock(statusMutex);
      if (statusValue == status && statusError == error)
        return;
      statusValue = status;
      statusError = error;
      ++statusSeqValue;
      callback = statusCallback;
    }
    if (callback)
      callback(status, error);
  }

  void run();
  HANDLE connectAndHandshake();
  void serveConnection(HANDLE pipe);
  bool drainCommands(HANDLE pipe);
  void postRead(HANDLE pipe, ReadState &state);
  ReadOutcome finishRead(HANDLE pipe, ReadState &state, int &opcode, QByteArray &payload);
  void waitForRetry();
  void enqueueCommand(bool clear, const QJsonObject &activity);
};

DiscordIpc::DiscordIpc(QString applicationId) : m_impl(std::make_unique<Impl>(std::move(applicationId))) {}

DiscordIpc::~DiscordIpc() { shutdown(); }

void DiscordIpc::setStatusCallback(StatusCallback callback) {
  if (!m_impl)
    return;
  std::lock_guard<std::mutex> lock(m_impl->statusMutex);
  m_impl->statusCallback = std::move(callback);
}

void DiscordIpc::setPipeTemplate(QString template_) {
  if (!m_impl || m_impl->worker.joinable())
    return;
  m_impl->pipeTemplate = template_.trimmed().isEmpty() ? m_impl->pipeTemplate : std::move(template_);
}

void DiscordIpc::setRetryInterval(int milliseconds) {
  if (!m_impl || m_impl->worker.joinable())
    return;
  m_impl->retryIntervalMs = qMax(50, milliseconds);
}

void DiscordIpc::start() {
  if (!m_impl || m_impl->worker.joinable())
    return;
  m_impl->worker = std::thread([this] { m_impl->run(); });
}

void DiscordIpc::publishActivity(const QJsonObject &activity) {
  if (m_impl)
    m_impl->enqueueCommand(false, activity);
}

void DiscordIpc::clearActivity() {
  if (m_impl)
    m_impl->enqueueCommand(true, QJsonObject());
}

bool DiscordIpc::isConnected() const {
  return m_impl && m_impl->connected.load();
}

QString DiscordIpc::status() const {
  if (!m_impl)
    return QString();
  std::lock_guard<std::mutex> lock(m_impl->statusMutex);
  return m_impl->statusValue;
}

QString DiscordIpc::errorMessage() const {
  if (!m_impl)
    return QString();
  std::lock_guard<std::mutex> lock(m_impl->statusMutex);
  return m_impl->statusError;
}

quint64 DiscordIpc::statusSeq() const {
  if (!m_impl)
    return 0;
  std::lock_guard<std::mutex> lock(m_impl->statusMutex);
  return m_impl->statusSeqValue;
}

void DiscordIpc::shutdown() {
  if (!m_impl)
    return;
  if (m_impl->quit.exchange(true)) {
    // shutdown() already called; still join in case the worker is mid-start.
    if (m_impl->worker.joinable() && m_impl->worker.get_id() != std::this_thread::get_id())
      m_impl->worker.join();
    return;
  }
  if (m_impl->quitEvent)
    SetEvent(m_impl->quitEvent);
  {
    std::lock_guard<std::mutex> lock(m_impl->retryMutex);
    m_impl->retryCv.notify_all();
  }
  if (m_impl->worker.joinable() && m_impl->worker.get_id() != std::this_thread::get_id())
    m_impl->worker.join();
}
void DiscordIpc::Impl::enqueueCommand(bool clear, const QJsonObject &activity) {
  {
    std::lock_guard<std::mutex> lock(queueMutex);
    if (clear) {
      pendingClear = true;
      hasPendingActivity = false;
      pendingActivity = QJsonObject();
    } else {
      pendingActivity = activity;
      hasPendingActivity = true;
      pendingClear = false;
    }
  }
  if (commandEvent)
    SetEvent(commandEvent);
}

void DiscordIpc::Impl::waitForRetry() {
  std::unique_lock<std::mutex> lock(retryMutex);
  retryCv.wait_for(lock, std::chrono::milliseconds(retryIntervalMs), [this] { return quit.load(); });
}

void DiscordIpc::Impl::run() {
  emitStatus(QStringLiteral("waiting"));
  while (!quit.load()) {
    HANDLE pipe = connectAndHandshake();
    if (pipe == INVALID_HANDLE_VALUE) {
      if (quit.load())
        break;
      // A rejected handshake keeps the "error" status published by
      // connectAndHandshake(); anything else degrades to "unavailable".
      if (!lastAttemptRejected)
        emitStatus(QStringLiteral("unavailable"));
      waitForRetry();
      continue;
    }
    connected.store(true);
    emitStatus(QStringLiteral("connected"));
    serveConnection(pipe);
    connected.store(false);
    const bool intentional = quit.load();
    if (intentional && pipe != INVALID_HANDLE_VALUE) {
      // Best-effort cleanup so the activity disappears immediately on
      // shutdown: clear the activity, then close the RPC session.
      const qint64 pid = static_cast<quint64>(::GetCurrentProcessId());
      writeFrame(pipe, 1, compactJson(setActivityJson(pid, QJsonObject(), true)));
      writeFrame(pipe, 2, QByteArray());
    }
    if (pipe != INVALID_HANDLE_VALUE)
      CloseHandle(pipe);
    if (!intentional && !quit.load())
      emitStatus(QStringLiteral("unavailable"));
  }
}

HANDLE DiscordIpc::Impl::connectAndHandshake() {
  lastAttemptRejected = false;
  for (int instance = 0; instance < kPipeInstanceCount && !quit.load(); ++instance) {
    const QString name = pipeTemplate.arg(instance);
    HANDLE pipe = CreateFileW(reinterpret_cast<const wchar_t *>(name.utf16()), GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED,
                              nullptr);
    if (pipe == INVALID_HANDLE_VALUE)
      continue;  // No Discord pipe instance here; try the next one.
    QJsonObject handshake;
    handshake.insert(QStringLiteral("v"), 1);
    handshake.insert(QStringLiteral("client_id"), applicationId);
    if (!writeFrame(pipe, 0, compactJson(handshake))) {
      CloseHandle(pipe);
      continue;
    }
    // Wait for the READY frame (opcode 1) within the handshake deadline.
    ReadState state;
    state.header.resize(8);
    state.event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!state.event) {
      CloseHandle(pipe);
      return INVALID_HANDLE_VALUE;
    }
    QElapsedTimer deadline;
    deadline.start();
    bool ready = false;
    bool failure = false;
    while (!quit.load() && !ready && !failure && deadline.elapsed() < kHandshakeTimeoutMs) {
      postRead(pipe, state);
      if (state.failed) {
        failure = true;
        break;
      }
      HANDLE waitHandles[2] = {state.event, quitEvent};
      const DWORD waited =
          WaitForMultipleObjects(2, waitHandles, FALSE,
                                 static_cast<DWORD>(qMax(0, kHandshakeTimeoutMs - deadline.elapsed())));
      if (waited == WAIT_OBJECT_0) {
        int opcode = 0;
        QByteArray payload;
        const ReadOutcome outcome = finishRead(pipe, state, opcode, payload);
        if (outcome == ReadOutcome::Error) {
          failure = true;
        } else if (outcome == ReadOutcome::Frame) {
          const QJsonObject object = QJsonDocument::fromJson(payload).object();
          const QString command = object.value(QStringLiteral("cmd")).toString();
          const QString event = object.value(QStringLiteral("evt")).toString();
          if (opcode == 1 && event == QStringLiteral("READY")) {
            ready = true;
          } else if (command == QStringLiteral("ERROR")) {
            lastAttemptRejected = true;
            emitStatus(QStringLiteral("error"), errorTextFromFrame(object));
            failure = true;
          }
          // Any other frame: keep waiting until the deadline.
        }
        // Partial: loop posts the next read segment.
      } else if (waited == WAIT_OBJECT_0 + 1) {
        break;  // Shutdown during the handshake wait.
      } else if (waited == WAIT_TIMEOUT) {
        break;
      }
    }
    CloseHandle(state.event);
    if (quit.load()) {
      CloseHandle(pipe);
      return INVALID_HANDLE_VALUE;
    }
    if (ready) {
      // Subscribe to events (documented RPC command); best effort.
      QJsonObject subscribe;
      subscribe.insert(QStringLiteral("cmd"), QStringLiteral("SUBSCRIBE"));
      subscribe.insert(QStringLiteral("nonce"), newNonce());
      if (!writeFrame(pipe, 1, compactJson(subscribe))) {
        CloseHandle(pipe);
        continue;
      }
      return pipe;
    }
    if (!failure && !quit.load())
      emitStatus(QStringLiteral("unavailable"));
    CloseHandle(pipe);
  }
  return INVALID_HANDLE_VALUE;
}
void DiscordIpc::Impl::serveConnection(HANDLE pipe) {
  ReadState state;
  state.header.resize(8);
  state.event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  if (!state.event)
    return;
  postRead(pipe, state);
  bool disconnected = false;
  while (!quit.load() && !disconnected) {
    HANDLE handles[3] = {state.event, commandEvent, quitEvent};
    const DWORD waited = WaitForMultipleObjects(3, handles, FALSE, INFINITE);
    if (waited == WAIT_OBJECT_0 + 2)
      break;  // Shutdown requested.
    if (waited == WAIT_OBJECT_0 + 1) {
      if (!drainCommands(pipe)) {
        disconnected = true;
        break;
      }
      continue;  // Auto-reset event: re-check the queue / re-arm the wait.
    }
    // READ_OBJECT_0: a read segment completed (or failed).
    int opcode = 0;
    QByteArray payload;
    const ReadOutcome outcome = finishRead(pipe, state, opcode, payload);
    if (outcome == ReadOutcome::Error) {
      disconnected = true;
      break;
    }
    if (outcome == ReadOutcome::Partial) {
      postRead(pipe, state);
      continue;
    }
    if (opcode == 3) {
      // PING: the keep-alive PONG reply is mandatory, otherwise Discord
      // drops the RPC session.
      if (!writeFrame(pipe, 4, QByteArray())) {
        disconnected = true;
        break;
      }
    } else if (opcode == 2) {
      disconnected = true;  // Discord closed the session.
      break;
    } else if (opcode == 1) {
      const QJsonObject object = QJsonDocument::fromJson(payload).object();
      const QString command = object.value(QStringLiteral("cmd")).toString();
      if (command == QStringLiteral("ERROR"))
        emitStatus(QStringLiteral("error"), errorTextFromFrame(object));
      // DISPATCH (READY/EVENTS) and anything else: ignored on purpose.
    }
    // Commands queued while the read was pending go out now.
    if (!drainCommands(pipe)) {
      disconnected = true;
      break;
    }
    postRead(pipe, state);
  }
  CloseHandle(state.event);
}

bool DiscordIpc::Impl::drainCommands(HANDLE pipe) {
  const qint64 pid = static_cast<quint64>(::GetCurrentProcessId());
  for (;;) {
    QJsonObject activity;
    bool clear = false;
    {
      std::lock_guard<std::mutex> lock(queueMutex);
      if (hasPendingActivity) {
        activity = pendingActivity;
        hasPendingActivity = false;
      } else if (pendingClear) {
        clear = true;
        pendingClear = false;
      } else {
        break;
      }
    }
    if (!writeFrame(pipe, 1, compactJson(setActivityJson(pid, activity, clear))))
      return false;
    emitStatus(QStringLiteral("sent"));
  }
  return true;
}

void DiscordIpc::Impl::postRead(HANDLE pipe, ReadState &state) {
  char *destination = nullptr;
  DWORD count = 0;
  if (state.headerPos < 8) {
    destination = state.header.data() + state.headerPos;
    count = static_cast<DWORD>(8 - state.headerPos);
  } else {
    destination = state.payload.data() + state.payloadPos;
    count = static_cast<DWORD>(state.frameBytes - state.payloadPos);
  }
  ResetEvent(state.event);
  ZeroMemory(&state.overlapped, sizeof(OVERLAPPED));
  state.overlapped.hEvent = state.event;
  state.failed = false;
  if (!ReadFile(pipe, destination, count, nullptr, &state.overlapped)) {
    const DWORD error = GetLastError();
    if (error != ERROR_IO_PENDING)
      state.failed = true;
  }
}

DiscordIpc::Impl::ReadOutcome DiscordIpc::Impl::finishRead(HANDLE pipe, ReadState &state, int &opcode,
                                                           QByteArray &payload) {
  if (state.failed)
    return ReadOutcome::Error;
  DWORD transferred = 0;
  if (!GetOverlappedResult(pipe, &state.overlapped, &transferred, FALSE))
    return ReadOutcome::Error;  // Broken pipe or cancelled I/O.
  if (transferred == 0)
    return ReadOutcome::Error;  // The write end closed.
  if (state.headerPos < 8) {
    state.headerPos += transferred;
    if (state.headerPos < 8)
      return ReadOutcome::Partial;
    state.opcode = static_cast<int>(le32(state.header.constData()));
    state.frameBytes = static_cast<quint64>(le32(state.header.constData() + 4));
    if (state.frameBytes > static_cast<quint64>(kMaxFrameBytes))
      return ReadOutcome::Error;  // Corrupt length: drop the session.
    if (state.frameBytes == 0) {
      opcode = state.opcode;
      payload.clear();
      state.headerPos = 0;
      state.payloadPos = 0;
      state.frameBytes = 0;
      state.payload.clear();
      return ReadOutcome::Frame;
    }
    state.payload.resize(static_cast<int>(state.frameBytes));
    state.payloadPos = 0;
    return ReadOutcome::Partial;
  }
  state.payloadPos += transferred;
  if (state.payloadPos < state.frameBytes)
    return ReadOutcome::Partial;
  opcode = state.opcode;
  payload = state.payload.left(static_cast<int>(state.frameBytes));
  state.headerPos = 0;
  state.payloadPos = 0;
  state.frameBytes = 0;
  state.payload.clear();
  return ReadOutcome::Frame;
}