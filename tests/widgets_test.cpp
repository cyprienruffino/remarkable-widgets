// The core's tests: the store, the pictures, the singleton
#include "rewidgets.h"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QTemporaryDir>
#include <QUrl>

#include <cstdio>

using namespace rewidgets;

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

// Dark pixels in r of img
static int ink(const QImage &img, const QRectF &r)
{
    int n = 0;
    for (int y = int(r.top()); y < int(r.bottom()); ++y)
        for (int x = int(r.left()); x < int(r.right()); ++x)
            if (qAlpha(img.pixel(x, y)) > 128 && qGray(img.pixel(x, y)) < 100) ++n;
    return n;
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
        CHECK(s.widgets(DOC).isEmpty());
        const QString a = s.add(DOC, Widget { {}, "counter-horizontal", PAGE, 10, 20, 0, 0 });
        const QString b = s.add(DOC, Widget { {}, "counter-vertical", PAGE2, -5, 7.5, 3, 1 });
        CHECK(isId(a) && isId(b) && a != b);
        CHECK(s.add(DOC, Widget { {}, "slider", PAGE, 0, 0, 0, 0 }).isEmpty());
        CHECK(s.add("../etc", Widget { {}, "counter-vertical", PAGE, 0, 0, 0, 0 }).isEmpty());
        CHECK(s.add(DOC, Widget { {}, "counter-vertical", "page", 0, 0, 0, 0 }).isEmpty());
        CHECK(s.setValue(DOC, a, -4));
        CHECK(!s.setValue(DOC, PAGE, 1));
        // Kept on disk
        const QList<Widget> list = Store(tmp.path() + "/data").widgets(DOC);
        CHECK(list.size() == 2);
        CHECK(list[0].id == a && list[0].value == -4 && list[0].x == 10 && list[0].y == 20 && list[0].page == PAGE);
        CHECK(list[1].type == "counter-vertical" && list[1].layer == 1 && list[1].y == 7.5);
        CHECK(s.remove(DOC, a) && !s.remove(DOC, a));
        CHECK(s.widgets(DOC).size() == 1);
        // The last one gone, the file is too
        CHECK(s.remove(DOC, b) && !QFile::exists(tmp.path() + "/data/" + DOC + ".json"));
    }

    // The pictures: their size, ink in the field and both buttons
    for (const QString &type : types()) {
        const Geometry g = geometry(type);
        const QImage img = render(type, 42);
        CHECK(img.size() == g.size);
        // Next to transparent but for its lines, and nowhere quite
        const int a = qAlpha(img.pixel(int(g.plus.center().x()) + 30, int(g.plus.center().y()) + 30));
        CHECK(a > 0 && a < 10);
        bool clear = false;
        for (int y = 0; y < img.height(); ++y)
            for (int x = 0; x < img.width(); ++x) clear |= qAlpha(img.pixel(x, y)) == 0;
        CHECK(!clear);
        CHECK(ink(img, g.field.adjusted(8, 8, -8, -8)) > 100);
        CHECK(ink(img, g.minus.adjusted(8, 8, -8, -8)) > 50);
        CHECK(ink(img, g.plus.adjusted(8, 8, -8, -8)) > ink(img, g.minus.adjusted(8, 8, -8, -8)));
        // Parts inside the picture, apart
        const QRectF all(QPointF(0, 0), QSizeF(g.size));
        CHECK(all.contains(g.minus) && all.contains(g.field) && all.contains(g.plus));
        CHECK(!g.minus.intersects(g.field) && !g.plus.intersects(g.field));
        // Long values fit in the field
        const QImage big = render(type, -123456);
        CHECK(ink(big, g.field.adjusted(8, 8, -8, -8)) > 100);
        CHECK(ink(big, QRectF(g.field.left() + 1, g.field.top() + 8, 3, g.field.height() - 16)) > 0); // its border
    }
    // 50% bigger than the base sizes
    CHECK(geometry("counter-horizontal").size == QSize(525, 150) && geometry("counter-vertical").size == QSize(225, 480));
    CHECK(geometry("counter-horizontal").minus.center().x() < geometry("counter-horizontal").plus.center().x());
    CHECK(geometry("counter-vertical").plus.center().y() < geometry("counter-vertical").minus.center().y());

    // The singleton
    {
        ReWidgets r(tmp.path() + "/data2", tmp.path() + "/cache");
        int changes = 0;
        QObject::connect(&r, &ReWidgets::changed, [&] { ++changes; });
        const QString id = r.add(DOC, PAGE, "counter-vertical", 1, 2, 0);
        CHECK(isId(id) && changes == 1 && r.revision() == 1);
        CHECK(r.forPage(DOC, PAGE2).isEmpty());
        const QVariantList l = r.forPage(DOC, PAGE);
        CHECK(l.size() == 1 && l[0].toMap()["width"].toDouble() == 225 && l[0].toMap()["plus"].toRectF() == geometry("counter-vertical").plus);
        CHECK(r.setValue(DOC, id, 7) && r.forPage(DOC, PAGE)[0].toMap()["value"].toInt() == 7);
        const QString url = r.picture("counter-vertical", 7);
        const QImage pic(QUrl(url).toLocalFile());
        CHECK(!pic.isNull() && pic.size() == geometry("counter-vertical").size);
        CHECK(r.picture("counter-vertical", 7) == url);
        CHECK(r.picture("nope", 1).isEmpty());
        CHECK(r.forget(DOC, id) && changes == 3 && r.forPage(DOC, PAGE).isEmpty());
    }

    if (failures) std::fprintf(stderr, "%d failure(s)\n", failures);
    else std::printf("all passed\n");
    return failures ? 1 : 0;
}
