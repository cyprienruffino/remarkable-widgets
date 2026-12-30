#include "widgets.h"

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

// How much bigger than the base sizes below widgets are drawn
constexpr double SCALE = 1.5;

static QRectF scaled(double x, double y, double w, double h)
{
    return QRectF(x * SCALE, y * SCALE, w * SCALE, h * SCALE);
}

Geometry geometry(const QString &type)
{
    // Buttons of 90 by 90, around a field of 140 for 4 digits, 10 apart
    if (type == "counter-vertical")
        return { QSize(qRound(150 * SCALE), qRound(320 * SCALE)),
            scaled(5, 225, 140, 90), scaled(5, 115, 140, 90), scaled(5, 5, 140, 90) };
    return { QSize(qRound(350 * SCALE), qRound(100 * SCALE)),
        scaled(5, 5, 90, 90), scaled(105, 5, 140, 90), scaled(255, 5, 90, 90) };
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

QImage render(const QString &type, int value)
{
    const Geometry g = geometry(type);
    QImage img(g.size, QImage::Format_ARGB32);
    // Next to transparent, for ink under a widget to stay visible through its
    // pictures, but not quite: xochitl finds a picture by its pixels, and
    // doesn't find it where they are transparent
    img.fill(QColor(255, 255, 255, 5));
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(Qt::black, 4 * SCALE));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(g.minus, 14 * SCALE, 14 * SCALE);
    p.drawRoundedRect(g.plus, 14 * SCALE, 14 * SCALE);
    p.drawRect(g.field);
    // The signs drawn, not typed: the same in every font
    const auto sign = [&](const QRectF &r, bool plus) {
        const QPointF c = r.center();
        const double arm = 18 * SCALE;
        p.setPen(QPen(Qt::black, 7 * SCALE, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(c + QPointF(-arm, 0), c + QPointF(arm, 0));
        if (plus) p.drawLine(c + QPointF(0, -arm), c + QPointF(0, arm));
    };
    sign(g.minus, false);
    sign(g.plus, true);
    p.setPen(Qt::black);
    drawText(p, g.field, QString::number(value), qRound(g.field.height() * 0.62));
    return img;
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

QList<Widget> Store::widgets(const QString &document) const
{
    QList<Widget> out;
    if (!isId(document)) return out;
    QFile f(file(document));
    if (!f.open(QIODevice::ReadOnly)) return out;
    const QJsonArray list = QJsonDocument::fromJson(f.readAll()).object().value("widgets").toArray();
    for (const QJsonValue &v : list) {
        const QJsonObject o = v.toObject();
        Widget w { o.value("id").toString(), o.value("type").toString(), o.value("page").toString(),
            o.value("x").toDouble(), o.value("y").toDouble(), o.value("value").toInt(), o.value("layer").toInt() };
        if (isId(w.id) && isType(w.type) && isId(w.page)) out.append(w);
    }
    return out;
}

bool Store::save(const QString &document, const QList<Widget> &widgets)
{
    QJsonArray list;
    for (const Widget &w : widgets)
        list.append(QJsonObject { { "id", w.id }, { "type", w.type }, { "page", w.page },
            { "x", w.x }, { "y", w.y }, { "value", w.value }, { "layer", w.layer } });
    QDir().mkpath(m_dir);
    QSaveFile f(file(document));
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(QJsonObject { { "widgets", list } }).toJson());
    return f.commit();
}

QString Store::add(const QString &document, Widget w)
{
    if (!isId(document) || !isType(w.type) || !isId(w.page)) return {};
    w.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QList<Widget> list = widgets(document);
    list.append(w);
    return save(document, list) ? w.id : QString();
}

bool Store::setValue(const QString &document, const QString &id, int value)
{
    QList<Widget> list = widgets(document);
    for (Widget &w : list)
        if (w.id == id) {
            w.value = value;
            return save(document, list);
        }
    return false;
}

bool Store::remove(const QString &document, const QString &id)
{
    QList<Widget> list = widgets(document);
    const auto n = list.size();
    list.removeIf([&](const Widget &w) { return w.id == id; });
    if (list.size() == n) return false;
    if (list.isEmpty()) return QFile::remove(file(document));
    return save(document, list);
}

} // namespace rewidgets
