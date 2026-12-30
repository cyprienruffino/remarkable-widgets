// The widgets' model, storage and pictures, without xochitl: what the
// overlay (qml/Overlay.qml) shows, and what it places on pages.
#pragma once

#include <QHash>
#include <QImage>
#include <QList>
#include <QRectF>
#include <QString>

#include <optional>

namespace remarkable_widgets {

// A widget on a page. Its picture, placed on the page by xochitl, is what
// documents and their exports show; the overlay makes it respond to taps.
struct Widget {
    QString id;
    QString type;  // one of types()
    QString page;  // xochitl's page id
    double x = 0;  // the picture's center, in the page's scene units
    double y = 0;
    int value = 0;
    int layer = 0; // the page layer holding the picture
    double scale = 1; // its size, relative to its type's
};

// The kinds of widgets: their types, and what the menu calls them
struct Kind {
    QString type;
    QString label;
};
QList<Kind> kinds();
QStringList types();
bool isType(const QString &type);

// Sizes allowed, relative to a type's
constexpr double MIN_SCALE = 0.4;
constexpr double MAX_SCALE = 4;
double clampScale(double scale);

// A part of a widget that responds to taps, and what a tap there does:
// "minus", "plus", "toggle", "cycle", "set:<n>" (a track's nth box), "stamp"
struct Zone {
    QRectF rect;
    QString action;
};

// The size of a widget and its parts, in its picture's pixels (one per
// scene unit)
struct Geometry {
    QSize size;
    QList<Zone> zones;
    // The rect of the zone of action, or an empty one
    QRectF zone(const QString &action) const;
};
Geometry geometry(const QString &type, double scale = 1);

// The value of a widget of type, after a tap doing action; today, for
// stamps, in days since 1970-01-01
int next(const QString &type, int value, const QString &action, qint64 today);
// A value a widget of type can have, from any
int normalize(const QString &type, int value);
// The cycle tag's states
QStringList cycleLabels();

// The picture of w, carrying w (pictureText) in a text chunk: what other
// devices, copies of the page and xochitl's undo have of it
QImage render(const Widget &w);

// The text chunk of pictures, under this key: {"v": 1, id, type, value,
// scale}; and back, what of a widget a picture carries (not its page,
// place nor layer, which are the page's)
constexpr const char *TEXT_KEY = "remarkable-widgets";
// The key of pictures made before the plugin's rename, read all the same
constexpr const char *LEGACY_TEXT_KEY = "rewidgets";
QString pictureText(const Widget &w);
std::optional<Widget> fromPictureText(const QString &text);

// xochitl's ids (documents, pages, widgets) are UUIDs: anything else is
// refused, as they make file names
bool isId(const QString &id);

// The widgets of documents, a JSON file each, in dir: what this device
// knows of them, and when it last changed each page (ms since the epoch),
// to tell whether a page's file, written later, knows better
class Store {
public:
    explicit Store(QString dir);

    QList<Widget> widgets(const QString &document) const;
    qint64 changed(const QString &document, const QString &page) const;
    // Adds w (its id assigned), returning the id; empty if refused
    QString add(const QString &document, Widget w);
    // Changes the widget of w's id to w
    bool update(const QString &document, const Widget &w);
    bool remove(const QString &document, const QString &id);
    // The widgets of page, as read from its file of time at (none: the
    // page is forgotten)
    bool setPage(const QString &document, const QString &page, const QList<Widget> &widgets, qint64 at);

private:
    struct Data {
        QList<Widget> widgets;
        QHash<QString, qint64> changed;
    };
    Data load(const QString &document) const;
    bool save(const QString &document, const Data &data);
    QString file(const QString &document) const;
    QString m_dir;
};

} // namespace remarkable_widgets
