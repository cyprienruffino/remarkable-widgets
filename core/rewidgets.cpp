#include "rewidgets.h"

#include <QDir>
#include <QFile>
#include <QUrl>

namespace rewidgets {

// Changes with the pictures' drawing, for the cache not to keep old ones
constexpr int RENDER_VERSION = 4;

ReWidgets::ReWidgets(QString dataDir, QString cacheDir, QObject *parent)
    : QObject(parent), m_store(std::move(dataDir)), m_cacheDir(std::move(cacheDir))
{
}

void ReWidgets::setRemoving(bool removing)
{
    if (removing == m_removing) return;
    m_removing = removing;
    emit removingChanged();
}

void ReWidgets::requestAdd(const QString &type)
{
    if (isType(type)) emit addRequested(type);
}

void ReWidgets::bump()
{
    ++m_revision;
    emit changed();
}

QVariantList ReWidgets::forPage(const QString &document, const QString &page) const
{
    QVariantList out;
    for (const Widget &w : m_store.widgets(document)) {
        if (w.page != page) continue;
        const Geometry g = geometry(w.type);
        out.append(QVariantMap { { "id", w.id }, { "type", w.type }, { "x", w.x }, { "y", w.y },
            { "value", w.value }, { "layer", w.layer },
            { "width", g.size.width() }, { "height", g.size.height() },
            { "minus", g.minus }, { "field", g.field }, { "plus", g.plus } });
    }
    return out;
}

QString ReWidgets::add(const QString &document, const QString &page, const QString &type, double x, double y, int layer)
{
    const QString id = m_store.add(document, Widget { {}, type, page, x, y, 0, layer });
    if (!id.isEmpty()) bump();
    return id;
}

bool ReWidgets::setValue(const QString &document, const QString &id, int value)
{
    const bool ok = m_store.setValue(document, id, value);
    if (ok) bump();
    return ok;
}

bool ReWidgets::forget(const QString &document, const QString &id)
{
    const bool ok = m_store.remove(document, id);
    if (ok) bump();
    return ok;
}

QString ReWidgets::picture(const QString &type, int value)
{
    if (!isType(type)) return {};
    // xochitl copies the picture into the document: the file is only read
    const QString path = QString("%1/%2-%3-r%4.png").arg(m_cacheDir, type).arg(value).arg(RENDER_VERSION);
    if (!QFile::exists(path)) {
        QDir().mkpath(m_cacheDir);
        const QString part = path + ".part";
        if (!render(type, value).save(part, "PNG") || !QFile::rename(part, path)) {
            QFile::remove(part);
            return {};
        }
    }
    return QUrl::fromLocalFile(path).toString();
}

QSizeF ReWidgets::size(const QString &type) const
{
    return geometry(type).size;
}

void ReWidgets::log(const QString &message) const
{
    qInfo("[reWidgets] %s", qUtf8Printable(message));
}

} // namespace rewidgets
