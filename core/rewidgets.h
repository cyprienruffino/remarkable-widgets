// The QML singleton (ReWidgets, in rewidgets 1.0): the store and the
// pictures, for the overlay.
#pragma once

#include "widgets.h"

#include <QObject>
#include <QVariant>

namespace rewidgets {

class ReWidgets : public QObject {
    Q_OBJECT
    // Changes with every change of the store, for bindings
    Q_PROPERTY(int revision READ revision NOTIFY changed)

public:
    explicit ReWidgets(QString dataDir, QString cacheDir, QObject *parent = nullptr);

    int revision() const { return m_revision; }

    // The widgets of a page: [{id, type, x, y, value, layer, width, height,
    // minus, field, plus}] (the parts are rects in the picture's pixels)
    Q_INVOKABLE QVariantList forPage(const QString &document, const QString &page) const;
    Q_INVOKABLE QString add(const QString &document, const QString &page, const QString &type, double x, double y, int layer);
    Q_INVOKABLE bool setValue(const QString &document, const QString &id, int value);
    Q_INVOKABLE bool forget(const QString &document, const QString &id);
    // The picture of a widget showing value, as a file URL
    Q_INVOKABLE QString picture(const QString &type, int value);
    Q_INVOKABLE QSizeF size(const QString &type) const;
    Q_INVOKABLE void log(const QString &message) const;

signals:
    void changed();

private:
    void bump();
    Store m_store;
    QString m_cacheDir;
    int m_revision = 0;
};

} // namespace rewidgets
