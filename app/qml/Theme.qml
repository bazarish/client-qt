// Bazarish project (c) 2026
pragma Singleton
import QtQuick
import Bazarish

QtObject {
    readonly property bool light: App.lightTheme

    readonly property color bg:        light ? "#eef1ee" : "#16191c"
    readonly property color deep:      light ? "#e2e7e3" : "#0d0f11"
    readonly property color surface:   light ? "#ffffff" : "#1b2026"
    readonly property color surfaceAlt: light ? "#e9eeea" : "#232a31"
    readonly property color border:    light ? "#cfd6d0" : "#262b2f"
    readonly property color border2:   light ? "#a3ada5" : "#5f6c77"
    readonly property color pressed:   light ? "#a3ada5" : "#333a40"
    // A field or a button stands off its window: its edge meets WCAG 2.2 1.4.11 (3:1) on the dark side.
    readonly property color control:      light ? surface : surfaceAlt
    readonly property color controlHover: light ? surfaceAlt : "#2a3139"
    readonly property color controlEdge:  light ? border : border2

    readonly property color text:      light ? "#16191c" : "#d7dbd8"
    readonly property color textDim:   light ? "#4c554f" : "#9ea59e"
    readonly property color textFaint: light ? "#5d665f" : "#879195"
    // A value kept from before, not yet confirmed: grey, and still 4.5:1 on bg, surface and surfaceAlt.
    readonly property color textStale: light ? "#6b6b6b" : "#949494"

    readonly property color green:     light ? "#1f7a14" : "#2aa61b"
    // A filled area: the lightest green under white ink that still holds 4.5:1.
    readonly property color greenFill: light ? "#228716" : green
    readonly property color greenInk:  light ? "#ffffff" : accentInk
    readonly property color greenFillHover: Qt.darker(greenFill, 1.12)
    readonly property color greenFillDown: Qt.darker(greenFill, 1.2)
    readonly property color accentInk: light ? "#f2f4f2" : "#11151a"
    readonly property color accent:    light ? "#1b2026" : "#f2f4f2"
    readonly property color accentText: accentInk
    readonly property color accentHover: light ? "#2b333d" : Qt.darker(accent, 1.12)
    readonly property color accentDown: light ? "#39434e" : Qt.darker(accent, 1.2)
    readonly property color selected:  light ? "#d3e9cb" : "#1a3a22"
    readonly property color selectedInk: light ? "#1a6b11" : authorName
    readonly property color selectedMark: light ? greenFill : green
    readonly property color rowHover:  light ? border : controlHover
    readonly property color hoverTint: light ? Qt.rgba(0, 0, 0, 0.04) : Qt.rgba(1, 1, 1, 0.04)

    readonly property color success:   green
    readonly property color warn:      light ? "#8f5200" : "#ffb454"
    readonly property color searching: light ? "#c48600" : "#ffc83d"
    readonly property color danger:    light ? "#c0261f" : "#ff5b54"
    readonly property color warnFill:  light ? "#ffbf5e" : warn
    readonly property color warnInk:   light ? "#16191c" : accentInk
    readonly property color dangerFill: light ? "#f6d4d1" : "#4d1e1c"
    readonly property color dangerInk: light ? "#8a1a14" : "#ffd7d4"
    readonly property color chipOnPhoto: "#ffffff"
    readonly property color chipOnPhotoInk: "#000000"
    readonly property color photoPlate: Qt.rgba(0, 0, 0, 0.55)
    readonly property color photoPlateHover: Qt.rgba(0, 0, 0, 0.7)
    readonly property color photoPlateHeld: Qt.rgba(0, 0, 0, 0.85)

    // Dark: bubbles stand as far above it in lightness (CIELAB L*) as they do in the light theme.
    readonly property color chatBg:    light ? bg : "#121518"
    readonly property color bubbleOut: light ? "#dbeed4" : "#13261a"
    readonly property color bubbleIn:  light ? "#ffffff" : "#1b2026"
    readonly property color bubbleOutHeld: light ? "#b3d9a6" : "#22442c"
    readonly property color bubbleInHeld: light ? "#d5ddd6" : "#303943"
    readonly property color bubbleMention: light ? "#fbf0d9" : "#2e2716"
    readonly property color mentionEdge: light ? "#a86400" : "#c98f2e"
    readonly property color mentionInk: light ? "#7a4a00" : "#ffc56b"
    readonly property color mentionMarkInk: light ? "#ffffff" : accentInk
    readonly property color authorName: light ? green : "#7fd36f"
    readonly property color reactionMine: light ? "#eef8ea" : "#1f4a26"
    readonly property color reactionMineEdge: light ? greenFill : authorName
    readonly property color reactionMineInk: light ? selectedInk : authorName
    readonly property color reactionOther: light ? "#ffffff" : surfaceAlt
    readonly property color reactionOtherEdge: light ? "#788279" : "#6e787f"
    readonly property color knobOn: greenInk

    readonly property int spacing: 12
    readonly property int radius: 10
    readonly property int radiusSmall: 6
    readonly property int lockLayer: 2000
    readonly property int callLayer: 2100
    readonly property int rowInset: 6
    readonly property int popupGap: 6
    readonly property int avatar: 44
    readonly property int barHeight: 48
    readonly property real speechGain: 4
    // A press that takes focus closes a phone's keyboard and moves the window before it lifts.
    readonly property int pressFocus: App.mobile ? Qt.NoFocus : Qt.StrongFocus
    readonly property int narrowWidth: 560
    readonly property int windowWidth: 460
    readonly property int dialogWidth: 380
    readonly property int windowSideRoom: 24
    readonly property int windowTopRoom: 40
    readonly property int headerInset: 14
    readonly property int headerRowHeight: 40
    readonly property int contentInset: 14

    readonly property int iconInline: 15
    readonly property int presenceDot: 8
    readonly property int typingPencil: 14
    readonly property real typingPencilWeight: 3

    readonly property int fontTiny: 10
    readonly property int fontSmall: 12
    readonly property int fontBody: 14
    readonly property int fontLarge: 16
    readonly property int fontTitle: 17
    readonly property int fontEmoji: 24

    readonly property string fontFamily: "Roboto Mono"
}
