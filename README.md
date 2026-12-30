# reWidgets

Widgets on the pages of reMarkable documents: things you tap, like
counters, that become ordinary page content in exports.

A xovi extension for xochitl, the reMarkable Paper Pro's user interface.
Built for OS 3.29.

## What it does

In a document, the **Widgets** button (bottom left, shown with the
toolbar) adds a widget to the page shown:

- **Horizontal counter**: a value between − and + buttons.
- **Vertical counter**: + above the value, − below it.

Tap a counter's buttons with a finger to change its value. Widgets don't
respond to the pen, which writes over them as it does anywhere else. **Remove widgets**, in the same menu,
removes the widgets you tap; **Done** ends it.

## How it works

A widget is a picture on the page, which xochitl places as it places any
picture you insert. Documents keep it, the cloud syncs it, and every export
(the tablet's, the cloud's, the desktop and mobile apps') shows it, with
the value it last had.

On the tablet, an overlay over the page gives each widget touch zones over
its picture's buttons. A tap shows the new value at once; when taps stop,
the picture is replaced by one showing that value.

The overlay keeps what it needs (each widget's type, page, position, layer
and value) in `~/.local/share/rewidgets/<document id>.json`.

## Caveats

- **Widgets respond only on the tablet that added them.** Their pictures
  sync like any other content, but the overlay's data stays on that
  tablet. Elsewhere, a widget is a picture showing its last value.
- **Changing a value adds to the undo history**: the old picture's removal
  and the new one's placing. Undoing brings back older pictures, which the
  overlay doesn't follow.
- **Leave the pictures where they are.** Moved or deleted with the
  selection tool, a widget's picture is no longer where the overlay is: its
  next change places a new picture at the old spot. Remove widgets with
  **Remove widgets**.
- **A widget's picture is taken as the topmost picture at its center.** A
  picture placed over a widget may be replaced or removed in its stead.
- The pictures are images, of one pixel per page unit: about 227 dots per
  inch in exports. They are nearly transparent between their lines, not
  quite: xochitl finds a picture by its pixels.
- Widgets follow the page through zooming and scrolling, but only the page
  shown has them, and only the plain page view was tried: not two pages
  side by side, nor reflowed EPUBs.
- xochitl's internals change between OS versions: an update may break
  reWidgets until it is adapted.

## Building

`package.nix` builds the extension (`rewidgets.so`) for
[reNix](https://github.com/cyprienruffino/reNix), against xochitl's Qt.

The core (the model, its storage and the pictures) builds and tests on a
computer:

```sh
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build
QT_QPA_PLATFORM=offscreen build/widgets_test
```

## Layout

- `core/`: the widgets, their storage and pictures (`widgets.*`), and the
  QML singleton over them (`rewidgets.*`)
- `qml/Overlay.qml`: the overlay
- `xovi/`: the extension (`main.cpp`, `rewidgets.xovi`), and the patch
  loading the overlay into xochitl's document view (`rewidgets.qmd`)
- `tests/`: the core's tests

## License

MIT
