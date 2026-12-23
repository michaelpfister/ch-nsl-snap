#include "capture/wayland/SwayIpc.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>

#include <cstring>

namespace SwayIpc {

namespace {

constexpr int kTimeoutMs = 1000;

// Every message starts with this text, then the payload's length and the
// message type, both 32 bits in the machine's byte order.
constexpr char kMagic[] = "i3-ipc";
constexpr qsizetype kMagicSize = 6;
constexpr qsizetype kHeaderSize = kMagicSize + 8;

QRect rectOf(const QJsonValue &value)
{
    const QJsonObject rect = value.toObject();
    return QRect(rect.value(QLatin1String("x")).toInt(), rect.value(QLatin1String("y")).toInt(),
                 rect.value(QLatin1String("width")).toInt(), rect.value(QLatin1String("height")).toInt());
}

// Adds the visible windows in and below `node`, topmost first.
void collect(const QJsonObject &node, QString monitor, bool floating, QList<WindowList::Window> &windows)
{
    if (node.value(QLatin1String("type")).toString() == QLatin1String("output"))
        monitor = node.value(QLatin1String("name")).toString();

    const QJsonArray floatingNodes = node.value(QLatin1String("floating_nodes")).toArray();
    for (qsizetype i = floatingNodes.size() - 1; i >= 0; --i)
        collect(floatingNodes[i].toObject(), monitor, true, windows);
    const QJsonArray nodes = node.value(QLatin1String("nodes")).toArray();
    for (const QJsonValue &child : nodes)
        collect(child.toObject(), monitor, floating, windows);

    // Only windows have an identifier and "visible".
    const QString id = node.value(QLatin1String("foreign_toplevel_identifier")).toString();
    if (id.isEmpty() || !node.value(QLatin1String("visible")).toBool())
        return;
    // "rect" includes the border; "window_rect" is the contents inside it.
    const QRect outer = rectOf(node.value(QLatin1String("rect")));
    const QRect inner = rectOf(node.value(QLatin1String("window_rect")));
    const QRect rect = inner.isEmpty() ? outer : inner.translated(outer.topLeft());
    if (rect.isEmpty())
        return;
    WindowList::Window window;
    window.identifier = id;
    window.rect = rect;
    window.monitor = monitor;
    window.title = node.value(QLatin1String("name")).toString();
    window.appClass = node.value(QLatin1String("app_id")).toString();
    if (window.appClass.isEmpty()) // X11 windows
        window.appClass = node.value(QLatin1String("window_properties")).toObject()
                              .value(QLatin1String("class")).toString();
    window.staysOnMonitor = !floating;
    windows.append(window);
}

} // namespace

bool isRunning()
{
    return !qEnvironmentVariableIsEmpty("SWAYSOCK");
}

QByteArray request(uint32_t type)
{
    if (!isRunning())
        return {};
    QLocalSocket socket;
    socket.connectToServer(qEnvironmentVariable("SWAYSOCK"));
    if (!socket.waitForConnected(kTimeoutMs))
        return {};
    const uint32_t noPayload = 0;
    QByteArray message(kMagic, kMagicSize);
    message.append(reinterpret_cast<const char *>(&noPayload), sizeof(noPayload));
    message.append(reinterpret_cast<const char *>(&type), sizeof(type));
    socket.write(message);
    if (!socket.waitForBytesWritten(kTimeoutMs))
        return {};

    // The answer has the same header; the connection stays open after it.
    QByteArray answer;
    const auto readUntil = [&](qsizetype size) {
        while (answer.size() < size) {
            if (socket.bytesAvailable() == 0 && !socket.waitForReadyRead(kTimeoutMs))
                return false;
            answer += socket.readAll();
        }
        return true;
    };
    if (!readUntil(kHeaderSize) || !answer.startsWith(kMagic))
        return {};
    uint32_t length = 0;
    std::memcpy(&length, answer.constData() + kMagicSize, sizeof(length));
    if (!readUntil(kHeaderSize + qsizetype(length)))
        return {};
    return answer.mid(kHeaderSize, length);
}

QList<WindowList::Window> visibleWindows(const QByteArray &tree)
{
    QList<WindowList::Window> windows;
    collect(QJsonDocument::fromJson(tree).object(), {}, false, windows);
    return windows;
}

} // namespace SwayIpc
