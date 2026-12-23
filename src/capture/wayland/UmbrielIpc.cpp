#include "capture/wayland/UmbrielIpc.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>

#include <algorithm>

namespace UmbrielIpc {

namespace {

constexpr int kTimeoutMs = 1000;

QString socketPath()
{
    const QString path = qEnvironmentVariable("UMBRIEL_SOCKET");
    if (!path.isEmpty())
        return path;
    const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    const QString display = qEnvironmentVariable("WAYLAND_DISPLAY");
    if (runtime.isEmpty() || display.isEmpty())
        return {};
    return runtime + QStringLiteral("/umbriel-") + display + QStringLiteral(".sock");
}

} // namespace

bool isRunning()
{
    const QString path = socketPath();
    return !path.isEmpty() && QFileInfo::exists(path);
}

QByteArray request(const QByteArray &command)
{
    if (!isRunning())
        return {};
    QLocalSocket socket;
    socket.connectToServer(socketPath());
    if (!socket.waitForConnected(kTimeoutMs))
        return {};
    socket.write("{\"cmd\":\"" + command + "\"}\n");
    if (!socket.waitForBytesWritten(kTimeoutMs))
        return {};
    // The answer is one line; it can arrive in pieces.
    while (!socket.canReadLine()) {
        if (!socket.waitForReadyRead(kTimeoutMs))
            return {};
    }
    return socket.readLine();
}

QList<WindowList::Window> visibleWindows(const QByteArray &answer)
{
    struct Candidate
    {
        WindowList::Window window;
        int layer = 0; // 0 = topmost group
    };
    QList<Candidate> candidates;
    const QJsonArray entries = QJsonDocument::fromJson(answer).object().value(QLatin1String("ok")).toArray();
    for (const QJsonValue &value : entries) {
        const QJsonObject entry = value.toObject();
        // "visible": on the active workspace (or pinned), not a hidden tab,
        // not minimized.
        if (!entry.value(QLatin1String("visible")).toBool())
            continue;
        const QRect rect(entry.value(QLatin1String("x")).toInt(), entry.value(QLatin1String("y")).toInt(),
                         entry.value(QLatin1String("w")).toInt(), entry.value(QLatin1String("h")).toInt());
        const QString id = entry.value(QLatin1String("id")).toString();
        if (rect.isEmpty() || id.isEmpty())
            continue;

        const bool floating = entry.value(QLatin1String("floating")).toBool();
        const bool fullscreen = entry.value(QLatin1String("fullscreen")).toBool();
        Candidate candidate;
        candidate.window.identifier = id;
        candidate.window.rect = rect;
        candidate.window.monitor = entry.value(QLatin1String("output")).toString();
        candidate.window.title = entry.value(QLatin1String("title")).toString();
        candidate.window.appClass = entry.value(QLatin1String("app_id")).toString();
        candidate.window.staysOnMonitor = !floating;
        if (!entry.value(QLatin1String("scratchpad")).toString().isEmpty())
            candidate.layer = 0;
        else if (entry.value(QLatin1String("pinned")).toBool())
            candidate.layer = 1;
        else if (fullscreen || floating)
            // Umbriel raises floating windows above a full-screen one when
            // they get the focus, and the other way round.
            candidate.layer = 2;
        else
            candidate.layer = 3;
        candidates.append(candidate);
    }

    // Stable: within a group the order of the list stays.
    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const Candidate &a, const Candidate &b) { return a.layer < b.layer; });
    QList<WindowList::Window> windows;
    for (const Candidate &candidate : std::as_const(candidates))
        windows.append(candidate.window);
    return windows;
}

} // namespace UmbrielIpc
