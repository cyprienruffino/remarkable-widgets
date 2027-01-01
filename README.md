# remarkable-widgets

Widgets on the pages of reMarkable documents: counters, checkboxes, tags
and more that you tap, and that stay on the page as ordinary content in
exports. For the Paper Pro and Paper Pro Move, on reMarkable OS 3.29.

<p align="center"><img src="docs/widgets.png" width="480" alt="The seven widgets on a page: counters at 3 and 12, a checked box, a tag reading Doing, three of five boxes filled, a tally of 7 and a date stamp"></p>

## Features

Seven widgets:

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

Widgets sync with the page: they keep working on your other tablets with
remarkable-widgets, in copies of the page, and after undo. Elsewhere, and in
exports, they show the value they last had.

## Install

You need a tablet in developer mode, with
[xovi](https://github.com/asivery/xovi) and qt-resource-rebuilder. The
easiest way to get them is
[Vellum](https://github.com/vellum-dev/vellum-cli):
`vellum add qt-resource-rebuilder`.

Then, from a PC, with the tablet connected over USB (or use its Wi-Fi
address instead of `10.11.99.1`):

```sh
curl -L https://github.com/cyprienruffino/remarkable-widgets/releases/latest/download/remarkable-widgets.so | ssh root@10.11.99.1 'cd /home/root/xovi/extensions.d && cat > .remarkable-widgets.so && mv .remarkable-widgets.so remarkable-widgets.so'
```

and restart xovi on the tablet with `~/xovi/start`. This restarts
xochitl, closing what's open. SSH asks for the tablet's password, shown in
Settings, on the *Copyrights and licenses* page.

- **Update**: run the same command, then restart xovi.
- **Uninstall**: `ssh root@10.11.99.1 rm /home/root/xovi/extensions.d/remarkable-widgets.so`,
  then restart xovi. Widgets already on pages stay there as pictures.

### With reNix

If you use [reNix](https://github.com/cyprienruffino/reNix), add the repo
to your configuration's flake inputs:

```nix
remarkable-widgets = { url = "github:cyprienruffino/remarkable-widgets"; flake = false; };
```

and the extension to its home-manager configuration:

```nix
remarkable.xovi.extensions = {
  qt-resource-rebuilder = { };
  remarkable-widgets.src = inputs.remarkable-widgets;
};
```

After the switch, run `~/xovi/start`.

## Use

In a document, open **Widgets** in the toolbar's menu (**...**), pick one,
then tap the page where it goes (**Cancel** to change your mind).

Tap a widget with a finger to use it. Widgets don't respond to the pen,
which writes over them as it does anywhere else.

Hold a finger on a widget to select it: a dashed contour shows around it.

<p align="center"><img src="docs/selected.png" width="240" alt="A selected status tag: dashed contour, corner handles and a trash button"></p>

- Drag it to move it.
- Drag a corner to resize it; the opposite corner stays where it is.
- Tap the trash button, above it, to delete it.
- Tap elsewhere to leave it.

## Caveats

- **Changing a widget adds two steps to the undo history.**
- **Only the plain page view was tried**: not two pages side by side, nor
  reflowed EPUBs.
- **OS updates may break it** until it's adapted.

More in [docs/how-it-works.md](docs/how-it-works.md).

## Building

See [docs/development.md](docs/development.md).

## License

MIT
