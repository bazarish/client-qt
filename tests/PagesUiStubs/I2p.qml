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
    property bool running: true
    property bool ready: true
    property bool paused: false
    property bool gatewayEnabled: false
    property bool samEnabled: false
    property bool loggingEnabled: false
    property bool proxyUnreachable: false
    property string gatewayHost: ""
    property int privacyLevel: 0
    property int knownRouters: 5000
    property int minKnownRouters: 90
    property int floodfills: 900
    property int inboundTunnels: 12
    property int outboundTunnels: 12
    property var destinations: []
    property bool transportsUnread: false
    property var transports: Array.from({length: 38}, (_, at) => "NTCP2 · 192.0.2." + (100 + at) + ":27545 · oLzReuYfGqBn")
    signal destinationGone()
    function refresh() {}
    signal gatewaySaved()
    signal gatewayRefused(string reason)
    signal samSaved()
    signal samRefused(string reason)
    signal proxyRefused(string reason)
}
