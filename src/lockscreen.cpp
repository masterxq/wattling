// SPDX-License-Identifier: GPL-3.0-or-later
#include "lockscreen.h"

#include <QGuiApplication>
#include <QWindow>
#include <cstring>

#include "wayland-kde-lockscreen-overlay-v1-client-protocol.h"

namespace wattling {

namespace {

void global(void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t)
{
    if (!std::strcmp(interface, kde_lockscreen_overlay_v1_interface.name))
        *static_cast<kde_lockscreen_overlay_v1 **>(data) = static_cast<kde_lockscreen_overlay_v1 *>(
            wl_registry_bind(registry, name, &kde_lockscreen_overlay_v1_interface, 1));
}

void globalRemove(void *, wl_registry *, uint32_t)
{
}

const wl_registry_listener listener = {global, globalRemove};

}

bool showAboveLockScreen(QWindow *window)
{
    auto *app = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (!app)
        return false;
    // The window id of the Wayland platform is the wl_surface
    auto *surface = reinterpret_cast<wl_surface *>(window->winId());
    if (!surface || std::strcmp(wl_proxy_get_class(reinterpret_cast<wl_proxy *>(surface)), "wl_surface"))
        return false;

    wl_display *display = app->display();
    wl_event_queue *queue = wl_display_create_queue(display);
    auto *wrapped = static_cast<wl_display *>(wl_proxy_create_wrapper(display));
    wl_proxy_set_queue(reinterpret_cast<wl_proxy *>(wrapped), queue);
    wl_registry *registry = wl_display_get_registry(wrapped);
    wl_proxy_wrapper_destroy(wrapped);
    kde_lockscreen_overlay_v1 *overlay = nullptr;
    wl_registry_add_listener(registry, &listener, &overlay);
    wl_display_roundtrip_queue(display, queue);
    if (overlay) {
        kde_lockscreen_overlay_v1_allow(overlay, surface);
        kde_lockscreen_overlay_v1_destroy(overlay);
    }
    wl_registry_destroy(registry);
    wl_display_flush(display);
    wl_event_queue_destroy(queue);
    return overlay != nullptr;
}

}
