// The xovi extension: registers the singleton (ReWidgets, in rewidgets
// 1.0), adds the patch loading the overlay to xochitl's, and its QML.
#include "rewidgets.h"
#include "xovi.h"

#include <QQmlEngine>

// The overlay's QML, compiled in (rcc -g cpp, up to its registration code)
#include "resources.cpp"

bool qRegisterResourceData(int version, const unsigned char *tree, const unsigned char *name, const unsigned char *data);

using rewidgets::ReWidgets;

extern "C" void _xovi_construct()
{
    qmlRegisterSingletonType<ReWidgets>("rewidgets", 1, 0, "ReWidgets", [](QQmlEngine *, QJSEngine *) -> QObject * {
        static ReWidgets *widgets = nullptr;
        if (!widgets) widgets = new ReWidgets("/home/root/.local/share/rewidgets", "/home/root/.cache/rewidgets",
                "/home/root/.local/share/remarkable/xochitl");
        QQmlEngine::setObjectOwnership(widgets, QQmlEngine::CppOwnership);
        return widgets;
    });
    qt_resource_rebuilder$qmldiff_add_external_diff(r$overlayDiff, "reWidgets: the overlay in the document view");
    // As AppLoad does: qmldiff may process our QML, but can't fill slots yet
    qt_resource_rebuilder$qmldiff_disable_slots_while_processing();
    qRegisterResourceData(3, qt_resource_struct, qt_resource_name, qt_resource_data);
    qt_resource_rebuilder$qmldiff_enable_slots_while_processing();
}
