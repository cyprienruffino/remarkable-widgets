// The xovi extension: registers the singleton (RemarkableWidgets, in
// remarkable.widgets 1.0), adds the patch loading the overlay to xochitl's, and its QML.
#include "remarkablewidgets.h"
#include "xovi.h"

#include <QDir>
#include <QFileInfo>
#include <QQmlEngine>

// The overlay's QML, compiled in (rcc -g cpp, up to its registration code)
#include "resources.cpp"

bool qRegisterResourceData(int version, const unsigned char *tree, const unsigned char *name, const unsigned char *data);

using remarkable_widgets::RemarkableWidgets;

extern "C" void _xovi_construct()
{
    qmlRegisterSingletonType<RemarkableWidgets>("remarkable.widgets", 1, 0, "RemarkableWidgets", [](QQmlEngine *, QJSEngine *) -> QObject * {
        static RemarkableWidgets *widgets = nullptr;
        if (!widgets) {
            const QString data = "/home/root/.local/share/remarkable-widgets";
            // Its data before the plugin's rename, moved once
            const QString old = "/home/root/.local/share/rewidgets";
            if (!QFileInfo::exists(data) && QFileInfo(old).isDir()) QDir().rename(old, data);
            widgets = new RemarkableWidgets(data, "/home/root/.cache/remarkable-widgets",
                "/home/root/.local/share/remarkable/xochitl");
        }
        QQmlEngine::setObjectOwnership(widgets, QQmlEngine::CppOwnership);
        return widgets;
    });
    qt_resource_rebuilder$qmldiff_add_external_diff(r$overlayDiff, "remarkable-widgets: the overlay in the document view");
    // As AppLoad does: qmldiff may process our QML, but can't fill slots yet
    qt_resource_rebuilder$qmldiff_disable_slots_while_processing();
    qRegisterResourceData(3, qt_resource_struct, qt_resource_name, qt_resource_data);
    qt_resource_rebuilder$qmldiff_enable_slots_while_processing();
}
