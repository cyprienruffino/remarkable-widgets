// Reading the pictures of a page from xochitl's page file (<page>.rm, the
// "reMarkable .lines file, version=6" format): which pictures, where.
//
// The format isn't documented; what this reads of it, from xochitl 3.29:
// - The file is a header, then blocks: a u32 length, a byte, a minimum and
//   a current version, a type, then the block's content, as tagged values.
// - Tagged values: a varint tag, (index << 4) | kind, kind 0x1 a byte, 0x4
//   4 bytes, 0x8 8 bytes, 0xC a u32 length then a nested value, 0xF an id
//   (a byte and a varint).
// - Items of the page's tree (groups, lines, pictures) are blocks of the
//   same shape: [1] parent, [2] id, [3] left, [4] right, [5] deleted length,
//   then [6] the item itself unless deleted.
// - Group items (type 0x4) whose parent is the root (0:1) are the layers,
//   in order: their item, a byte then [2] the layer's id.
// - Picture items (type 0xF): a byte (7), then [1] {[2] a 16-byte key},
//   [3] a varint count then as many floats, vertices (x, y, u, v) in page
//   units, [4] the triangles.
// - Block type 0xE lists the pictures' files: [1] a varint count, then as
//   many [0] values, each a 16-byte key, then [1] {[2] the file name, a
//   varint length, a byte, the bytes}.
#pragma once

#include <QByteArray>
#include <QList>
#include <QRectF>
#include <QString>

#include <optional>

namespace remarkable_widgets {

struct PagePicture {
    QString file; // its file, in the page's folder (<document>/<page>/)
    QRectF rect;  // where it is, in page units
    int layer = 0;
};

// The pictures of a page, not deleted; nothing if data isn't a page file
// read as above (another format, or a broken file)
std::optional<QList<PagePicture>> parsePage(const QByteArray &data);
std::optional<QList<PagePicture>> readPage(const QString &path);

} // namespace remarkable_widgets
