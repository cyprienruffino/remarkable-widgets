// The QML singleton (RemarkableWidgets, in remarkable.widgets 1.0): the widgets of pages and
// their pictures, for the overlay.
//
// A page's widgets are its pictures carrying a widget (pictureText): what
// the page's file (<page>.rm, in xochitl's folder) has, when it was written
// after this device last changed them; else what this device knows (the
// store), xochitl writing the file some time after a change. The page's
// file is watched: written again (xochitl saved, synced, undid, moved a
// picture), its widgets are read again.
#pragma once

#include "widgets.h"

#include <QFileSystemWatcher>
#include <QObject>
#include <QSet>
#include <QVariant>

namespace remarkable_widgets {

class RemarkableWidgets : public QObject {
    Q_OBJECT
    // Changes with every change of the widgets, for bindings
    Q_PROPERTY(int revision READ revision NOTIFY changed)
    // The type of widget waiting for a tap on the page, to be added there;
    // empty when none
    Q_PROPERTY(QString placing READ placing WRITE setPlacing NOTIFY placingChanged)

public:
    RemarkableWidgets(QString dataDir, QString cacheDir, QString xochitlDir, QObject *parent = nullptr);

    int revision() const { return m_revision; }
    QString placing() const { return m_placing; }
    void setPlacing(const QString &type);

    // From the document view's menu: a widget of type to place
    Q_INVOKABLE void requestAdd(const QString &type);

    // The kinds of widgets, for the menu: [{type, label}]
    Q_INVOKABLE QVariantList kinds() const;
    Q_INVOKABLE QString label(const QString &type) const;

    // The widgets of a page: [{id, type, x, y, value, layer, scale, width,
    // height, zones: [{rect, action}]}] (rects in the picture's pixels);
    // watches the page's file
    Q_INVOKABLE QVariantList forPage(const QString &document, const QString &page);
    // The value of a widget of type after a tap doing action
    Q_INVOKABLE int next(const QString &type, int value, const QString &action) const;
    Q_INVOKABLE QString add(const QString &document, const QString &page, const QString &type, double x, double y,
        int layer, double scale);
    // Changes the widget of id: its value, center, scale
    Q_INVOKABLE bool update(const QString &document, const QString &id, int value, double x, double y, double scale);
    Q_INVOKABLE bool forget(const QString &document, const QString &id);
    // The picture of a widget, as a file URL
    Q_INVOKABLE QString picture(const QString &id, const QString &type, int value, double scale);
    Q_INVOKABLE QSizeF size(const QString &type, double scale) const;
    Q_INVOKABLE double clampScale(double scale) const;
    Q_INVOKABLE void log(const QString &message) const;

signals:
    void changed();
    void placingChanged();

private:
    void bump();
    void refresh(const QString &document, const QString &page);
    void watch(const QString &document, const QString &page);
    void pruneCache();

    Store m_store;
    QString m_cacheDir;
    QString m_xochitlDir;
    QFileSystemWatcher m_watcher;
    QSet<QString> m_unreadable; // page files not read, logged once
    QString m_placing;
    int m_revision = 0;
};

} // namespace remarkable_widgets
