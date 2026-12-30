#include "pagefile.h"

#include <QFile>
#include <QHash>
#include <QPair>

#include <cstring>
#include <limits>

namespace remarkable_widgets {

namespace {

const QByteArray HEADER = QByteArrayLiteral("reMarkable .lines file, version=6          ");

using Id = QPair<int, quint64>;
const Id ROOT { 0, 1 };

// Reads data[pos, end); any read past end fails the reader, for good
struct Reader {
    const QByteArray &data;
    qsizetype pos, end;
    bool ok = true;

    bool has(qsizetype n)
    {
        if (!ok || n < 0 || end - pos < n) ok = false;
        return ok;
    }
    bool atEnd() const { return !ok || pos >= end; }
    quint8 u8()
    {
        if (!has(1)) return 0;
        return quint8(data[pos++]);
    }
    quint32 u32()
    {
        if (!has(4)) return 0;
        quint32 v = 0;
        for (int i = 0; i < 4; ++i) v |= quint32(quint8(data[pos + i])) << (8 * i);
        pos += 4;
        return v;
    }
    float f32()
    {
        const quint32 bits = u32();
        float f;
        std::memcpy(&f, &bits, 4);
        return f;
    }
    quint64 varint()
    {
        quint64 v = 0;
        for (int shift = 0; shift < 64; shift += 7) {
            const quint8 c = u8();
            if (!ok) return 0;
            v |= quint64(c & 0x7f) << shift;
            if (!(c & 0x80)) return v;
        }
        ok = false;
        return 0;
    }
    Id id()
    {
        const int a = u8();
        return { a, varint() };
    }
    QByteArray bytes(qsizetype n)
    {
        if (!has(n)) return {};
        const QByteArray b = data.mid(pos, n);
        pos += n;
        return b;
    }
    Reader sub(qsizetype from, qsizetype to) const { return Reader { data, from, to }; }
};

// A tagged value: its index, kind, and what it holds
struct Field {
    int index = -1;
    int kind = 0;
    quint32 u = 0;              // 0x1, 0x4
    Id id;                      // 0xF
    qsizetype from = 0, to = 0; // 0xC: the nested value
};

// The tagged values of r, up to its end or to a kind not known (left in r)
QList<Field> fields(Reader r)
{
    QList<Field> out;
    while (!r.atEnd()) {
        const qsizetype start = r.pos;
        const quint64 tag = r.varint();
        Field f;
        f.index = int(tag >> 4);
        f.kind = int(tag & 0xf);
        switch (f.kind) {
        case 0x1: f.u = r.u8(); break;
        case 0x4: f.u = r.u32(); break;
        case 0x8: r.bytes(8); break;
        case 0xF: f.id = r.id(); break;
        case 0xC: {
            const quint32 n = r.u32();
            if (!r.has(n)) return out;
            f.from = r.pos;
            f.to = r.pos + n;
            r.pos = f.to;
            break;
        }
        default:
            r.pos = start;
            return out;
        }
        if (!r.ok) return out;
        out.append(f);
    }
    return out;
}

// A copy: the list is often a temporary
std::optional<Field> field(const QList<Field> &list, int index, int kind)
{
    for (const Field &f : list)
        if (f.index == index && f.kind == kind) return f;
    return std::nullopt;
}

// An item of the page's tree, not deleted: its parent, and its content
struct Item {
    Id parent;
    qsizetype from = 0, to = 0;
};

std::optional<Item> item(const Reader &block)
{
    const QList<Field> list = fields(block);
    const auto parent = field(list, 1, 0xF);
    const auto deleted = field(list, 5, 0x4);
    const auto value = field(list, 6, 0xC);
    if (!parent || (deleted && deleted->u > 0) || !value) return std::nullopt;
    return Item { parent->id, value->from, value->to };
}

} // namespace

std::optional<QList<PagePicture>> parsePage(const QByteArray &data)
{
    if (!data.startsWith(HEADER)) return std::nullopt;

    QList<Id> layers;
    QHash<QByteArray, QString> files;
    struct Placed {
        Id parent;
        QByteArray key;
        QRectF rect;
    };
    QList<Placed> placed;

    Reader r { data, HEADER.size(), data.size() };
    while (!r.atEnd()) {
        const quint32 length = r.u32();
        r.u8();
        r.u8();
        r.u8();
        const int type = r.u8();
        if (!r.has(length)) return std::nullopt;
        const Reader block = r.sub(r.pos, r.pos + length);
        r.pos += length;

        if (type == 0x4) {
            // A layer: a group whose parent is the root
            const auto it = item(block);
            if (!it || it->parent != ROOT) continue;
            Reader value = r.sub(it->from, it->to);
            value.u8();
            if (const auto id = field(fields(value), 2, 0xF)) layers.append(id->id);
        } else if (type == 0xF) {
            const auto it = item(block);
            if (!it) continue;
            Reader value = r.sub(it->from, it->to);
            if (value.u8() != 7) continue;
            const QList<Field> list = fields(value);
            const auto ref = field(list, 1, 0xC);
            const auto vertices = field(list, 3, 0xC);
            if (!ref || !vertices) continue;
            const auto key = field(fields(r.sub(ref->from, ref->to)), 2, 0xC);
            if (!key || key->to - key->from != 16) continue;

            Reader v = r.sub(vertices->from, vertices->to);
            const quint64 n = v.varint();
            if (n < 4 || n % 4 != 0 || n > 4096) continue;
            double left = std::numeric_limits<double>::max(), top = left;
            double right = std::numeric_limits<double>::lowest(), bottom = right;
            for (quint64 i = 0; i < n / 4 && v.ok; ++i) {
                const double x = v.f32(), y = v.f32();
                v.f32();
                v.f32();
                left = qMin(left, x);
                right = qMax(right, x);
                top = qMin(top, y);
                bottom = qMax(bottom, y);
            }
            if (!v.ok) continue;
            placed.append({ it->parent, data.mid(key->from, 16), QRectF(QPointF(left, top), QPointF(right, bottom)) });
        } else if (type == 0xE) {
            const auto list = field(fields(block), 1, 0xC);
            if (!list) continue;
            Reader entries = r.sub(list->from, list->to);
            entries.varint();
            for (const Field &entry : fields(entries)) {
                if (entry.index != 0 || entry.kind != 0xC || entry.to - entry.from < 16) continue;
                const QByteArray key = data.mid(entry.from, 16);
                const auto info = field(fields(r.sub(entry.from + 16, entry.to)), 1, 0xC);
                if (!info) continue;
                const auto name = field(fields(r.sub(info->from, info->to)), 2, 0xC);
                if (!name) continue;
                Reader s = r.sub(name->from, name->to);
                const quint64 length = s.varint();
                s.u8();
                const QByteArray bytes = s.bytes(qsizetype(length));
                if (s.ok) files.insert(key, QString::fromUtf8(bytes));
            }
        }
    }
    if (!r.ok) return std::nullopt;

    QList<PagePicture> out;
    for (const Placed &p : placed) {
        const QString file = files.value(p.key);
        // A file name, not a path
        if (file.isEmpty() || file.contains('/') || file.startsWith('.')) continue;
        out.append({ file, p.rect, int(qMax<qsizetype>(0, layers.indexOf(p.parent))) });
    }
    return out;
}

std::optional<QList<PagePicture>> readPage(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return std::nullopt;
    return parsePage(f.readAll());
}

} // namespace remarkable_widgets
