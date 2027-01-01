# Developing remarkable-widgets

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

