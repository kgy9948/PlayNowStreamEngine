import QtQuick 2.0
import QtQuick.Controls 2.2

Item {
    property bool started: false

    function onSessionCreated(appName, session) {
        var component = Qt.createComponent("StreamSegue.qml")
        stackView.push(component.createObject(stackView, { "appName": appName, "session": session, "quitAfter": true }), StackView.Immediate)
    }
    function onFailed(message) {
        spinner.visible = false
        launcher.event("error", message)
        errorDialog.text = launcher.brand(message)
        errorDialog.open()
    }
    function onAppQuitRequired(appName) {
        spinner.visible = false
        quitDialog.appName = appName
        quitDialog.open()
    }

    StackView.onActivated: {
        if (started) return
        started = true
        launcher.sessionCreated.connect(onSessionCreated)
        launcher.failed.connect(onFailed)
        launcher.appQuitRequired.connect(onAppQuitRequired)
        launcher.start()
    }

    Column {
        id: spinner
        anchors.centerIn: parent
        spacing: 14
        BusyIndicator { anchors.horizontalCenter: parent.horizontalCenter; running: visible }
        Label { anchors.horizontalCenter: parent.horizontalCenter; text: launcher.pcName; font.pointSize: 17; font.bold: true }
        Label { anchors.horizontalCenter: parent.horizontalCenter; text: qsTranslate("CliStartStreamSegue", "Establishing connection to PC..."); opacity: 0.7; font.pointSize: 11 }
    }

    ErrorMessageDialog {
        id: errorDialog
        onClosed: Qt.quit()
    }
    NavigableMessageDialog {
        id: quitDialog
        property string appName: ""
        text: qsTranslate("CliStartStreamSegue", "Are you sure you want to quit %1? Any unsaved progress will be lost.").arg(appName)
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: { spinner.visible = true; launcher.quitRunningApp() }
        onRejected: Qt.quit()
    }
}
