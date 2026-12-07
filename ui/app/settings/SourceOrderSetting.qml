pragma ComponentBehavior: Bound
import QtQuick
import Cirrus.Theme
import Cirrus.Controls
import Cirrus.Presentation

// The third-party platforms, in the order they are tried: a checkbox to use each one and
// two buttons to move it up or down. The order is kept for every platform, switched on or
// not, so turning one off does not lose its place.
//
// Rows are SettingRows so they sit in a SettingsGroup like the rest of the page; their
// outer corners are marked here because a Repeater's items are not the group's own
// children and its first/last pass never sees them.
Column {
    id: root

    // Every platform the app knows. `note` says what it can actually deliver, so the page
    // does not promise a platform that answers with nothing.
    readonly property var known: [{
            id: "kuwo",
            name: qsTr("酷我"),
            note: qsTr("完整歌曲")
        }, {
            id: "kugou",
            name: qsTr("酷狗"),
            note: qsTr("接口已失效，暂时无法提供播放地址")
        }]
    // The shown order (every known id), and the ones switched on. (`active` rather than
    // `enabled`: the latter is an Item property this would shadow.)
    property var order: []
    property var active: []

    width: parent ? parent.width : 0
    spacing: 2
    visible: App.settings.thirdPartySources

    function knownId(id): bool {
        return root.known.some(platform => platform.id === id);
    }

    // Brings the stored order up to date with what the app knows: unknown ids (a platform
    // that no longer exists) are dropped and new ones are appended.
    function load(): void {
        const stored = App.settings.thirdPartyOrder.slice();
        const ids = root.known.map(platform => platform.id);
        const order = stored.filter(id => root.knownId(id));
        ids.forEach(id => {
            if (!order.includes(id))
                order.push(id);
        });
        root.order = order;

        // Nothing stored at all is a first run: every platform on. An empty list that
        // does have an order behind it is the user switching them all off.
        const platforms = App.settings.thirdPartyPlatforms;
        const firstRun = platforms.length === 0 && stored.length === 0;
        root.active = firstRun ? ids.slice() : platforms.filter(id => root.knownId(id));
        root.commit();
    }

    // Writes both settings: the full order, and the enabled ones in that same order.
    function commit(): void {
        App.settings.thirdPartyOrder = root.order.slice();
        App.settings.thirdPartyPlatforms = root.order.filter(id => root.active.includes(id));
    }

    function setEnabled(id: string, on: bool): void {
        const next = root.active.slice();
        const at = next.indexOf(id);
        if (on && at < 0)
            next.push(id);
        else if (!on && at >= 0)
            next.splice(at, 1);
        root.active = next;
        root.commit();
    }

    function move(id: string, by: int): void {
        const next = root.order.slice();
        const from = next.indexOf(id);
        const to = from + by;
        if (from < 0 || to < 0 || to >= next.length)
            return;
        next.splice(from, 1);
        next.splice(to, 0, id);
        root.order = next;
        root.commit();
    }

    Component.onCompleted: load()
    Connections {
        target: App.settings
        function onThirdPartySourcesChanged(): void {
            // The first time the fallback is switched on, give it something to use.
            if (App.settings.thirdPartySources && App.settings.thirdPartyOrder.length === 0)
                root.load();
        }
    }

    Repeater {
        model: root.order

        delegate: SettingRow {
            id: row
            required property string modelData
            required property int index

            readonly property var platform: root.known.find(entry => entry.id === row.modelData)
            readonly property bool on: root.active.includes(row.modelData)

            first: row.index === 0
            last: row.index === root.order.length - 1
            text: row.platform ? row.platform.name : row.modelData
            supportingText: row.platform ? row.platform.note : ""
            // The buttons take the focus; the row itself only toggles.
            focusPolicy: Qt.NoFocus
            onClicked: root.setEnabled(row.modelData, !row.on)
            Accessible.role: Accessible.CheckBox
            Accessible.checkable: true
            Accessible.checked: row.on

            trailing: Component {
                Row {
                    spacing: 4

                    CheckBox {
                        checked: row.on
                        focusPolicy: Qt.NoFocus
                        onToggled: {
                            root.setEnabled(row.modelData, checked);
                            checked = Qt.binding(() => row.on);
                        }
                    }
                    IconButton {
                        glyph: Symbols.arrow_upward
                        text: qsTr("上移")
                        enabled: row.index > 0
                        onClicked: root.move(row.modelData, -1)
                    }
                    IconButton {
                        glyph: Symbols.arrow_downward
                        text: qsTr("下移")
                        enabled: row.index < root.order.length - 1
                        onClicked: root.move(row.modelData, 1)
                    }
                }
            }
        }
    }
}
