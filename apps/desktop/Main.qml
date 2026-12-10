import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    width: 800
    height: 520
    visible: true
    title: "RemoteDesk — Development"
    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 64, 520)
        spacing: 20
        Label { text: "RemoteDesk"; font.pixelSize: 36; font.bold: true }
        Label { text: "Offline · Device not enrolled"; Accessible.name: text }
        Label {
            text: "Enrollment and connections are not available in this development build."
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
        TextField {
            Layout.fillWidth: true
            placeholderText: "Nine-digit remote device ID"
            Accessible.name: "Remote device ID"
            maximumLength: 9
            validator: RegularExpressionValidator { regularExpression: /[1-9][0-9]{8}/ }
        }
        Button { text: "Connect"; enabled: false }
        Label {
            text: "Sessions require host approval. View-only will be the default."
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
    }
}
