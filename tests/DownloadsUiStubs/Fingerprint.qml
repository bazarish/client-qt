// Bazarish project (c) 2026
import QtQuick.Controls
Label { property string value; property string replacement; text: replacement.length > 0 ? replacement : value }
