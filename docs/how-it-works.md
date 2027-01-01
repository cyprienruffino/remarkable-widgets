# How remarkable-widgets works

A widget is a picture on the page, which xochitl places as it places any
picture you insert. Documents keep it, the cloud syncs it, and every export
(the tablet's, the cloud's, the desktop and mobile apps') shows it, with
the value it last had.

The picture also carries the widget itself: its id, type, value and size,
in a text chunk of the PNG (`remarkable-widgets`), which xochitl keeps,
as does the cloud. remarkable-widgets reads a page's widgets from the page:
the page's file lists its pictures and where they are. So a widget comes with its page,
and keeps working:

- on another tablet with remarkable-widgets, once the page has synced;
- in a copy of the page or the document;
- after xochitl's undo, which brings back an older picture, and the value
  it showed;
- moved or resized with xochitl's own selection tool.

On the tablet, an overlay over the page gives each widget touch zones over
its picture. A tap shows the new value at once; when taps stop, the picture
is replaced by one showing that value.

xochitl writes a page's file some seconds after a change. Until then, the
overlay goes by what it did itself, which it keeps in
`~/.local/share/remarkable-widgets/<document id>.json`, with the time of its last
change to each page. A page's file written later is read again.


## Caveats

- **Changing a widget adds to the undo history**: the old picture's
  removal and the new one's placing, two steps to undo.
- **Changes made with xochitl's tools show some seconds later**, when
  xochitl writes the page: a widget moved with the selection tool responds
  at its old place until then.
- **A widget's picture is taken as the topmost picture at its center.** A
  picture placed over a widget may be replaced or removed in its stead.
- The pictures are images, of one pixel per page unit: about 227 dots per
  inch in exports. They are nearly transparent between their lines, not
  quite: xochitl finds a picture by its pixels.
- Widgets follow the page through zooming and scrolling, but only the page
  shown has them, and only the plain page view was tried: not two pages
  side by side, nor reflowed EPUBs.
- The page file's format isn't documented: what remarkable-widgets reads of it is
  described in `core/pagefile.h`. A page it can't read keeps the widgets
  this tablet knows of.
- xochitl's internals change between OS versions: an update may break
  remarkable-widgets until it is adapted.

