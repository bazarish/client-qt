// Bazarish project (c) 2026
pragma Singleton
import QtQuick
QtObject {
    property string transport: "embedded"
    property string gatewayOrigin: ""
    property bool gatewayChecking: false
    signal gatewaySaved()
    signal gatewayRefused(string reason)
    function checkAndSaveGateway(link) {}
    function useGateway(on) {}
}
