#include "capture/wayland/WindowList.h"

#include "capture/wayland/HyprlandIpc.h"
#include "capture/wayland/SwayIpc.h"
#include "capture/wayland/UmbrielIpc.h"
#include "capture/wayland/WaylandFreeze.h"

namespace WindowList {

bool isAvailable()
{
    if (HyprlandIpc::isRunning() && WaylandFreeze::canCaptureHyprlandWindows())
        return true;
    return (UmbrielIpc::isRunning() || SwayIpc::isRunning()) && WaylandFreeze::canCaptureWindows();
}

QList<Window> visibleWindows()
{
    if (HyprlandIpc::isRunning() && WaylandFreeze::canCaptureHyprlandWindows())
        return HyprlandIpc::visibleWindows(HyprlandIpc::request("j/clients"), HyprlandIpc::request("j/monitors"));
    if (!WaylandFreeze::canCaptureWindows())
        return {};
    if (UmbrielIpc::isRunning())
        return UmbrielIpc::visibleWindows(UmbrielIpc::request("windows"));
    if (SwayIpc::isRunning())
        return SwayIpc::visibleWindows(SwayIpc::request(SwayIpc::kGetTree));
    return {};
}

} // namespace WindowList
