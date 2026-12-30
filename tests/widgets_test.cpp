// The core's tests: the store, the pictures, the page files, the singleton
#include "pagefile.h"
#include "remarkablewidgets.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImageReader>
#include <QTemporaryDir>
#include <QThread>
#include <QUrl>

#include <cmath>
#include <cstdio>

using namespace remarkable_widgets;

static int failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                      \
        }                                                                    \
    } while (0)

static const QString DOC = "65878f98-7a18-451f-b9fc-97b0730d4062";
static const QString PAGE = "ce06cdf3-b5a0-4335-b2b8-6499c6dac4e3";
static const QString PAGE2 = "0a1b2c3d-0000-4000-8000-000000000002";
static const QString WIDGET = "0a1b2c3d-0000-4000-8000-0000000000aa";

// The fixture: a page of xochitl 3.29 with two pictures, a vertical
// counter centered on (0, 1647.29) and a horizontal one on (0, 1327.29)
static const QString FIXTURE = QStringLiteral(TESTS_DATA "/two-pictures.rm");
static const QString FIXTURE_PAGE = "c15e2390-3969-4824-9b40-7f658f5d54a7";
static const QString VERTICAL_FILE = "7526c08a-559d-44c7-ba95-128257339ba3.png";
static const QString HORIZONTAL_FILE = "b85895c6-73e8-4fe5-ae3d-e47c25cdef4f.png";

static bool near(double a, double b) { return std::abs(a - b) < 0.01; }

static Widget widget(const QString &type, const QString &page, double x, double y, int value = 0, int layer = 0,
    double scale = 1)
{
    Widget w;
    w.type = type;
    w.page = page;
    w.x = x;
    w.y = y;
    w.value = value;
    w.layer = layer;
    w.scale = scale;
    return w;
}

// Dark pixels in r of img
static int ink(const QImage &img, const QRectF &r)
{
    int n = 0;
    for (int y = int(r.top()); y < int(r.bottom()); ++y)
        for (int x = int(r.left()); x < int(r.right()); ++x)
            if (qAlpha(img.pixel(x, y)) > 128 && qGray(img.pixel(x, y)) < 100) ++n;
    return n;
}

static QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QTemporaryDir tmp;

    // Ids: UUIDs only, as they make file names
    CHECK(isId(DOC) && !isId("../x") && !isId("") && !isId(DOC.toUpper()) && !isId(DOC + "/a"));

    // The store
    {
        Store s(tmp.path() + "/data");
        CHECK(s.widgets(DOC).isEmpty() && s.changed(DOC, PAGE) == 0);
        const qint64 before = QDateTime::currentMSecsSinceEpoch();
        const QString a = s.add(DOC, widget("counter-horizontal", PAGE, 10, 20));
        const QString b = s.add(DOC, widget("counter-vertical", PAGE2, -5, 7.5, 0, 1, 2));
        CHECK(isId(a) && isId(b) && a != b);
        CHECK(s.changed(DOC, PAGE) >= before && s.changed(DOC, PAGE2) >= before);
        CHECK(s.add(DOC, widget("slider", PAGE, 0, 0)).isEmpty());
        CHECK(s.add("../etc", widget("counter-vertical", PAGE, 0, 0)).isEmpty());
        CHECK(s.add(DOC, widget("counter-vertical", "page", 0, 0)).isEmpty());
        Widget changed = s.widgets(DOC)[0];
        changed.value = -4;
        changed.x = 30;
        changed.scale = 100; // too big: clamped
        CHECK(s.update(DOC, changed));
        Widget unknown = changed;
        unknown.id = WIDGET;
        CHECK(!s.update(DOC, unknown));
        // Kept on disk
        const QList<Widget> list = Store(tmp.path() + "/data").widgets(DOC);
        CHECK(list.size() == 2);
        CHECK(list[0].id == a && list[0].value == -4 && list[0].x == 30 && list[0].y == 20 && list[0].page == PAGE);
        CHECK(list[0].scale == MAX_SCALE);
        CHECK(list[1].type == "counter-vertical" && list[1].layer == 1 && list[1].y == 7.5 && list[1].scale == 2);
        // A page's widgets, as its file has them
        Widget read = widget("counter-vertical", "ignored", 1, 2, 9);
        read.id = WIDGET;
        CHECK(s.setPage(DOC, PAGE, { read }, 1234));
        CHECK(s.changed(DOC, PAGE) == 1234);
        const QList<Widget> after = s.widgets(DOC);
        CHECK(after.size() == 2 && after[0].id == b && after[1].id == WIDGET && after[1].page == PAGE);
        CHECK(s.remove(DOC, WIDGET) && !s.remove(DOC, WIDGET));
        CHECK(s.widgets(DOC).size() == 1 && s.changed(DOC, PAGE) > 1234);
    }

    // The pictures, of every type and at sizes: their size, their parts,
    // and a picture for each value
    for (const QString &type : types())
        for (const double scale : { 1.0, 0.5, 2.0 }) {
            const Geometry g = geometry(type, scale);
            Widget w = widget(type, PAGE, 0, 0, 0, 0, scale);
            w.id = WIDGET;
            const QImage img = render(w);
            CHECK(!g.size.isEmpty() && img.size() == g.size && !g.zones.isEmpty());
            // Next to transparent but for its lines, and nowhere quite
            const int a = qAlpha(img.pixel(1, 1));
            CHECK(a > 0 && a < 10);
            bool clear = false;
            for (int y = 0; y < img.height(); ++y)
                for (int x = 0; x < img.width(); ++x) clear |= qAlpha(img.pixel(x, y)) == 0;
            CHECK(!clear);
            CHECK(ink(img, QRectF(QPointF(0, 0), QSizeF(g.size))) > 100 * scale * scale);
            // Parts inside the picture, apart
            const QRectF all(QPointF(0, 0), QSizeF(g.size));
            for (qsizetype i = 0; i < g.zones.size(); ++i) {
                CHECK(all.contains(g.zones[i].rect));
                for (qsizetype j = i + 1; j < g.zones.size(); ++j)
                    CHECK(!g.zones[i].rect.intersects(g.zones[j].rect));
            }
            // A tap on any part changes the picture, or would from another value
            for (const Zone &z : g.zones) {
                Widget after = w;
                after.value = next(type, w.value, z.action, 20000);
                if (after.value == w.value) after.value = next(type, 3, z.action, 20000);
                CHECK(after.value != w.value || type == "tally");
                if (after.value != w.value) CHECK(render(after) != img);
            }
        }
    // Unknown types: no geometry, a picture all the same
    CHECK(geometry("slider").size.isEmpty() && geometry("slider").zones.isEmpty());
    CHECK(!render(widget("slider", PAGE, 0, 0)).isNull());
    // Long values fit in a counter's field
    {
        Widget w = widget("counter-horizontal", PAGE, 0, 0, -123456);
        const QImage big = render(w);
        CHECK(ink(big, QRectF(105 * 1.5 + 8, 5 * 1.5 + 8, 140 * 1.5 - 16, 90 * 1.5 - 16)) > 100);
    }
    // 50% bigger than the base sizes, at scale 1; scaled, the parts too
    CHECK(geometry("counter-horizontal").size == QSize(525, 150) && geometry("counter-vertical").size == QSize(225, 480));
    CHECK(geometry("counter-horizontal", 2).size == QSize(1050, 300));
    CHECK(geometry("counter-horizontal", 2).zone("plus") == QRectF(255 * 3, 5 * 3, 90 * 3, 90 * 3));
    CHECK(geometry("counter-horizontal").zone("minus").center().x() < geometry("counter-horizontal").zone("plus").center().x());
    CHECK(geometry("counter-vertical").zone("plus").center().y() < geometry("counter-vertical").zone("minus").center().y());
    CHECK(geometry("checkbox").zone("nope").isEmpty());

    // Taps
    CHECK(next("counter-horizontal", 3, "minus", 0) == 2 && next("counter-vertical", 3, "plus", 0) == 4);
    CHECK(next("counter-horizontal", 0, "minus", 0) == -1);
    CHECK(next("checkbox", 0, "toggle", 0) == 1 && next("checkbox", 1, "toggle", 0) == 0 && normalize("checkbox", 5) == 1);
    CHECK(next("cycle", 0, "cycle", 0) == 1 && next("cycle", 1, "cycle", 0) == 2 && next("cycle", 2, "cycle", 0) == 0);
    CHECK(normalize("cycle", -1) == 2 && normalize("cycle", 7) == 1 && cycleLabels().size() == 3);
    CHECK(next("track", 0, "set:3", 0) == 3 && next("track", 3, "set:3", 0) == 2 && next("track", 1, "set:1", 0) == 0);
    CHECK(next("track", 4, "set:2", 0) == 2 && next("track", 0, "set:9", 0) == 5 && next("track", 2, "set:x", 0) == 2);
    CHECK(normalize("track", -1) == 0 && normalize("track", 99) == 5);
    CHECK(next("tally", 0, "minus", 0) == 0 && next("tally", 4, "plus", 0) == 5 && next("tally", 4, "minus", 0) == 3);
    CHECK(next("date", 0, "stamp", 20000) == 20000 && next("date", 19000, "stamp", 20000) == 20000 && normalize("date", -4) == 0);
    CHECK(next("checkbox", 1, "plus", 0) == 1 && next("counter-horizontal", 5, "", 0) == 5);
    // Many marks, as a number
    CHECK(render(widget("tally", PAGE, 0, 0, 21)) != render(widget("tally", PAGE, 0, 0, 20)));
    // Kinds: a label each
    CHECK(kinds().size() == types().size() && kinds()[2].label == "Checkbox");
    CHECK(clampScale(0) == 1 && clampScale(-2) == 1 && clampScale(std::nan("")) == 1 && clampScale(0.01) == MIN_SCALE);

    // The text pictures carry, through a PNG
    {
        Widget w = widget("counter-vertical", PAGE, 0, 0, -3, 0, 1.25);
        w.id = WIDGET;
        const QString path = tmp.path() + "/carried.png";
        CHECK(render(w).save(path, "PNG"));
        const auto back = fromPictureText(QImageReader(path).text(TEXT_KEY));
        CHECK(back && back->id == WIDGET && back->type == "counter-vertical" && back->value == -3 && back->scale == 1.25);
        CHECK(!fromPictureText(""));
        CHECK(!fromPictureText(R"({"v":2,"id":"0a1b2c3d-0000-4000-8000-0000000000aa","type":"counter-vertical"})"));
        CHECK(!fromPictureText(R"({"v":1,"id":"../x","type":"counter-vertical"})"));
        CHECK(!fromPictureText(R"({"v":1,"id":"0a1b2c3d-0000-4000-8000-0000000000aa","type":"slider"})"));
        // A picture of the probe, before this format: not a widget
        CHECK(!fromPictureText(R"({"probe":"tEXt survives","type":"counter-horizontal","value":1})"));
    }

    // Page files
    {
        const QByteArray data = readAll(FIXTURE);
        CHECK(!data.isEmpty());
        const auto pictures = parsePage(data);
        CHECK(pictures && pictures->size() == 2);
        if (pictures && pictures->size() == 2) {
            const PagePicture &v = (*pictures)[0], &h = (*pictures)[1];
            CHECK(v.file == VERTICAL_FILE && h.file == HORIZONTAL_FILE && v.layer == 0 && h.layer == 0);
            CHECK(near(v.rect.left(), -112.5) && near(v.rect.width(), 225) && near(v.rect.height(), 480));
            CHECK(near(v.rect.center().y(), 1647.29));
            CHECK(near(h.rect.left(), -262.5) && near(h.rect.width(), 525) && near(h.rect.height(), 150));
            CHECK(near(h.rect.center().y(), 1327.29));
        }
        // Not page files
        CHECK(!parsePage(""));
        CHECK(!parsePage("reMarkable .lines file, version=5          "));
        CHECK(!parsePage(QByteArray(400, 'x')));
        // Cut short: no crash, and no half page taken for the page
        for (qsizetype n = 44; n < data.size(); n += 7) {
            const auto cut = parsePage(data.left(n));
            CHECK(!cut || cut->size() <= 2);
        }
        // Bytes changed: no crash
        for (qsizetype i = 44; i < data.size(); i += 3) {
            QByteArray broken = data;
            broken[i] = char(broken[i] ^ 0x5a);
            parsePage(broken);
        }
        // Only the header: a page without pictures
        const auto empty = parsePage("reMarkable .lines file, version=6          ");
        CHECK(empty && empty->isEmpty());
    }

    // The singleton
    {
        const QString xochitl = tmp.path() + "/xochitl";
        RemarkableWidgets r(tmp.path() + "/data2", tmp.path() + "/cache", xochitl);
        int changes = 0;
        QObject::connect(&r, &RemarkableWidgets::changed, [&] { ++changes; });
        const QString id = r.add(DOC, PAGE, "counter-vertical", 1, 2, 0, 1);
        CHECK(isId(id) && changes == 1 && r.revision() == 1);
        CHECK(r.forPage(DOC, PAGE2).isEmpty());
        const QVariantList l = r.forPage(DOC, PAGE);
        CHECK(l.size() == 1 && l[0].toMap()["width"].toDouble() == 225);
        const QVariantList zones = l[0].toMap()["zones"].toList();
        CHECK(zones.size() == 2 && zones[0].toMap()["action"] == "minus"
            && zones[0].toMap()["rect"].toRectF() == geometry("counter-vertical").zone("minus"));
        CHECK(r.label("date") == "Date stamp" && r.label("nope").isEmpty() && r.kinds().size() == types().size());
        CHECK(r.next("track", 2, "set:2") == 1 && r.next("date", 0, "stamp") > 20000);
        // Values stored as their type allows
        const QString box = r.add(DOC, PAGE2, "checkbox", 0, 0, 0, 1);
        CHECK(r.update(DOC, box, 9, 0, 0, 1) && r.forPage(DOC, PAGE2)[0].toMap()["value"].toInt() == 1);
        CHECK(r.update(DOC, id, 7, 5, 6, 2));
        const QVariantMap m = r.forPage(DOC, PAGE)[0].toMap();
        CHECK(m["value"].toInt() == 7 && m["x"].toDouble() == 5 && m["scale"].toDouble() == 2 && m["width"].toDouble() == 450);
        const QString url = r.picture(id, "counter-vertical", 7, 2);
        const QImage pic(QUrl(url).toLocalFile());
        CHECK(!pic.isNull() && pic.size() == geometry("counter-vertical", 2).size);
        const auto carried = fromPictureText(QImageReader(QUrl(url).toLocalFile()).text(TEXT_KEY));
        CHECK(carried && carried->id == id && carried->value == 7);
        CHECK(r.picture(id, "counter-vertical", 7, 2) == url);
        CHECK(r.picture(id, "nope", 1, 1).isEmpty() && r.picture("../x", "counter-vertical", 1, 1).isEmpty());
        CHECK(r.forget(DOC, id) && changes == 5 && r.forPage(DOC, PAGE).isEmpty());

        r.setPlacing("counter-horizontal");
        CHECK(r.placing() == "counter-horizontal");
        r.setPlacing("slider");
        CHECK(r.placing().isEmpty());

        // A document without widgets, its page read: no file kept
        {
            const QString other = "0a1b2c3d-0000-4000-8000-0000000000cc";
            CHECK(QDir().mkpath(xochitl + "/" + other + "/" + FIXTURE_PAGE));
            CHECK(QFile::copy(FIXTURE, xochitl + "/" + other + "/" + FIXTURE_PAGE + ".rm"));
            CHECK(r.forPage(other, FIXTURE_PAGE).isEmpty());
            CHECK(!QFile::exists(tmp.path() + "/data2/" + other + ".json"));
        }

        // A page whose file, written later, has two widgets' pictures
        CHECK(QDir().mkpath(xochitl + "/" + DOC + "/" + FIXTURE_PAGE));
        CHECK(QFile::copy(FIXTURE, xochitl + "/" + DOC + "/" + FIXTURE_PAGE + ".rm"));
        Widget v = widget("counter-vertical", FIXTURE_PAGE, 0, 0, 5);
        v.id = WIDGET;
        CHECK(render(v).save(xochitl + "/" + DOC + "/" + FIXTURE_PAGE + "/" + VERTICAL_FILE, "PNG"));
        // The other picture: no widget's
        QImage plain(10, 10, QImage::Format_ARGB32);
        plain.fill(Qt::white);
        CHECK(plain.save(xochitl + "/" + DOC + "/" + FIXTURE_PAGE + "/" + HORIZONTAL_FILE, "PNG"));
        const QVariantList fromFile = r.forPage(DOC, FIXTURE_PAGE);
        CHECK(fromFile.size() == 1);
        if (fromFile.size() == 1) {
            const QVariantMap f = fromFile[0].toMap();
            CHECK(f["id"].toString() == WIDGET && f["value"].toInt() == 5 && near(f["y"].toDouble(), 1647.29));
            CHECK(near(f["x"].toDouble(), 0) && near(f["scale"].toDouble(), 1));
        }
        // Changed here since: this device's widgets, until the file is
        // written again
        CHECK(r.update(DOC, WIDGET, 6, 0, 1647.29, 1));
        CHECK(r.forPage(DOC, FIXTURE_PAGE)[0].toMap()["value"].toInt() == 6);
        QThread::msleep(20);
        QFile page(xochitl + "/" + DOC + "/" + FIXTURE_PAGE + ".rm");
        CHECK(page.open(QIODevice::ReadWrite) && page.setFileTime(QDateTime::currentDateTime().addSecs(1), QFileDevice::FileModificationTime));
        page.close();
        CHECK(r.forPage(DOC, FIXTURE_PAGE)[0].toMap()["value"].toInt() == 5);

        // A picture made before the rename, under the old key: a widget too
        Widget h = widget("counter-horizontal", FIXTURE_PAGE, 0, 0, 9);
        h.id = "0a1b2c3d-0000-4000-8000-0000000000bb";
        QImage old = render(h);
        old.setText(TEXT_KEY, QString());
        old.setText(LEGACY_TEXT_KEY, pictureText(h));
        CHECK(old.save(xochitl + "/" + DOC + "/" + FIXTURE_PAGE + "/" + HORIZONTAL_FILE, "PNG"));
        CHECK(page.open(QIODevice::ReadWrite) && page.setFileTime(QDateTime::currentDateTime().addSecs(2), QFileDevice::FileModificationTime));
        page.close();
        const QVariantList both = r.forPage(DOC, FIXTURE_PAGE);
        CHECK(both.size() == 2 && both.last().toMap()["value"].toInt() == 9 && both.last().toMap()["type"] == "counter-horizontal");
    }

    if (failures) std::fprintf(stderr, "%d failure(s)\n", failures);
    else std::printf("all passed\n");
    return failures ? 1 : 0;
}
