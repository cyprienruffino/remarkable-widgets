// The widgets' model, storage and pictures, without xochitl: what the
// overlay (qml/Overlay.qml) shows, and what it places on pages.
#pragma once

#include <QImage>
#include <QList>
#include <QRectF>
#include <QString>

#include <optional>

namespace rewidgets {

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
};

QStringList types();
bool isType(const QString &type);

// The parts of a widget, in its picture's pixels (one per scene unit)
struct Geometry {
    QSize size;
    QRectF minus, field, plus;
};
Geometry geometry(const QString &type);

// The picture of a widget showing value
QImage render(const QString &type, int value);

// xochitl's ids (documents, pages, widgets) are UUIDs: anything else is
// refused, as they make file names
bool isId(const QString &id);

// The widgets of documents, a JSON file each, in dir
class Store {
public:
    explicit Store(QString dir);

    QList<Widget> widgets(const QString &document) const;
    // Adds w (its id assigned), returning the id; empty if refused
    QString add(const QString &document, Widget w);
    bool setValue(const QString &document, const QString &id, int value);
    bool remove(const QString &document, const QString &id);

private:
    QString file(const QString &document) const;
    bool save(const QString &document, const QList<Widget> &widgets);
    QString m_dir;
};

} // namespace rewidgets
