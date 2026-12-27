// Bazarish project (c) 2026
pragma Singleton
import QtQuick
QtObject {
    property string transport: "gateway"
    property string gatewayAddress: ""
    property string gatewayOrigin: ""
    property bool gatewayChecking: false
    property string samHost: "127.0.0.1"
    property int samPort: 7656
    property bool samChecking: false
    property string proxyHost: ""
    property int proxyPort: 0
    property bool proxyChecking: false
    signal gatewaySaved()
    signal gatewayRefused(string reason)
    signal samSaved()
    signal samRefused(string reason)
    signal proxyRefused(string reason)
}
