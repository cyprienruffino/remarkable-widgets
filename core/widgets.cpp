#include "widgets.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QFontMetricsF>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>

namespace rewidgets {

QStringList types()
{
    return { "counter-horizontal", "counter-vertical" };
}

bool isType(const QString &type)
{
    return types().contains(type);
}

// How much bigger than the base sizes below widgets are drawn, at scale 1
constexpr double SCALE = 1.5;

double clampScale(double scale)
{
    if (!(scale > 0)) return 1;
    return qBound(MIN_SCALE, scale, MAX_SCALE);
}

Geometry geometry(const QString &type, double scale)
{
    const double k = SCALE * clampScale(scale);
    const auto r = [k](double x, double y, double w, double h) { return QRectF(x * k, y * k, w * k, h * k); };
    // Buttons of 90 by 90, around a field of 140 for 4 digits, 10 apart
    if (type == "counter-vertical")
        return { QSize(qRound(150 * k), qRound(320 * k)), r(5, 225, 140, 90), r(5, 115, 140, 90), r(5, 5, 140, 90) };
    return { QSize(qRound(350 * k), qRound(100 * k)), r(5, 5, 90, 90), r(105, 5, 140, 90), r(255, 5, 90, 90) };
}

static void drawText(QPainter &p, const QRectF &box, const QString &text, int pixelSize)
{
    QFont f;
    f.setPixelSize(pixelSize);
    f.setBold(true);
    // Shrinks long values to the box
    while (f.pixelSize() > 12 && QFontMetricsF(f).horizontalAdvance(text) > box.width() - box.height() / 6)
        f.setPixelSize(f.pixelSize() - 2);
    p.setFont(f);
    p.drawText(box, Qt::AlignCenter, text);
}

QImage render(const Widget &w)
{
    const Geometry g = geometry(w.type, w.scale);
    const double k = SCALE * clampScale(w.scale);
    QImage img(g.size, QImage::Format_ARGB32);
    // Next to transparent, for ink under a widget to stay visible through its
    // pictures, but not quite: xochitl finds a picture by its pixels, and
    // doesn't find it where they are transparent
    img.fill(QColor(255, 255, 255, 5));
    {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(Qt::black, 4 * k));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(g.minus, 14 * k, 14 * k);
        p.drawRoundedRect(g.plus, 14 * k, 14 * k);
        p.drawRect(g.field);
        // The signs drawn, not typed: the same in every font
        const auto sign = [&](const QRectF &r, bool plus) {
            const QPointF c = r.center();
            const double arm = 18 * k;
            p.setPen(QPen(Qt::black, 7 * k, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(c + QPointF(-arm, 0), c + QPointF(arm, 0));
            if (plus) p.drawLine(c + QPointF(0, -arm), c + QPointF(0, arm));
        };
        sign(g.minus, false);
        sign(g.plus, true);
        p.setPen(Qt::black);
        drawText(p, g.field, QString::number(w.value), qRound(g.field.height() * 0.62));
    }
    img.setText(TEXT_KEY, pictureText(w));
    return img;
}

QString pictureText(const Widget &w)
{
    return QString::fromUtf8(QJsonDocument(QJsonObject { { "v", 1 }, { "id", w.id }, { "type", w.type },
        { "value", w.value }, { "scale", clampScale(w.scale) } }).toJson(QJsonDocument::Compact));
}

std::optional<Widget> fromPictureText(const QString &text)
{
    const QJsonObject o = QJsonDocument::fromJson(text.toUtf8()).object();
    if (o.value("v").toInt() != 1) return std::nullopt;
    Widget w;
    w.id = o.value("id").toString();
    w.type = o.value("type").toString();
    w.value = o.value("value").toInt();
    w.scale = clampScale(o.value("scale").toDouble(1));
    if (!isId(w.id) || !isType(w.type)) return std::nullopt;
    return w;
}

bool isId(const QString &id)
{
    static const QRegularExpression re("^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$");
    return re.match(id).hasMatch();
}

Store::Store(QString dir) : m_dir(std::move(dir)) { }

QString Store::file(const QString &document) const
{
    return m_dir + "/" + document + ".json";
}

static QJsonObject toJson(const Widget &w)
{
    return { { "id", w.id }, { "type", w.type }, { "page", w.page }, { "x", w.x }, { "y", w.y },
        { "value", w.value }, { "layer", w.layer }, { "scale", w.scale } };
}

static Widget fromJson(const QJsonObject &o)
{
    return { o.value("id").toString(), o.value("type").toString(), o.value("page").toString(),
        o.value("x").toDouble(), o.value("y").toDouble(), o.value("value").toInt(), o.value("layer").toInt(),
        clampScale(o.value("scale").toDouble(1)) };
}

Store::Data Store::load(const QString &document) const
{
    Data data;
    if (!isId(document)) return data;
    QFile f(file(document));
    if (!f.open(QIODevice::ReadOnly)) return data;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    for (const QJsonValue &v : root.value("widgets").toArray()) {
        const Widget w = fromJson(v.toObject());
        if (isId(w.id) && isType(w.type) && isId(w.page)) data.widgets.append(w);
    }
    const QJsonObject changed = root.value("changed").toObject();
    for (auto it = changed.begin(); it != changed.end(); ++it)
        if (isId(it.key())) data.changed.insert(it.key(), qint64(it.value().toDouble()));
    return data;
}

bool Store::save(const QString &document, const Data &data)
{
    if (!isId(document)) return false;
    if (data.widgets.isEmpty() && data.changed.isEmpty()) {
        QFile::remove(file(document));
        return true;
    }
    QJsonArray list;
    for (const Widget &w : data.widgets) list.append(toJson(w));
    QJsonObject changed;
    for (auto it = data.changed.begin(); it != data.changed.end(); ++it) changed.insert(it.key(), double(it.value()));
    QDir().mkpath(m_dir);
    QSaveFile f(file(document));
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(QJsonObject { { "widgets", list }, { "changed", changed } }).toJson());
    return f.commit();
}

QList<Widget> Store::widgets(const QString &document) const
{
    return load(document).widgets;
}

qint64 Store::changed(const QString &document, const QString &page) const
{
    return load(document).changed.value(page, 0);
}

QString Store::add(const QString &document, Widget w)
{
    if (!isId(document) || !isType(w.type) || !isId(w.page)) return {};
    w.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    w.scale = clampScale(w.scale);
    Data data = load(document);
    data.widgets.append(w);
    data.changed.insert(w.page, QDateTime::currentMSecsSinceEpoch());
    return save(document, data) ? w.id : QString();
}

bool Store::update(const QString &document, const Widget &changed)
{
    Data data = load(document);
    for (Widget &w : data.widgets)
        if (w.id == changed.id && isType(changed.type) && w.page == changed.page) {
            w = changed;
            w.scale = clampScale(w.scale);
            data.changed.insert(w.page, QDateTime::currentMSecsSinceEpoch());
            return save(document, data);
        }
    return false;
}

bool Store::remove(const QString &document, const QString &id)
{
    Data data = load(document);
    for (qsizetype i = 0; i < data.widgets.size(); ++i)
        if (data.widgets[i].id == id) {
            data.changed.insert(data.widgets[i].page, QDateTime::currentMSecsSinceEpoch());
            data.widgets.removeAt(i);
            return save(document, data);
        }
    return false;
}

bool Store::setPage(const QString &document, const QString &page, const QList<Widget> &widgets, qint64 at)
{
    if (!isId(document) || !isId(page)) return false;
    Data data = load(document);
    data.widgets.removeIf([&](const Widget &w) { return w.page == page; });
    for (Widget w : widgets) {
        w.page = page;
        if (isId(w.id) && isType(w.type)) data.widgets.append(w);
    }
    data.changed.insert(page, at);
    return save(document, data);
}

} // namespace rewidgets
