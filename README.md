# remarkable-widgets

Widgets on the pages of reMarkable documents: things you tap, like
counters, that become ordinary page content in exports.

A xovi extension for xochitl, the reMarkable's user interface. Built for
OS 3.29, on the Paper Pro and the Paper Pro Move.

<p align="center"><img src="docs/widgets.png" width="480" alt="The seven widgets on a page: counters at 3 and 12, a checked box, a tag reading Doing, three of five boxes filled, a tally of 7 and a date stamp"></p>

## What it does

In a document, **Widgets**, in the toolbar's menu (**...**), offers:

- **Horizontal counter**: a value between − and + buttons.
- **Vertical counter**: + above the value, − below it.
- **Checkbox**: a tap checks it, another unchecks it.
- **Status tag**: a tap moves it on, from *To do* to *Doing* to *Done*,
  then back to *To do*.
- **Track boxes**: five boxes, filled up to the one tapped; tapping the
  last one filled empties it.
- **Tally**: a tap on the marks adds one, in groups of five; − removes
  one. Past 20, the count shows as a number.
- **Date stamp**: a tap writes today's date in it (again on a later day,
  for a "last done" date).

<p align="center"><img src="docs/menu.png" width="260" alt="The Widgets menu, listing the seven widgets"></p>

Pick one, then tap the page where it goes (**Cancel** to change your mind).

Tap a widget with a finger to use it. Widgets don't respond to the pen,
which writes over them as it does anywhere else.

Hold a finger on a widget to select it: a dashed contour shows around it.

<p align="center"><img src="docs/selected.png" width="240" alt="A selected status tag: dashed contour, corner handles and a trash button"></p>

- Drag it to move it.
- Drag a corner to resize it; the opposite corner stays where it is.
- Tap the trash button, above it, to delete it.
- Tap elsewhere to leave it.

## How it works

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

## Installing

With [reNix](https://github.com/cyprienruffino/reNix), which builds it from
`package.nix` against the tablet's Qt version. In your config's flake inputs:

```nix
remarkable-widgets = { url = "github:cyprienruffino/remarkable-widgets"; flake = false; };
```

and in its home-manager configuration, next to qt-resource-rebuilder, which
loads its menu and overlay into xochitl:

```nix
remarkable.xovi.extensions = {
  qt-resource-rebuilder = { };
  remarkable-widgets.src = inputs.remarkable-widgets;
};
```

xovi loads extensions when xochitl starts: after installing or updating it,
run `~/xovi/start`.

## Building

`package.nix` builds the extension (`remarkable-widgets.so`) for reNix, against
xochitl's Qt.

The core (the model, its storage, the pictures, the page files) builds and
tests on a computer:

```sh
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build
QT_QPA_PLATFORM=offscreen build/widgets_test
```

## Layout

- `core/`: the widgets, their storage and pictures (`widgets.*`), reading
  page files (`pagefile.*`), and the QML singleton over them
  (`remarkablewidgets.*`)
- `qml/Overlay.qml`: the overlay
- `xovi/`: the extension (`main.cpp`, `remarkable-widgets.xovi`), and the patch
  loading the overlay into xochitl's document view and adding the menu
  (`remarkable-widgets.qmd`)
- `tests/`: the core's tests, and a page file of xochitl's (`data/`)

## License

MIT
