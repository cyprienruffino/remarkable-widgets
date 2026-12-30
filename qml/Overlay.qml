// reWidgets' overlay, over a page of xochitl's document view
// (DeviceSceneView, which xovi/rewidgets.qmd patches to load it).
//
// A widget is a picture on the page, placed by xochitl: documents, their
// exports and other devices show it as it is. Here, each widget gets touch
// zones over its picture's buttons; a tap changes its value at once on
// screen, and the picture is then replaced by one showing the new value.
// Widgets respond to fingers only: the pen writes over them.
import QtQuick
import rewidgets 1.0

Item {
    id: overlay

    // The DeviceSceneView
    property Item view

    readonly property var controller: view ? view.controller : null
    readonly property var tileManager: view ? view.tileManager : null
    readonly property string documentId: view && view.document ? String(view.document.id) : ""
    readonly property string pageId: controller ? controller.pageId : ""
    readonly property bool ready: controller !== null && tileManager !== null && documentId !== "" && pageId !== ""

    // Tapping a widget removes it
    property bool removing: false
    property bool paletteOpen: false
    // Values tapped, shown until their pictures are placed: {id: value}
    property var pending: ({})
    // Pictures to replace or remove, one at a time: [{op, w, value, tries}]
    property var queue: []

    readonly property var widgets: (ReWidgets.revision, ready) ? ReWidgets.forPage(documentId, pageId) : []

    onPageIdChanged: {
        removing = false;
        paletteOpen = false;
    }

    function widgetById(id) {
        return widgets.find(w => w.id === id);
    }

    function layerOf(w) {
        return Math.max(0, Math.min(w.layer, controller.layerCount - 1));
    }

    // Places the picture of w showing value, in w's layer
    function place(w, value) {
        const url = ReWidgets.picture(w.type, value);
        if (url === "") {
            ReWidgets.log("no picture for " + w.type);
            return;
        }
        const layer = layerOf(w);
        if (controller.currentLayer !== layer) {
            restoreLayer.layer = controller.currentLayer;
            controller.setCurrentLayer(layer);
            restoreLayer.restart();
        }
        controller.insertImageFileAsSceneItem(url, Qt.point(w.x, w.y));
    }

    function tapped(w, step) {
        const p = Object.assign({}, pending);
        p[w.id] = (p[w.id] !== undefined ? p[w.id] : w.value) + step;
        pending = p;
        settle.restart();
    }

    function enqueue(job) {
        queue = queue.concat([job]);
        if (!worker.running) worker.start();
    }

    function addWidget(type) {
        const size = ReWidgets.size(type);
        const center = tileManager.viewToScene(Qt.point(view.width / 2, view.height / 2));
        // Below the widgets already there
        let y = center.y;
        while (widgets.some(w => Math.abs(w.x - center.x) < (w.width + size.width) / 2
                                 && Math.abs(w.y - y) < (w.height + size.height) / 2))
            y += 20;
        const w = { type: type, x: center.x, y: y, layer: controller.currentLayer };
        place(w, 0);
        ReWidgets.add(documentId, pageId, type, w.x, w.y, w.layer);
        paletteOpen = false;
    }

    // The values tapped, once taps stop
    Timer {
        id: settle
        interval: 700
        onTriggered: {
            for (const id in overlay.pending) {
                const w = overlay.widgetById(id);
                if (w && !overlay.queue.some(j => j.w.id === id && j.value === overlay.pending[id]))
                    overlay.enqueue({ op: "replace", w: w, value: overlay.pending[id], tries: 0 });
            }
        }
    }

    // Selecting a picture is only possible once xochitl has it: the old one
    // is looked for a few times, then a new one placed anyway
    Timer {
        id: worker
        interval: 300
        onTriggered: {
            if (!overlay.ready || overlay.queue.length === 0) return;
            const job = overlay.queue[0];
            const layer = overlay.layerOf(job.w);
            // As xochitl does before selecting a picture tapped: a selection
            // left (the picture placed last is selected) prevents it
            const selected = overlay.controller.selectionItemCount;
            if (selected > 0) overlay.controller.clearSelectedItems();
            // At its center, or at its signs' (never transparent)
            const left = job.w.x - job.w.width / 2, top = job.w.y - job.w.height / 2;
            const at = r => Qt.point(left + r.x + r.width / 2, top + r.y + r.height / 2);
            const found = [Qt.point(job.w.x, job.w.y), at(job.w.minus), at(job.w.plus)]
                .some(p => overlay.controller.selectImageAtPoint(p, layer));
            if (found) {
                overlay.controller.deleteSelectedItems(layer);
            } else if (++job.tries < 6) {
                worker.restart();
                return;
            } else {
                ReWidgets.log("the picture of widget " + job.w.id + " wasn't found: moved, or deleted");
            }
            if (job.op === "replace") {
                overlay.place(job.w, job.value);
                ReWidgets.setValue(overlay.documentId, job.w.id, job.value);
                if (overlay.pending[job.w.id] === job.value) {
                    const p = Object.assign({}, overlay.pending);
                    delete p[job.w.id];
                    overlay.pending = p;
                }
            } else {
                ReWidgets.forget(overlay.documentId, job.w.id);
            }
            overlay.queue = overlay.queue.slice(1);
            if (overlay.queue.length > 0) worker.restart();
        }
    }

    Timer {
        id: restoreLayer
        property int layer: 0
        interval: 1000
        onTriggered: if (overlay.controller && layer < overlay.controller.layerCount) overlay.controller.setCurrentLayer(layer)
    }

    Repeater {
        model: overlay.ready ? overlay.widgets : []

        delegate: Item {
            id: widget

            required property var modelData
            readonly property var w: modelData
            readonly property rect box: (overlay.tileManager.sceneToViewTransform,
                overlay.tileManager.sceneToView(Qt.rect(w.x - w.width / 2, w.y - w.height / 2, w.width, w.height)))
            // View pixels per picture pixel
            readonly property real k: w.width > 0 ? box.width / w.width : 1
            readonly property var value: overlay.pending[w.id]

            x: box.x
            y: box.y
            width: box.width
            height: box.height

            function part(r) {
                return Qt.rect(r.x * k, r.y * k, r.width * k, r.height * k);
            }

            Repeater {
                model: [{ r: widget.w.minus, step: -1 }, { r: widget.w.plus, step: 1 }]
                delegate: Item {
                    required property var modelData
                    readonly property rect r: widget.part(modelData.r)
                    x: r.x
                    y: r.y
                    width: r.width
                    height: r.height
                    TapHandler {
                        enabled: !overlay.removing
                        acceptedDevices: PointerDevice.TouchScreen
                        gesturePolicy: TapHandler.WithinBounds
                        onTapped: overlay.tapped(widget.w, parent.modelData.step)
                    }
                }
            }

            // The value tapped, until its picture is there
            Rectangle {
                readonly property rect r: widget.part(widget.w.field)
                visible: widget.value !== undefined
                x: r.x + 3 * widget.k
                y: r.y + 3 * widget.k
                width: r.width - 6 * widget.k
                height: r.height - 6 * widget.k
                color: "white"
                Text {
                    anchors.centerIn: parent
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 8
                    font.pixelSize: parent.height * 0.62
                    font.bold: true
                    text: widget.value !== undefined ? widget.value : ""
                }
            }

            Rectangle {
                anchors.fill: parent
                anchors.margins: -6
                visible: overlay.removing
                color: "transparent"
                border.width: 4
                radius: 8
            }

            TapHandler {
                enabled: overlay.removing
                acceptedDevices: PointerDevice.TouchScreen
                gesturePolicy: TapHandler.WithinBounds
                onTapped: overlay.enqueue({ op: "remove", w: widget.w, tries: 0 })
            }
        }
    }

    // Adding and removing widgets, with the toolbar
    Column {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: 30
        spacing: 12
        visible: overlay.ready && overlay.view.toolbar && overlay.view.toolbar.shown

        Repeater {
            model: overlay.paletteOpen ? [
                { label: "Horizontal counter", action: () => overlay.addWidget("counter-horizontal") },
                { label: "Vertical counter", action: () => overlay.addWidget("counter-vertical") },
                { label: "Remove widgets", action: () => { overlay.removing = true; overlay.paletteOpen = false; } },
            ] : []
            delegate: Pill {
                required property var modelData
                text: modelData.label
                onClicked: modelData.action()
            }
        }

        Text {
            visible: overlay.removing
            font.pixelSize: 26
            text: "Tap a widget to remove it"
        }

        Pill {
            text: overlay.removing ? "Done" : overlay.paletteOpen ? "Close" : "Widgets"
            dark: overlay.removing || overlay.paletteOpen
            onClicked: {
                if (overlay.removing) overlay.removing = false;
                else overlay.paletteOpen = !overlay.paletteOpen;
            }
        }
    }

    component Pill: Rectangle {
        property alias text: label.text
        property bool dark: false
        signal clicked

        width: label.implicitWidth + 48
        height: 72
        radius: height / 2
        border.width: 3
        color: dark ? "black" : "white"

        Text {
            id: label
            anchors.centerIn: parent
            font.pixelSize: 28
            color: parent.dark ? "white" : "black"
        }

        MouseArea {
            anchors.fill: parent
            onClicked: parent.clicked()
        }
    }
}
