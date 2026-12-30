#include "widgets.h"

#include <QDate>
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

namespace remarkable_widgets {

QList<Kind> kinds()
{
    return {
        { "counter-horizontal", "Horizontal counter" },
        { "counter-vertical", "Vertical counter" },
        { "checkbox", "Checkbox" },
        { "cycle", "Status tag" },
        { "track", "Track boxes" },
        { "tally", "Tally" },
        { "date", "Date stamp" },
    };
}

QStringList types()
{
    QStringList out;
    for (const Kind &k : kinds()) out.append(k.type);
    return out;
}

bool isType(const QString &type)
{
    return types().contains(type);
}

// How much bigger than the base sizes below widgets are drawn, at scale 1
constexpr double SCALE = 1.5;

// Track boxes, and tally marks shown (more are written as a number)
constexpr int TRACK_BOXES = 5;
constexpr int TALLY_MARKS = 20;

double clampScale(double scale)
{
    if (!(scale > 0)) return 1;
    return qBound(MIN_SCALE, scale, MAX_SCALE);
}

QRectF Geometry::zone(const QString &action) const
{
    for (const Zone &z : zones)
        if (z.action == action) return z.rect;
    return {};
}

Geometry geometry(const QString &type, double scale)
{
    const double k = SCALE * clampScale(scale);
    const auto r = [k](double x, double y, double w, double h) { return QRectF(x * k, y * k, w * k, h * k); };
    const auto size = [k](double w, double h) { return QSize(qRound(w * k), qRound(h * k)); };
    // Buttons of 90 by 90, around a field of 140 for 4 digits, 10 apart
    if (type == "counter-horizontal")
        return { size(350, 100), { { r(5, 5, 90, 90), "minus" }, { r(255, 5, 90, 90), "plus" } } };
    if (type == "counter-vertical")
        return { size(150, 320), { { r(5, 225, 140, 90), "minus" }, { r(5, 5, 140, 90), "plus" } } };
    if (type == "checkbox")
        return { size(100, 100), { { r(0, 0, 100, 100), "toggle" } } };
    if (type == "cycle")
        return { size(240, 90), { { r(0, 0, 240, 90), "cycle" } } };
    if (type == "track") {
        Geometry g { size(10 + TRACK_BOXES * 80, 90), {} };
        for (int i = 0; i < TRACK_BOXES; ++i) g.zones.append({ r(5 + i * 80, 5, 80, 80), QString("set:%1").arg(i + 1) });
        return g;
    }
    if (type == "tally")
        return { size(400, 100), { { r(0, 0, 300, 100), "plus" }, { r(305, 5, 90, 90), "minus" } } };
    if (type == "date")
        return { size(300, 90), { { r(0, 0, 300, 90), "stamp" } } };
    return { QSize(), {} };
}

QStringList cycleLabels()
{
    return { "To do", "Doing", "Done" };
}

int normalize(const QString &type, int value)
{
    if (type == "checkbox") return value ? 1 : 0;
    if (type == "cycle") return ((value % 3) + 3) % 3;
    if (type == "track") return qBound(0, value, TRACK_BOXES);
    if (type == "tally" || type == "date") return qMax(0, value);
    return value;
}

int next(const QString &type, int value, const QString &action, qint64 today)
{
    value = normalize(type, value);
    int out = value;
    if (action == "minus") out = value - 1;
    else if (action == "plus") out = value + 1;
    else if (action == "toggle") out = value ? 0 : 1;
    else if (action == "cycle") out = value + 1;
    else if (action == "stamp") out = int(today);
    else if (action.startsWith("set:")) {
        // A box tapped fills the track up to it; the last one filled, tapped,
        // empties
        bool ok = false;
        const int n = action.mid(4).toInt(&ok);
        if (ok) out = value == n ? n - 1 : n;
    }
    return normalize(type, out);
}

static void drawText(QPainter &p, const QRectF &box, const QString &text, int pixelSize, bool bold = true)
{
    QFont f;
    f.setPixelSize(pixelSize);
    f.setBold(bold);
    // Shrinks long values to the box
    while (f.pixelSize() > 12 && QFontMetricsF(f).horizontalAdvance(text) > box.width() - box.height() / 6)
        f.setPixelSize(f.pixelSize() - 2);
    p.setFont(f);
    p.drawText(box, Qt::AlignCenter, text);
}

static QString dateText(int days)
{
    return QDate(1970, 1, 1).addDays(days).toString("d MMM yyyy");
}

QImage render(const Widget &w)
{
    const Geometry g = geometry(w.type, w.scale);
    const double k = SCALE * clampScale(w.scale);
    const int value = normalize(w.type, w.value);
    QImage img(g.size.isEmpty() ? QSize(1, 1) : g.size, QImage::Format_ARGB32);
    // Next to transparent, for ink under a widget to stay visible through its
    // pictures, but not quite: xochitl finds a picture by its pixels, and
    // doesn't find it where they are transparent
    img.fill(QColor(255, 255, 255, 5));
    {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        const QPen line(Qt::black, 4 * k, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        const QPen thick(Qt::black, 7 * k, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(line);
        p.setBrush(Qt::NoBrush);
        // The signs drawn, not typed: the same in every font
        const auto sign = [&](const QRectF &r, bool plus) {
            const QPointF c = r.center();
            const double arm = 18 * k;
            p.setPen(thick);
            p.drawLine(c + QPointF(-arm, 0), c + QPointF(arm, 0));
            if (plus) p.drawLine(c + QPointF(0, -arm), c + QPointF(0, arm));
            p.setPen(line);
        };
        const auto button = [&](const QRectF &r, bool plus) {
            p.drawRoundedRect(r, 14 * k, 14 * k);
            sign(r, plus);
        };

        if (w.type == "counter-horizontal" || w.type == "counter-vertical") {
            const QRectF minus = g.zone("minus"), plus = g.zone("plus");
            const QRectF field = w.type == "counter-vertical" ? QRectF(5 * k, 115 * k, 140 * k, 90 * k)
                                                              : QRectF(105 * k, 5 * k, 140 * k, 90 * k);
            button(minus, false);
            button(plus, true);
            p.drawRect(field);
            drawText(p, field, QString::number(value), qRound(field.height() * 0.62));
        } else if (w.type == "checkbox") {
            const QRectF box(12 * k, 12 * k, 76 * k, 76 * k);
            p.drawRoundedRect(box, 8 * k, 8 * k);
            if (value) {
                p.setPen(QPen(Qt::black, 9 * k, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.drawPolyline(QPolygonF { box.topLeft() + QPointF(16 * k, 40 * k), box.topLeft() + QPointF(32 * k, 58 * k),
                    box.topLeft() + QPointF(62 * k, 18 * k) });
            }
        } else if (w.type == "cycle") {
            const QRectF tag(5 * k, 5 * k, 230 * k, 80 * k);
            // Outlined, half-filled, filled: told apart without reading
            if (value == 2) p.setBrush(Qt::black);
            p.drawRoundedRect(tag, 40 * k, 40 * k);
            p.setBrush(Qt::NoBrush);
            const QRectF dot(tag.left() + 22 * k, tag.center().y() - 14 * k, 28 * k, 28 * k);
            if (value == 0) p.drawEllipse(dot);
            else if (value == 1) {
                p.drawEllipse(dot);
                p.setBrush(Qt::black);
                p.drawPie(dot, 90 * 16, 180 * 16);
                p.setBrush(Qt::NoBrush);
            }
            p.setPen(value == 2 ? Qt::white : Qt::black);
            const QRectF text = value == 2 ? tag : tag.adjusted(60 * k, 0, -10 * k, 0);
            drawText(p, text, cycleLabels().value(value), qRound(34 * k));
        } else if (w.type == "track") {
            for (int i = 0; i < TRACK_BOXES; ++i) {
                const QRectF box = g.zones[i].rect.adjusted(6 * k, 6 * k, -6 * k, -6 * k);
                p.setBrush(i < value ? QBrush(Qt::black) : Qt::NoBrush);
                p.drawRoundedRect(box, 6 * k, 6 * k);
            }
        } else if (w.type == "tally") {
            const QRectF marks = g.zone("plus").adjusted(10 * k, 10 * k, -10 * k, -10 * k);
            p.drawRect(g.zone("plus").adjusted(5 * k, 5 * k, -5 * k, -5 * k));
            button(g.zone("minus"), false);
            if (value > TALLY_MARKS) {
                drawText(p, marks, QString::number(value), qRound(marks.height() * 0.7));
            } else {
                // Groups of five: four strokes, struck through
                const double group = marks.width() / 4, step = group / 6;
                p.setPen(QPen(Qt::black, 5 * k, Qt::SolidLine, Qt::RoundCap));
                for (int i = 0; i < value; ++i) {
                    const int n = i / 5, m = i % 5;
                    const double left = marks.left() + n * group + step;
                    const double top = marks.top() + 8 * k, bottom = marks.bottom() - 8 * k;
                    if (m < 4) {
                        const double x = left + m * step;
                        p.drawLine(QPointF(x, top), QPointF(x, bottom));
                    } else {
                        p.drawLine(QPointF(left - step * 0.6, bottom - 10 * k), QPointF(left + 3.6 * step, top + 10 * k));
                    }
                }
            }
        } else if (w.type == "date") {
            const QRectF box(5 * k, 5 * k, 290 * k, 80 * k);
            p.drawRoundedRect(box, 10 * k, 10 * k);
            if (value > 0) {
                drawText(p, box, dateText(value), qRound(36 * k));
            } else {
                // Not dated yet: a line to date on
                p.setPen(QPen(Qt::black, 3 * k, Qt::DashLine));
                p.drawLine(QPointF(box.left() + 30 * k, box.center().y() + 14 * k), QPointF(box.right() - 30 * k, box.center().y() + 14 * k));
            }
        }
    }
    img.setText(TEXT_KEY, pictureText(w));
    return img;
}

QString pictureText(const Widget &w)
{
    return QString::fromUtf8(QJsonDocument(QJsonObject { { "v", 1 }, { "id", w.id }, { "type", w.type },
        { "value", normalize(w.type, w.value) }, { "scale", clampScale(w.scale) } }).toJson(QJsonDocument::Compact));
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
    w.value = normalize(w.type, w.value);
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
    bool any = false;
    for (Widget w : widgets) {
        w.page = page;
        if (isId(w.id) && isType(w.type)) {
            data.widgets.append(w);
            any = true;
        }
    }
    // A page without widgets needs no time: its file, newer, says so. A
    // document without any keeps no file
    if (any) data.changed.insert(page, at);
    else data.changed.remove(page);
    return save(document, data);
}

} // namespace remarkable_widgets
