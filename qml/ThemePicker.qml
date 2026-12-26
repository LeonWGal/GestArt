import QtQuick
import QtQuick.Layouts
import "GalTheme.js" as Gal

ColumnLayout {
    id: picker
    required property var draft
    property bool compact: false
    signal edited(string key, var value)
    signal editedMultiple(var map)
    readonly property string base: draft.theme_follow_system
        ? (Theme.dark ? "black" : "white")
        : (draft.theme_base || "black")
    readonly property string toneKey: "theme_" + base + "_tone"
    readonly property string swatchMode: base === "black" ? "dark" : "light"
    readonly property var tones: app.themeCatalog[base]
    readonly property var accents: app.themeCatalog.lobe
    spacing: 10

    function toneName(tone) {
        return i18n.language === "ru" ? tone.labelRu : Theme.t(tone.label);
    }

    component RowLabel: Text {
        Layout.fillWidth: true
        color: Theme.text
        font.family: Theme.font; font.pixelSize: Theme.typography.body
        wrapMode: Text.WordWrap
    }
    component PaletteGrid: GalSwatchGrid {
        Layout.fillWidth: true
        ink: Theme.text
        border: Theme.border
        tileHeight: picker.compact ? 35 : 50
    }

    GalThemeSwitch {
        Layout.fillWidth: true
        title: Theme.t("Color theme")
        lightLabel: Theme.t("Light appearance")
        darkLabel: Theme.t("Dark appearance")
        dark: picker.base === "black"
        ink: Theme.text
        track: Theme.raised
        activeSurface: dark ? Theme.hover : Theme.panel
        rim: Theme.border
        hoverSurface: Theme.hover
        focusInk: Theme.accent
        motion: app.settings.reduce_motion ? 0 : 180
        iconSource: (name, ink) => "image://icons/" + name + "/" + ink.toString().slice(1)
        onSelected: dark => picker.editedMultiple({ theme_base: dark ? "black" : "white", theme_follow_system: false })
    }
    PaletteGrid {
        objectName: "appearanceAccent"
        title: Theme.t("Accent color")
        minimumTileWidth: picker.compact ? 48 : 62
        options: picker.accents.map(option => {
            const accent = Gal.accentFor("lobe-" + option.key);
            return {
                key: option.key,
                label: option.label.replace(/^Lobe /, ""),
                color: accent[picker.swatchMode + "Swatch"],
                ink: accent[picker.swatchMode + "SwatchInk"]
            };
        })
        selectedKey: picker.draft.theme_accent || "lime"
        onSelected: key => picker.editedMultiple({ theme_accent_group: "lobe", theme_accent: key })
    }
    PaletteGrid {
        objectName: "appearanceTone"
        title: Theme.t("Undertone")
        maximumColumns: 4
        minimumTileWidth: picker.compact ? 58 : 76
        options: picker.tones.map(tone => ({
            key: tone.key,
            label: picker.toneName(tone),
            color: tone.colors.canvas,
            ink: Gal.toneFor(tone.key)[picker.swatchMode + "SwatchInk"]
        }))
        selectedKey: picker.draft[picker.toneKey] || "zinc"
        onSelected: key => picker.edited(picker.toneKey, key)
    }
    GalSwitchRow {
        objectName: "appearanceGlass"
        Layout.fillWidth: true
        text: Theme.t("Glass effect")
        checked: picker.draft.interface_glass !== false
        ink: Theme.text
        muted: Theme.muted
        rim: Theme.border
        track: Theme.raised
        accent: Theme.primary
        onAccent: Theme.primaryText
        focusInk: Theme.accent
        motion: app.settings.reduce_motion ? 0 : 150
        onToggled: picker.edited("interface_glass", checked)
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 12
        RowLabel { text: Theme.t("Follow system appearance") }
        LobeSwitch {
            Layout.preferredWidth: 40
            Accessible.name: Theme.t("Follow system appearance")
            checked: picker.draft.theme_follow_system || false
            onToggled: picker.edited("theme_follow_system", checked)
        }
    }
}
