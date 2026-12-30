#include "remarkablewidgets.h"

#include "pagefile.h"

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QUrl>
#include <QUuid>

namespace remarkable_widgets {

// Changes with the pictures' drawing, for the cache not to keep old ones
constexpr int RENDER_VERSION = 7;

// Pictures are read by xochitl once placed: older ones are deleted
constexpr qint64 CACHE_DAYS = 2;

RemarkableWidgets::RemarkableWidgets(QString dataDir, QString cacheDir, QString xochitlDir, QObject *parent)
    : QObject(parent), m_store(std::move(dataDir)), m_cacheDir(std::move(cacheDir)), m_xochitlDir(std::move(xochitlDir))
{
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &path) {
        // Written by replacing it: watched again
        if (QFile::exists(path) && !m_watcher.files().contains(path)) m_watcher.addPath(path);
        bump();
    });
    // The page's file, when it doesn't exist yet
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &) { bump(); });
    pruneCache();
}

void RemarkableWidgets::setPlacing(const QString &type)
{
    const QString t = isType(type) ? type : QString();
    if (t == m_placing) return;
    m_placing = t;
    emit placingChanged();
}

void RemarkableWidgets::requestAdd(const QString &type)
{
    setPlacing(type);
}

void RemarkableWidgets::bump()
{
    ++m_revision;
    emit changed();
}

static QString pageFile(const QString &xochitlDir, const QString &document, const QString &page)
{
    return QString("%1/%2/%3.rm").arg(xochitlDir, document, page);
}

void RemarkableWidgets::refresh(const QString &document, const QString &page)
{
    const QString path = pageFile(m_xochitlDir, document, page);
    const QFileInfo info(path);
    if (!info.exists()) return;
    const qint64 written = info.lastModified().toMSecsSinceEpoch();
    if (written <= m_store.changed(document, page)) return;

    const auto pictures = readPage(path);
    if (!pictures) {
        if (!m_unreadable.contains(path)) {
            m_unreadable.insert(path);
            log("can't read the pictures of page " + page + ": its widgets are this device's");
        }
        return;
    }
    QList<Widget> widgets;
    QSet<QString> ids;
    const QString folder = QString("%1/%2/%3/").arg(m_xochitlDir, document, page);
    for (const PagePicture &p : *pictures) {
        QImageReader reader(folder + p.file);
        QString text = reader.text(TEXT_KEY);
        if (text.isEmpty()) text = reader.text(LEGACY_TEXT_KEY);
        auto w = fromPictureText(text);
        if (!w) continue;
        // A picture copied on the same page: another widget
        if (ids.contains(w->id))
            w->id = QUuid::createUuidV5(QUuid(w->id), p.file).toString(QUuid::WithoutBraces);
        ids.insert(w->id);
        w->page = page;
        w->x = p.rect.center().x();
        w->y = p.rect.center().y();
        w->layer = p.layer;
        // Resized by xochitl's own selection, perhaps
        const double base = geometry(w->type).size.width();
        if (base > 0) w->scale = clampScale(p.rect.width() / base);
        widgets.append(*w);
    }
    m_store.setPage(document, page, widgets, written);
}

void RemarkableWidgets::watch(const QString &document, const QString &page)
{
    const QString path = pageFile(m_xochitlDir, document, page);
    const QString folder = QFileInfo(path).path();
    QStringList stale = m_watcher.files() + m_watcher.directories();
    stale.removeAll(path);
    stale.removeAll(folder);
    if (!stale.isEmpty()) m_watcher.removePaths(stale);
    if (QFile::exists(path) && !m_watcher.files().contains(path)) m_watcher.addPath(path);
    if (QFileInfo(folder).isDir() && !m_watcher.directories().contains(folder)) m_watcher.addPath(folder);
}

QVariantList RemarkableWidgets::forPage(const QString &document, const QString &page)
{
    QVariantList out;
    if (!isId(document) || !isId(page)) return out;
    refresh(document, page);
    watch(document, page);
    for (const Widget &w : m_store.widgets(document)) {
        if (w.page != page) continue;
        const Geometry g = geometry(w.type, w.scale);
        QVariantList zones;
        for (const Zone &z : g.zones) zones.append(QVariantMap { { "rect", z.rect }, { "action", z.action } });
        out.append(QVariantMap { { "id", w.id }, { "type", w.type }, { "x", w.x }, { "y", w.y },
            { "value", normalize(w.type, w.value) }, { "layer", w.layer }, { "scale", w.scale },
            { "width", g.size.width() }, { "height", g.size.height() }, { "zones", zones } });
    }
    return out;
}

QVariantList RemarkableWidgets::kinds() const
{
    QVariantList out;
    for (const Kind &k : remarkable_widgets::kinds()) out.append(QVariantMap { { "type", k.type }, { "label", k.label } });
    return out;
}

QString RemarkableWidgets::label(const QString &type) const
{
    for (const Kind &k : remarkable_widgets::kinds())
        if (k.type == type) return k.label;
    return {};
}

int RemarkableWidgets::next(const QString &type, int value, const QString &action) const
{
    const qint64 today = QDate(1970, 1, 1).daysTo(QDate::currentDate());
    return remarkable_widgets::next(type, value, action, today);
}

QString RemarkableWidgets::add(const QString &document, const QString &page, const QString &type, double x, double y,
    int layer, double scale)
{
    Widget w;
    w.type = type;
    w.page = page;
    w.x = x;
    w.y = y;
    w.layer = layer;
    w.scale = scale;
    const QString id = m_store.add(document, w);
    if (!id.isEmpty()) bump();
    return id;
}

bool RemarkableWidgets::update(const QString &document, const QString &id, int value, double x, double y, double scale)
{
    for (Widget w : m_store.widgets(document))
        if (w.id == id) {
            w.value = normalize(w.type, value);
            w.x = x;
            w.y = y;
            w.scale = scale;
            const bool ok = m_store.update(document, w);
            if (ok) bump();
            return ok;
        }
    return false;
}

bool RemarkableWidgets::forget(const QString &document, const QString &id)
{
    const bool ok = m_store.remove(document, id);
    if (ok) bump();
    return ok;
}

QString RemarkableWidgets::picture(const QString &id, const QString &type, int value, double scale)
{
    if (!isId(id) || !isType(type)) return {};
    Widget w;
    w.id = id;
    w.type = type;
    w.value = normalize(type, value);
    w.scale = remarkable_widgets::clampScale(scale);
    const QString path = QString("%1/%2-%3-%4-r%5.png")
                             .arg(m_cacheDir, id)
                             .arg(w.value)
                             .arg(qRound(w.scale * 1000))
                             .arg(RENDER_VERSION);
    if (!QFile::exists(path)) {
        QDir().mkpath(m_cacheDir);
        const QString part = path + ".part";
        if (!render(w).save(part, "PNG") || !QFile::rename(part, path)) {
            QFile::remove(part);
            return {};
        }
    }
    return QUrl::fromLocalFile(path).toString();
}

QSizeF RemarkableWidgets::size(const QString &type, double scale) const
{
    return geometry(type, scale).size;
}

double RemarkableWidgets::clampScale(double scale) const
{
    return remarkable_widgets::clampScale(scale);
}

void RemarkableWidgets::pruneCache()
{
    const QDateTime old = QDateTime::currentDateTime().addDays(-CACHE_DAYS);
    const auto files = QDir(m_cacheDir).entryInfoList({ "*.png", "*.part" }, QDir::Files);
    for (const QFileInfo &f : files)
        if (f.lastModified() < old) QFile::remove(f.filePath());
}

void RemarkableWidgets::log(const QString &message) const
{
    qInfo("[remarkable-widgets] %s", qUtf8Printable(message));
}

} // namespace remarkable_widgets
