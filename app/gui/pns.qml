// PlayNow Stream: the small window shown while a session starts (and for its errors)
import QtQuick 2.9
import QtQuick.Controls 2.2
import QtQuick.Controls.Material 2.2
import SdlGamepadKeyNavigation 1.0

ApplicationWindow {
    id: window
    width: 620
    height: 340
    minimumWidth: 480
    minimumHeight: 280
    title: (launcher.pcName ? launcher.pcName + " - " : "") + "CouchOn Stream"
    Material.theme: launcher.light ? Material.Light : Material.Dark
    Material.accent: "#E84A9A"
    Material.background: launcher.light ? "#F7F7F9" : "#17171B"

    // StreamSegue hides and shows the toolbar of the full Moonlight window
    Item { id: toolBar }

    Component.onCompleted: {
        SdlGamepadKeyNavigation.enable()
        window.show()
    }
    onClosing: Qt.quit()
    onVisibleChanged: SdlGamepadKeyNavigation.notifyWindowFocus(visible && active)
    onActiveChanged: SdlGamepadKeyNavigation.notifyWindowFocus(visible && active)

    Shortcut { sequence: "Esc"; onActivated: Qt.quit() }

    // Used by StreamSegue.qml
    ErrorMessageDialog {
        id: streamSegueErrorDialog
        property bool quitAfter: false
        onAboutToShow: text = launcher.brand(text)
        onClosed: Qt.quit()
    }

    StackView {
        id: stackView
        anchors.fill: parent
        focus: true
        initialItem: PnsStart { }
    }
}
