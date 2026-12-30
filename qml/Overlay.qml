// remarkable-widgets' overlay, over a page of xochitl's document view
// (DeviceSceneView, which xovi/remarkable-widgets.qmd patches to load it).
//
// A widget is a picture on the page, placed by xochitl: documents, their
// exports and other devices show it as it is. Here, each widget responds to
// fingers over its picture: a tap on a button changes its value at once on
// screen, and the picture is then replaced by one showing the new value; a
// long press selects it, to move it, resize it or delete it. The pen writes
// over widgets.
import QtQuick
import ark.controls as ArkControls
import remarkable.widgets 1.0

Item {
    id: overlay

    // The DeviceSceneView
    property Item view

    readonly property var controller: view ? view.controller : null
    readonly property var tileManager: view ? view.tileManager : null
    readonly property string documentId: view && view.document ? String(view.document.id) : ""
    readonly property string pageId: controller ? controller.pageId : ""
    readonly property bool ready: controller !== null && tileManager !== null && documentId !== "" && pageId !== ""

    // Values tapped, shown until their pictures are placed: {id: value}
    property var pending: ({})
    // Pictures to replace or remove, one at a time: [{op, id, value, to, tries}]
    property var queue: []
    // The widget selected (its id), and where it is being dragged to:
    // {x, y, scale}, or null
    property string selectedId: ""
    property var preview: null

    readonly property var widgets: (RemarkableWidgets.revision, ready) ? RemarkableWidgets.forPage(documentId, pageId) : []
    readonly property var selected: selectedId !== "" ? widgets.find(w => w.id === selectedId) || null : null
    readonly property bool placing: RemarkableWidgets.placing !== "" && ready && view.visible

    onPageIdChanged: {
        RemarkableWidgets.placing = "";
        deselect();
    }
    onSelectedChanged: if (selectedId !== "" && !selected) deselect()
    onPlacingChanged: if (placing) deselect()
    Component.onDestruction: RemarkableWidgets.placing = ""

    function widgetById(id) {
        return widgets.find(w => w.id === id);
    }

    function valueOf(w) {
        return pending[w.id] !== undefined ? pending[w.id] : w.value;
    }

    function deselect() {
        selectedId = "";
        preview = null;
    }

    function layerOf(w) {
        return Math.max(0, Math.min(w.layer, controller.layerCount - 1));
    }

    // The view's rect of a picture of size, centered on (x, y) of the page
    function viewRect(x, y, width, height) {
        return tileManager.sceneToView(Qt.rect(x - width / 2, y - height / 2, width, height));
    }

    // Places the picture of w showing value, in w's layer
    function place(w, value) {
        const url = RemarkableWidgets.picture(w.id, w.type, value, w.scale);
        if (url === "") {
            RemarkableWidgets.log("no picture for " + w.type);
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

    // A tap on w doing action (one of its zones')
    function tapped(w, action) {
        const p = Object.assign({}, pending);
        p[w.id] = RemarkableWidgets.next(w.type, valueOf(w), action);
        pending = p;
        settle.restart();
    }

    function enqueue(job) {
        job.tries = 0;
        queue = queue.concat([job]);
        if (!worker.running) worker.start();
    }

    // Adds a widget of type centered on point (of the view)
    function addWidget(type, point) {
        const center = tileManager.viewToScene(point);
        const id = RemarkableWidgets.add(documentId, pageId, type, center.x, center.y, controller.currentLayer, 1);
        if (id === "") return;
        place({ id: id, type: type, x: center.x, y: center.y, layer: controller.currentLayer, scale: 1 }, 0);
    }

    // The values tapped, once taps stop
    Timer {
        id: settle
        interval: 700
        onTriggered: {
            const p = Object.assign({}, overlay.pending);
            for (const id in p) {
                const w = overlay.widgetById(id);
                const queued = overlay.queue.some(j => j.id === id);
                // Back to the value its picture shows: nothing to replace
                if (w && p[id] === w.value && !queued) delete p[id];
                else if (w && !overlay.queue.some(j => j.id === id && j.op === "replace" && j.value === p[id]))
                    overlay.enqueue({ op: "replace", id: id, value: p[id], to: null });
            }
            overlay.pending = p;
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
            // As the widget is now: an earlier job may have moved it
            const w = overlay.widgetById(job.id);
            if (!w) {
                overlay.queue = overlay.queue.slice(1);
                if (overlay.queue.length > 0) worker.restart();
                return;
            }
            const layer = overlay.layerOf(w);
            // As xochitl does before selecting a picture tapped: a selection
            // left (the picture placed last is selected) prevents it
            if (overlay.controller.selectionItemCount > 0) overlay.controller.clearSelectedItems();
            // At its center, or at its parts'
            const left = w.x - w.width / 2, top = w.y - w.height / 2;
            const at = r => Qt.point(left + r.x + r.width / 2, top + r.y + r.height / 2);
            const found = [Qt.point(w.x, w.y)].concat(w.zones.map(z => at(z.rect)))
                .some(p => overlay.controller.selectImageAtPoint(p, layer));
            if (found) {
                overlay.controller.deleteSelectedItems(layer);
            } else if (++job.tries < 6) {
                worker.restart();
                return;
            } else {
                RemarkableWidgets.log("the picture of widget " + w.id + " wasn't found: moved, or deleted");
            }
            if (job.op === "replace") {
                const value = job.value !== undefined ? job.value : w.value;
                const to = job.to || { x: w.x, y: w.y, scale: w.scale };
                overlay.place(Object.assign({}, w, { x: to.x, y: to.y, scale: to.scale }), value);
                RemarkableWidgets.update(overlay.documentId, w.id, value, to.x, to.y, to.scale);
                if (overlay.pending[w.id] === value) {
                    const p = Object.assign({}, overlay.pending);
                    delete p[w.id];
                    overlay.pending = p;
                }
                if (job.to && overlay.preview && overlay.selectedId === w.id) overlay.preview = null;
            } else {
                RemarkableWidgets.forget(overlay.documentId, w.id);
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

    // A tap elsewhere ends a selection; passive, it lets xochitl have it too
    TapHandler {
        enabled: overlay.selectedId !== ""
        acceptedDevices: PointerDevice.TouchScreen
        onTapped: (point) => {
            const p = point.position;
            if (!selection.contains(selection.mapFromItem(overlay, p)) && !trash.contains(trash.mapFromItem(overlay, p)))
                overlay.deselect();
        }
    }

    Repeater {
        model: overlay.ready ? overlay.widgets : []

        delegate: Item {
            id: widget

            required property var modelData
            readonly property var w: modelData
            readonly property rect box: (overlay.tileManager.sceneToViewTransform, overlay.viewRect(w.x, w.y, w.width, w.height))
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

            function inside(r, p) {
                const q = part(r);
                return p.x >= q.x && p.x <= q.x + q.width && p.y >= q.y && p.y <= q.y + q.height;
            }

            // Taps on its parts, a long press anywhere on it
            TapHandler {
                enabled: !overlay.placing
                acceptedDevices: PointerDevice.TouchScreen
                gesturePolicy: TapHandler.WithinBounds
                onTapped: (point) => {
                    if (overlay.selectedId === widget.w.id) return;
                    const z = widget.w.zones.find(z => widget.inside(z.rect, point.position));
                    if (z) overlay.tapped(widget.w, z.action);
                }
                onLongPressed: {
                    overlay.preview = null;
                    overlay.selectedId = widget.w.id;
                }
            }

            // The value tapped, until its picture is there: that picture, over
            // the old one
            Rectangle {
                anchors.fill: parent
                visible: widget.value !== undefined
                color: "white"
                Image {
                    anchors.fill: parent
                    source: widget.value !== undefined ? RemarkableWidgets.picture(widget.w.id, widget.w.type, widget.value, widget.w.scale) : ""
                    smooth: true
                }
            }
        }
    }

    // The widget selected: a checkered contour, corners to resize it,
    // dragged to move it; its picture follows once let go. One drag handler
    // for all: what a drag does depends on where it starts
    Item {
        id: selection

        readonly property var w: overlay.selected
        readonly property var at: overlay.preview || (w ? { x: w.x, y: w.y, scale: w.scale } : null)
        readonly property size size: w && at ? RemarkableWidgets.size(w.type, at.scale) : Qt.size(0, 0)
        readonly property rect box: w && at ? (overlay.tileManager.sceneToViewTransform, overlay.viewRect(at.x, at.y, size.width, size.height))
                                            : Qt.rect(0, 0, 0, 0)
        // View pixels per page unit
        readonly property real k: size.width > 0 ? box.width / size.width : 1
        // Around the picture: the contour, and room to catch its corners
        readonly property real gap: 10
        readonly property real margin: 50
        readonly property rect frame: Qt.rect(margin - gap, margin - gap, box.width + 2 * gap, box.height + 2 * gap)

        visible: w !== null && overlay.ready
        x: box.x - margin
        y: box.y - margin
        width: box.width + 2 * margin
        height: box.height + 2 * margin

        // The corner near p, {h, v} (-1 left or top, 1 right or bottom), or null
        function cornerAt(p) {
            for (const h of [-1, 1])
                for (const v of [-1, 1]) {
                    const cx = frame.x + (h < 0 ? 0 : frame.width), cy = frame.y + (v < 0 ? 0 : frame.height);
                    if (Math.abs(p.x - cx) <= 45 && Math.abs(p.y - cy) <= 45) return { h: h, v: v };
                }
            return null;
        }

        // Its picture where it is dragged to
        function commit() {
            const to = overlay.preview;
            if (!w || !to) return;
            if (Math.abs(to.x - w.x) < 0.5 && Math.abs(to.y - w.y) < 0.5 && Math.abs(to.scale - w.scale) < 0.001) {
                overlay.preview = null;
                return;
            }
            settle.stop();
            overlay.enqueue({ op: "replace", id: w.id, value: overlay.valueOf(w), to: to });
        }

        // Where it is dragged to: its picture, over the page
        Image {
            x: selection.margin
            y: selection.margin
            width: selection.box.width
            height: selection.box.height
            visible: overlay.preview !== null
            source: selection.w && overlay.preview ? RemarkableWidgets.picture(selection.w.id, selection.w.type, overlay.valueOf(selection.w), selection.w.scale) : ""
            smooth: true
        }

        // Black dashes on a white frame: checkered, on any page (plain
        // rectangles: xochitl's renderer doesn't draw Shapes)
        Item {
            id: frame
            x: selection.frame.x
            y: selection.frame.y
            width: selection.frame.width
            height: selection.frame.height

            Rectangle {
                anchors.fill: parent
                color: "transparent"
                border.color: "white"
                border.width: 4
            }
            Repeater {
                model: [
                    { x: 0, y: 0, horizontal: true }, { x: 0, y: 1, horizontal: true },
                    { x: 0, y: 0, horizontal: false }, { x: 1, y: 0, horizontal: false }
                ]
                delegate: Item {
                    id: side
                    required property var modelData
                    readonly property real length: modelData.horizontal ? frame.width : frame.height
                    readonly property real dash: 8
                    x: modelData.x * (frame.width - 4)
                    y: modelData.y * (frame.height - 4)
                    width: modelData.horizontal ? frame.width : 4
                    height: modelData.horizontal ? 4 : frame.height
                    Repeater {
                        model: Math.ceil(side.length / (2 * side.dash))
                        delegate: Rectangle {
                            required property int index
                            color: "black"
                            x: side.modelData.horizontal ? index * 2 * side.dash : 0
                            y: side.modelData.horizontal ? 0 : index * 2 * side.dash
                            width: side.modelData.horizontal ? Math.min(side.dash, side.length - x) : 4
                            height: side.modelData.horizontal ? 4 : Math.min(side.dash, side.length - y)
                        }
                    }
                }
            }
            // Its corners
            Repeater {
                model: [{ h: 0, v: 0 }, { h: 1, v: 0 }, { h: 1, v: 1 }, { h: 0, v: 1 }]
                delegate: Rectangle {
                    required property var modelData
                    x: modelData.h * frame.width - width / 2
                    y: modelData.v * frame.height - height / 2
                    width: 34
                    height: 34
                    radius: 17
                    color: "black"
                    border.color: "white"
                    border.width: 3
                }
            }
        }

        // Holds presses around the picture (at its corners): else xochitl's
        // view takes them, and keeps them from the drag below
        TapHandler {
            acceptedDevices: PointerDevice.TouchScreen
            gesturePolicy: TapHandler.WithinBounds
        }

        // From a corner, resizing it (the opposite corner staying put); from
        // anywhere else, moving it
        DragHandler {
            target: null
            acceptedDevices: PointerDevice.TouchScreen
            property var start: null
            property var corner: null
            onActiveChanged: {
                if (active) {
                    start = selection.at;
                    corner = selection.cornerAt(centroid.pressPosition);
                } else if (start) {
                    selection.commit();
                    start = null;
                    corner = null;
                }
            }
            onActiveTranslationChanged: {
                if (!active || !start || !selection.w) return;
                const t = activeTranslation;
                if (!corner) {
                    overlay.preview = { x: start.x + t.x / selection.k, y: start.y + t.y / selection.k, scale: start.scale };
                    return;
                }
                const size = RemarkableWidgets.size(selection.w.type, start.scale);
                // The size the corner asks for, its sides in proportion
                const grow = Math.max((size.width + corner.h * t.x / selection.k) / size.width,
                                      (size.height + corner.v * t.y / selection.k) / size.height);
                const scale = RemarkableWidgets.clampScale(start.scale * grow);
                const now = RemarkableWidgets.size(selection.w.type, scale);
                overlay.preview = { x: start.x + corner.h * (now.width - size.width) / 2,
                                    y: start.y + corner.v * (now.height - size.height) / 2, scale: scale };
            }
        }
    }

    // Deleting the widget selected
    Rectangle {
        id: trash
        readonly property real d: 64
        visible: selection.visible
        x: selection.x + selection.frame.x + selection.frame.width - d / 2
        y: selection.y + selection.frame.y - d - 14
        width: d
        height: d
        radius: d / 2
        color: "white"
        border.color: "black"
        border.width: 3

        ArkControls.Icon {
            anchors.centerIn: parent
            source: "qrc:/ark/icons/trashcan"
            size: 36
            color: "black"
        }

        TapHandler {
            acceptedDevices: PointerDevice.TouchScreen
            gesturePolicy: TapHandler.WithinBounds
            onTapped: {
                const w = overlay.selected;
                overlay.deselect();
                if (w) overlay.enqueue({ op: "remove", id: w.id });
            }
        }
    }

    // Placing a widget: the page waits for a tap
    Item {
        anchors.fill: parent
        visible: overlay.placing

        TapHandler {
            enabled: overlay.placing
            acceptedDevices: PointerDevice.TouchScreen
            gesturePolicy: TapHandler.WithinBounds
            onTapped: (point) => {
                const type = RemarkableWidgets.placing;
                RemarkableWidgets.placing = "";
                overlay.addWidget(type, point.position);
            }
        }

        Column {
            anchors.left: parent.left
            anchors.bottom: parent.bottom
            anchors.margins: 30
            spacing: 12

            Rectangle {
                width: hint.implicitWidth + 32
                height: hint.implicitHeight + 20
                color: "white"
                border.width: 2
                Text {
                    id: hint
                    anchors.centerIn: parent
                    font.pixelSize: 28
                    text: "Tap where to put the " + RemarkableWidgets.label(RemarkableWidgets.placing).toLowerCase()
                }
            }

            Pill {
                text: "Cancel"
                onClicked: RemarkableWidgets.placing = ""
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

        TapHandler {
            gesturePolicy: TapHandler.WithinBounds
            onTapped: parent.clicked()
        }
    }
}
