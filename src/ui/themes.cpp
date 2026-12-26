#include "themes.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <algorithm>

QVariantMap themeCatalog() {
    static const QVariantMap catalog = [] {
        QFile file(":/assets/themes.json");
        if (!file.open(QIODevice::ReadOnly)) return QVariantMap{};
        return QJsonDocument::fromJson(file.readAll()).object().toVariantMap();
    }();
    return catalog;
}
static QVariantMap findOption(const QString& group, const QString& key) {
    const auto list = themeCatalog().value(group).toList();
    for (const auto& option : list) {
        const auto value = option.toMap();
        if (value.value("key").toString() == key) return value;
    }
    return list.isEmpty() ? QVariantMap{} : list.first().toMap();
}
void normalizeTheme(QVariantMap& p, bool migrateLegacy) {
    if (migrateLegacy) {
        const QString old = p.value("theme", "dark").toString();
        p["theme_base"] = old == "light" || old == "calcite" ? "white" : "black";
        p["theme_follow_system"] = old == "system";
        p["theme_white_tone"] = old == "calcite" ? "charcoal" : "zinc";
        p["theme_black_tone"] = "zinc";
        p["theme_accent_group"] = "lobe";
        p["theme_accent"] = "purple";
    }
    if (!QStringList{"white","black"}.contains(p.value("theme_base").toString())) p["theme_base"] = "black";
    for (const QString base : {QString("white"),QString("black")}) {
        const QString field = "theme_" + base + "_tone";
        static const QHash<QString, QString> legacyTones{
            {"neutral", "zinc"}, {"paper", "charcoal"}, {"linen", "warm-stone"},
            {"pearl", "obsidian"}, {"mist", "slate"}, {"ink", "slate"},
            {"plum", "obsidian"}, {"coffee", "warm-stone"}
        };
        const QString key = p.value(field).toString();
        p[field] = findOption(base, legacyTones.value(key, key)).value("key", "zinc");
    }
    p["theme_accent_group"] = "lobe";
    static const QHash<QString,QString> stoneToLobe{
        {"charoite","purple"},{"amethyst","purple"},{"emerald","green"},{"malachite","green"},
        {"sapphire","blue"},{"lapis","blue"},{"amber","gold"},{"citrine","yellow"},
        {"aquamarine","cyan"},{"tourmaline","magenta"},{"rhodonite","magenta"},{"garnet","red"},
        {"ruby","red"},{"carnelian","volcano"},{"jasper","volcano"},{"topaz","cyan"}
    };
    const QString accentKey = p.value("theme_accent").toString();
    const QString key = stoneToLobe.value(accentKey, accentKey);
    const auto options = themeCatalog().value("lobe").toList();
    const auto match = std::find_if(options.begin(), options.end(), [&](const QVariant &option) {
        return option.toMap().value("key").toString() == key;
    });
    p["theme_accent"] = match == options.end() ? QStringLiteral("lime") : key;
    p["schema"] = 2;
    // Retain a compatible field for older versions and legacy export.
    p["theme"] = p.value("theme_follow_system").toBool() ? "system" : p.value("theme_base").toString() == "white" ? "light" : "dark";
}
QVariantMap themePalette(const QVariantMap& p, bool dark) {
    const QString base = dark ? "black" : "white";
    auto colors = findOption(base,p.value("theme_"+base+"_tone").toString()).value("colors").toMap();
    const auto accent = findOption("lobe",p.value("theme_accent").toString());
    colors["accent"] = accent.value(base + "Text", accent.value(base));
    colors["accentText"] = colors["accent"];
    colors["accentName"] = accent.value("label");
    colors["primary"] = accent.value(base);
    colors["primaryText"] = accent.value(base+"Ink",dark?"#141414":"#ffffff");
    return colors;
}
