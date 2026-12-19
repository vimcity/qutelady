/*
 * Copyright (c) 2026-present, the Ladybird developers.
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <AK/Array.h>
#include <AK/Math.h>
#include <LibWebView/Settings.h>
#include <UI/Qt/KeyboardTheme.h>
#include <UI/Qt/Theme.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QLockFile>
#include <QSaveFile>

#include <QAccessibilityHints>
#include <QGuiApplication>
#include <QPalette>
#include <QStyleHints>
#include <QWidget>

namespace Ladybird::Theme {

static WebView::ThemePreference s_interface_theme { WebView::ThemePreference::System };
static Optional<bool> s_desktop_prefers_dark;

void set_interface_theme(WebView::ThemePreference theme)
{
    s_interface_theme = theme;
}

void set_desktop_prefers_dark(Optional<bool> prefers_dark)
{
    s_desktop_prefers_dark = prefers_dark;
}

Optional<bool> desktop_prefers_dark()
{
    return s_desktop_prefers_dark;
}

static KeyboardTheme s_keyboard;

KeyboardTheme const& keyboard_theme()
{
    return s_keyboard;
}

bool KeyboardTheme::active() const
{
    return preset != "native" && !has_increased_contrast();
}

bool is_dark()
{
    if (s_keyboard.active())
        return true;
    switch (s_interface_theme) {
    case WebView::ThemePreference::Light:
        return false;
    case WebView::ThemePreference::Dark:
        return true;
    case WebView::ThemePreference::System:
        break;
    }

    auto color_scheme = QGuiApplication::styleHints()->colorScheme();
    if (color_scheme != Qt::ColorScheme::Unknown)
        return color_scheme == Qt::ColorScheme::Dark;
    if (s_desktop_prefers_dark.has_value())
        return *s_desktop_prefers_dark;
    return QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
}

bool has_increased_contrast()
{
    return QGuiApplication::styleHints()->accessibility()->contrastPreference() == Qt::ContrastPreference::HighContrast;
}

static QColor rgb(QRgb value)
{
    return QColor::fromRgb(value);
}

static QColor rgba(int red, int green, int blue, qreal alpha)
{
    return QColor(red, green, blue, qRound(alpha * 255));
}

static ChromeColors const light_chrome {
    .strip = rgb(0xdcdce0),
    .toolbar = rgb(0xffffff),
    .sidebar = rgb(0xdcdce0),
    .field = rgba(0, 0, 0, 0.08),
    .field_focused = rgb(0xffffff),
    .text = rgb(0x1d1d1f),
    .muted = rgb(0x5d5d64),
    .icon = rgb(0x3a3a40),
    .disabled = rgb(0xb3b3b9),
    .hover = rgba(0, 0, 0, 0.06),
    .strip_hover = rgba(0, 0, 0, 0.06),
    .separator = rgb(0xbcbcc2),
    .divider = rgb(0xd2d2d6),
    .warning = rgb(0xb25d00),
    .warning_fill = rgb(0xfde0b8),
    .warning_ink = rgb(0x6e3300),
    .frame = rgba(0, 0, 0, 0.18),
    .field_edge = Qt::transparent,
    .active_tab_edge = Qt::transparent,
};

static ChromeColors const dark_chrome {
    .strip = rgb(0x141416),
    .toolbar = rgb(0x2e2e31),
    .sidebar = rgb(0x2e2e31),
    .field = rgba(255, 255, 255, 0.08),
    .field_focused = rgb(0x3a3a3e),
    .text = rgb(0xf2f2f5),
    .muted = rgb(0xacacb4),
    .icon = rgb(0xdcdce1),
    .disabled = rgb(0x5b5b61),
    .hover = rgba(255, 255, 255, 0.06),
    .strip_hover = rgba(255, 255, 255, 0.06),
    .separator = rgb(0x3d3d42),
    .divider = rgb(0x0a0a0c),
    .warning = rgb(0xf2a33a),
    .warning_fill = rgb(0x4f3416),
    .warning_ink = rgb(0xffc46e),
    .frame = rgba(255, 255, 255, 0.10),
    .field_edge = Qt::transparent,
    .active_tab_edge = Qt::transparent,
};

static ChromeColors const private_chrome {
    .strip = rgb(0x110a20),
    .toolbar = rgb(0x2f2347),
    .sidebar = rgb(0x2f2347),
    .field = rgba(255, 255, 255, 0.09),
    .field_focused = rgb(0x3b2e55),
    .text = rgb(0xf3f0fa),
    .muted = rgb(0xb3aac4),
    .icon = rgb(0xe2dcef),
    .disabled = rgb(0x5e566e),
    .hover = rgba(255, 255, 255, 0.07),
    // NB: The strip and the active tab are close in lightness here, so the normal hover would look like the active tab.
    .strip_hover = rgba(255, 255, 255, 0.06),
    .separator = rgb(0x4a3d63),
    .divider = rgb(0x0f0a19),
    .warning = rgb(0xf2a33a),
    .warning_fill = rgb(0x4f3416),
    .warning_ink = rgb(0xffc46e),
    .frame = rgba(255, 255, 255, 0.12),
    .field_edge = Qt::transparent,
    .active_tab_edge = Qt::transparent,
};

static ChromeColors const light_increased_contrast_chrome {
    .strip = rgb(0xcfcfd4),
    .toolbar = rgb(0xffffff),
    .sidebar = rgb(0xcfcfd4),
    .field = rgb(0xffffff),
    .field_focused = rgb(0xffffff),
    .text = rgb(0x000000),
    .muted = rgb(0x3a3a40),
    .icon = rgb(0x1d1d1f),
    .disabled = rgb(0x8e8e93),
    .hover = rgba(0, 0, 0, 0.10),
    .strip_hover = rgba(0, 0, 0, 0.10),
    .separator = rgb(0x8e8e93),
    .divider = rgb(0x6e6e73),
    .warning = rgb(0x8a4700),
    .warning_fill = rgb(0xfbd29c),
    .warning_ink = rgb(0x5a2900),
    .frame = rgba(0, 0, 0, 0.55),
    .field_edge = rgb(0x6e6e73),
    .active_tab_edge = rgb(0x6e6e73),
};

static ChromeColors const dark_increased_contrast_chrome {
    .strip = rgb(0x000000),
    .toolbar = rgb(0x1c1c1e),
    .sidebar = rgb(0x1c1c1e),
    .field = rgb(0x000000),
    .field_focused = rgb(0x000000),
    .text = rgb(0xffffff),
    .muted = rgb(0xd0d0d6),
    .icon = rgb(0xf2f2f5),
    .disabled = rgb(0x8a8a90),
    .hover = rgba(255, 255, 255, 0.14),
    .strip_hover = rgba(255, 255, 255, 0.14),
    .separator = rgb(0x8a8a90),
    .divider = rgb(0x8a8a90),
    .warning = rgb(0xf2a33a),
    .warning_fill = rgb(0x4f3416),
    .warning_ink = rgb(0xffc46e),
    .frame = rgba(255, 255, 255, 0.55),
    .field_edge = rgb(0x8e8e93),
    .active_tab_edge = rgb(0x8a8a90),
};

static PanelColors const light_panel {
    .surface = rgb(0xfbfbfc),
    .text = rgb(0x1d1d1f),
    .body = rgb(0x3a3a40),
    .muted = rgb(0x5d5d64),
    .shortcut = rgb(0x6e6e75),
    .separator = rgb(0xdcdce0),
    .separator_soft = rgb(0xececef),
    .control = rgba(0, 0, 0, 0.06),
    .pressed = rgba(0, 0, 0, 0.09),
    .page = rgb(0xffffff),
    .edge = rgba(0, 0, 0, 0.10),
    .link = rgb(0x0a66d0),
    .warning = rgb(0x8a4700),
    .badge_background = rgba(106, 57, 219, 0.12),
    .badge_text = rgb(0x4d2bb0),
    .information = rgb(0xdce9fb),
};

static PanelColors const dark_panel {
    .surface = rgb(0x333336),
    .text = rgb(0xf2f2f5),
    .body = rgb(0xdcdce1),
    .muted = rgb(0xacacb4),
    .shortcut = rgb(0x9a9aa2),
    .separator = rgb(0x3d3d42),
    .separator_soft = rgb(0x333337),
    .control = rgba(255, 255, 255, 0.10),
    .pressed = rgba(255, 255, 255, 0.14),
    .page = rgb(0x1c1c1e),
    .edge = rgba(255, 255, 255, 0.12),
    .link = rgb(0x6aa8ff),
    .warning = rgb(0xf2a33a),
    .badge_background = rgba(150, 110, 255, 0.22),
    .badge_text = rgb(0xc9b5ff),
    .information = rgba(10, 122, 255, 0.22),
};

static PanelColors const private_panel {
    .surface = private_chrome.field_focused,
    .text = private_chrome.text,
    .body = private_chrome.icon,
    .muted = private_chrome.muted,
    .shortcut = private_chrome.muted,
    .separator = rgb(0x54476d),
    .separator_soft = rgb(0x4a3d63),
    .control = rgba(255, 255, 255, 0.10),
    .pressed = rgba(255, 255, 255, 0.14),
    .page = private_chrome.toolbar,
    .edge = rgba(255, 255, 255, 0.12),
    .link = rgb(0x6aa8ff),
    .warning = private_chrome.warning,
    .badge_background = rgba(150, 110, 255, 0.22),
    .badge_text = rgb(0xc9b5ff),
    .information = rgba(10, 122, 255, 0.22),
};

// How saturated the surfaces are in the tint's hue, and the text and icons on them, which take on only a trace of it.
static constexpr float SURFACE_TINT_SATURATION = 0.22f;
static constexpr float INK_TINT_SATURATION = 0.12f;

// A color theme is made from one or two base colors. Its chrome and panel colors are derived from those of the neutral
// theme, by giving each surface the tint's hue while keeping its lightness, so contrast stays as it is.
// NB: Dark violet surfaces mark private windows, so no theme should tint with a deep violet hue. Lavender is bluer and
//     lighter than the private windows' violet, and its dark surfaces are less saturated to stay clear of them.
struct ColorThemeDefinition {
    // The hue the surfaces take on, or none to keep them neutral.
    Optional<QColor> tint;
    // The color of focus rings, selection and selected rows, or none to follow the system's accent color.
    Optional<QColor> accent;
    // How saturated the surfaces of the dark appearance are in the tint's hue.
    float dark_surface_saturation { SURFACE_TINT_SATURATION };
};

// Each tinted theme is made from a single base color, which is both its tint and its accent.
static ColorThemeDefinition color_theme_definition(WebView::ColorTheme theme)
{
    auto from_base_color = [](QRgb base_color) {
        return ColorThemeDefinition { .tint = rgb(base_color), .accent = rgb(base_color) };
    };

    switch (theme) {
    case WebView::ColorTheme::Neutral:
        return {};
    case WebView::ColorTheme::Harbor:
        return from_base_color(0x2f6fd6);
    case WebView::ColorTheme::Glacier:
        return from_base_color(0x1798b8);
    case WebView::ColorTheme::Lagoon:
        return from_base_color(0x12957f);
    case WebView::ColorTheme::Moss:
        return from_base_color(0x3b8f3e);
    case WebView::ColorTheme::Saffron:
        return from_base_color(0xc99500);
    case WebView::ColorTheme::Copper:
        return from_base_color(0xd0631c);
    case WebView::ColorTheme::Cherry:
        return from_base_color(0xd1344b);
    case WebView::ColorTheme::Blossom:
        return from_base_color(0xd2459a);
    case WebView::ColorTheme::Lavender: {
        auto definition = from_base_color(0x7563d4);
        definition.dark_surface_saturation = 0.14f;
        return definition;
    }
    }
    VERIFY_NOT_REACHED();
}

// NB: Translucent fills, such as hovers and the address field, stay neutral, and take on the tint of the surface below.
static void tint(QColor& color, QColor const& tint, float saturation)
{
    if (color.alpha() != 255)
        return;
    color = QColor::fromHslF(tint.hslHueF(), saturation, color.lightnessF());
}

static ChromeColors derive_chrome(ChromeColors const& neutral, Optional<QColor> const& tint_color, float surface_saturation)
{
    auto colors = neutral;
    if (!tint_color.has_value())
        return colors;
    for (auto* surface : { &colors.strip, &colors.toolbar, &colors.sidebar, &colors.field_focused, &colors.separator, &colors.divider })
        tint(*surface, *tint_color, surface_saturation);
    for (auto* ink : { &colors.text, &colors.muted, &colors.icon, &colors.disabled })
        tint(*ink, *tint_color, INK_TINT_SATURATION);
    return colors;
}

// https://www.w3.org/TR/WCAG21/#dfn-relative-luminance
static float relative_luminance(QColor const& color)
{
    auto linear = [](float channel) { return channel <= 0.04045f ? channel / 12.92f : AK::pow((channel + 0.055f) / 1.055f, 2.4f); };
    return (0.2126f * linear(color.redF())) + (0.7152f * linear(color.greenF())) + (0.0722f * linear(color.blueF()));
}

// https://www.w3.org/TR/WCAG21/#dfn-contrast-ratio
static float contrast_ratio(QColor const& a, QColor const& b)
{
    auto lighter = max(relative_luminance(a), relative_luminance(b));
    auto darker = min(relative_luminance(a), relative_luminance(b));
    return (lighter + 0.05f) / (darker + 0.05f);
}

enum class Adjustment {
    Darken,
    Lighten,
};

// Steps the color's lightness until it has at least the given contrast with the background.
static QColor with_contrast(QColor color, QColor const& background, float minimum_ratio, Adjustment adjustment)
{
    auto step = adjustment == Adjustment::Darken ? -0.02f : 0.02f;
    while (contrast_ratio(color, background) < minimum_ratio) {
        auto lightness = color.lightnessF() + step;
        if (lightness <= 0 || lightness >= 1)
            break;
        color = QColor::fromHslF(color.hslHueF(), color.hslSaturationF(), lightness);
    }
    return color;
}

static PanelColors derive_panel(PanelColors const& neutral, Optional<QColor> const& tint_color, float surface_saturation)
{
    auto colors = neutral;
    if (!tint_color.has_value())
        return colors;
    for (auto* surface : { &colors.surface, &colors.separator, &colors.separator_soft, &colors.page })
        tint(*surface, *tint_color, surface_saturation);
    for (auto* ink : { &colors.text, &colors.body, &colors.muted, &colors.shortcut })
        tint(*ink, *tint_color, INK_TINT_SATURATION);
    // NB: The tint can take the shortcuts, which are as small as other text, below what text needs on the panel.
    colors.shortcut = with_contrast(colors.shortcut, colors.surface, 4.5f, colors.surface.lightnessF() < 0.5f ? Adjustment::Lighten : Adjustment::Darken);
    return colors;
}

static ChromeColors s_keyboard_chrome;
static PanelColors s_keyboard_panel;

QString load_keyboard_theme(QString const& config_path, QString const& preset)
{
    QFile file(QFileInfo(config_path).dir().filePath("theme.json"));
    QLockFile lock(file.fileName() + ".lock");
    if (!preset.isEmpty() && (QFileInfo(file).isSymLink() || !lock.tryLock(0)))
        return "theme.json: cannot safely edit this file";
    KeyboardTheme next;
    QJsonObject root;
    if (file.exists()) {
        if (!file.open(QIODevice::ReadOnly))
            return "theme.json: " + file.errorString();
        QJsonParseError error;
        auto json = QJsonDocument::fromJson(file.readAll(), &error);
        if (error.error != QJsonParseError::NoError || !json.isObject())
            return "theme.json: expected a JSON object";
        root = json.object();
        file.close();
    }
    if (preset.startsWith("omnibar ")) {
        auto mode = preset.mid(8);
        if (mode == "toggle")
            mode = s_keyboard.omnibar == "docked" ? s_keyboard.floating_style : "docked";
        if (mode != "docked")
            root.insert("omnibar.floating", mode);
        else if (s_keyboard.omnibar != "docked")
            root.insert("omnibar.floating", s_keyboard.omnibar);
        root.insert("omnibar", mode);
    } else if (!preset.isEmpty())
        root.insert("preset", preset);
    auto settings = root;
    if (root.contains("omnibar"))
        next.omnibar = root.take("omnibar").toString();
    if (next.omnibar != "docked" && next.omnibar != "matte" && next.omnibar != "glass")
        return "theme.json: omnibar must be docked, matte or glass";
    if (root.contains("omnibar.floating"))
        next.floating_style = root.take("omnibar.floating").toString();
    if (next.floating_style != "matte" && next.floating_style != "glass")
        return "theme.json: omnibar.floating must be matte or glass";
    if (root.contains("preset"))
        next.preset = root.take("preset").toString();
    if (next.preset != "matte" && next.preset != "native" && next.preset != "qute" && next.preset != "frappe")
        return "theme.json: preset must be matte, native, qute or frappe";

    auto qute = next.preset == "qute";
    auto base = qute ? "#1e1e2e" : "#303446";
    auto crust = qute ? "#16141f" : "#232634";
    auto mantle = qute ? "#221e35" : "#292c3c";
    auto text = qute ? "#cdd6f4" : "#c6d0f5";
    auto blue = qute ? "#89b4fa" : "#8caaee";
    auto mauve = qute ? "#cba6f7" : "#ca9ee6";
    auto pink = qute ? "#f5c2e7" : "#f4b8e4";
    auto muted = qute ? "#a896d3" : "#a5adce";
    auto selected = qute ? "#2d2b5f" : "#51576d";
    next.colors = {
        { "tabs.bg", mantle },
        { "tabs.fg", muted },
        { "tabs.selected.bg", blue },
        { "tabs.selected.fg", base },
        { "tabs.hover.bg", selected },
        { "tabs.pinned.bg", qute ? "#313451" : "#414559" },
        { "toolbar.bg", base },
        { "toolbar.fg", text },
        { "toolbar.muted", muted },
        { "address.bg", crust },
        { "address.focused.bg", mantle },
        { "statusbar.normal.bg", crust },
        { "statusbar.normal.fg", text },
        { "statusbar.insert.bg", blue },
        { "statusbar.insert.fg", base },
        { "statusbar.caret.bg", mauve },
        { "statusbar.caret.fg", base },
        { "statusbar.selection.bg", pink },
        { "statusbar.selection.fg", base },
        { "statusbar.passthrough.bg", base },
        { "statusbar.passthrough.fg", pink },
        { "statusbar.command.bg", base },
        { "statusbar.command.fg", text },
        { "completion.fg", text },
        { "completion.odd.bg", mantle },
        { "completion.even.bg", crust },
        { "completion.selected.bg", selected },
        { "completion.selected.fg", text },
        { "hints.bg", qute ? "#f5b041" : "#e5c890" },
        { "hints.fg", base },
    };
    if (next.preset == "matte") {
        next.family = QGuiApplication::font().family();
        next.tabs_size = 13;
        next.status_size = 13;
        next.completion_size = 14;
        next.padding = 10;
        next.colors["tabs.bg"] = "#202128";
        next.colors["tabs.fg"] = "#c0c1ce";
        next.colors["tabs.selected.bg"] = "#414351";
        next.colors["tabs.selected.fg"] = "#faf9ff";
        next.colors["tabs.hover.bg"] = "#333540";
        next.colors["tabs.pinned.bg"] = "#2e303a";
        next.colors["toolbar.bg"] = "#24252e";
        next.colors["toolbar.fg"] = "#eeeef6";
        next.colors["statusbar.normal.bg"] = "#202128";
        next.colors["statusbar.normal.fg"] = "#c8bbff";
        next.colors["statusbar.insert.bg"] = "#c8bbff";
        next.colors["statusbar.caret.bg"] = "#edc58a";
        next.colors["statusbar.selection.bg"] = "#f3b4d4";
        next.colors["statusbar.command.bg"] = "#2b2c37";
        next.colors["statusbar.command.fg"] = "#faf9ff";
        next.colors["completion.odd.bg"] = "#24252e";
        next.colors["completion.even.bg"] = "#262730";
        next.colors["completion.fg"] = "#e1e1ef";
        next.colors["completion.selected.bg"] = "#41475f";
        next.colors["completion.selected.fg"] = "#ffffff";
    }
    if (root.contains("font.family")) {
        next.family = root.take("font.family").toString().trimmed();
        if (next.family.isEmpty() || next.family.size() > 128)
            return "theme.json: invalid font.family";
    }
    struct Metric {
        QString key;
        int* value;
        int minimum;
        int maximum;
    };
    Metric metrics[] {
        { "font.tabs", &next.tabs_size, 9, 16 },
        { "font.statusbar", &next.status_size, 9, 24 },
        { "font.completion", &next.completion_size, 9, 24 },
        { "font.hints", &next.hints_size, 9, 26 },
        { "tabs.max_width", &next.tab_width, 80, 480 },
        { "completion.rows", &next.rows, 1, 12 },
        { "padding", &next.padding, 0, 24 },
        { "ui.radius", &next.radius, 0, 10 },
    };
    for (auto& metric : metrics) {
        if (!root.contains(metric.key))
            continue;
        auto value = root.take(metric.key).toInt(-1);
        if (value < metric.minimum || value > metric.maximum)
            return QString("theme.json: %1 must be %2 to %3").arg(metric.key).arg(metric.minimum).arg(metric.maximum);
        *metric.value = value;
    }
    for (auto it = root.begin(); it != root.end(); ++it) {
        if (!next.colors.contains(it.key()))
            return "theme.json: unknown option " + it.key();
        auto hex = it.value().toString();
        QColor color(hex);
        if (hex.size() != 7 || !hex.startsWith('#') || !color.isValid())
            return "theme.json: expected #RRGGBB for " + it.key();
        next.colors[it.key()] = color;
    }
    if (!preset.isEmpty()) {
        auto bytes = QJsonDocument(settings).toJson();
        QSaveFile output(file.fileName());
        if (!output.open(QIODevice::WriteOnly) || output.write(bytes) != bytes.size() || !output.commit())
            return "theme.json: " + output.errorString();
    }
    auto chrome = dark_chrome;
    chrome.strip = chrome.sidebar = next.color("tabs.bg");
    chrome.toolbar = next.color("toolbar.bg");
    chrome.field = next.color("address.bg");
    chrome.field_focused = next.color("address.focused.bg");
    chrome.text = chrome.icon = next.color("toolbar.fg");
    chrome.muted = next.color("toolbar.muted");
    chrome.hover = chrome.strip_hover = next.color("tabs.hover.bg");
    chrome.separator = chrome.divider = next.color("address.bg");
    auto panel = dark_panel;
    panel.surface = chrome.toolbar;
    panel.text = panel.body = chrome.text;
    panel.muted = panel.shortcut = chrome.muted;
    panel.pressed = chrome.hover;
    panel.page = chrome.field;
    s_keyboard_chrome = chrome;
    s_keyboard_panel = panel;
    s_keyboard = std::move(next);
    return {};
}

static QFont keyboard_font(int size)
{
    QFont font(s_keyboard.family);
    font.setPixelSize(size);
    return font;
}

void style_keyboard_status(QLabel& label)
{
    auto* bar = label.parentWidget();
    bool mode_label = label.objectName() == "keyboardMode";
    if (mode_label) {
        label.setAlignment(Qt::AlignCenter);
        label.setMinimumWidth(0);
    }
    if (mode_label && bar) {
        auto style = s_keyboard.active() ? QString("QWidget#keyboardStatusBar { background: %1; border-top: 1px solid rgba(255,255,255,25); }")
                                               .arg(s_keyboard.color("statusbar.normal.bg").name())
                                         : QString {};
        if (bar->layout()) {
            int inset = s_keyboard.active() && s_keyboard.radius ? 3 : 0;
            bar->layout()->setContentsMargins(2 * inset, inset, 2 * inset, inset);
        }
        if (bar->styleSheet() != style)
            bar->setStyleSheet(style);
    }
    if (!s_keyboard.active()) {
        label.setStyleSheet({});
        label.setFont({});
        label.setContentsMargins(6, 0, 6, 0);
        return;
    }
    auto text = label.text();
    QString mode = "normal";
    if (text == "INSERT")
        mode = "insert";
    else if (text == "CARET")
        mode = "caret";
    else if (text == "VISUAL")
        mode = "selection";
    else if (text.startsWith("PASSTHROUGH"))
        mode = "passthrough";
    label.setFont(keyboard_font(s_keyboard.status_size));
    if (s_keyboard.radius) {
        auto font = label.font();
        font.setWeight(mode_label ? QFont::DemiBold : QFont::Normal);
        label.setFont(font);
        label.setContentsMargins(s_keyboard.padding, 2, s_keyboard.padding, 2);
        if (mode_label) {
            // Reserve the widest mode name, while allowing longer command feedback.
            int width = 0;
            for (auto name : { "NORMAL", "INSERT", "CARET", "VISUAL" })
                width = qMax(width, label.fontMetrics().horizontalAdvance(QString::fromLatin1(name)));
            label.setMinimumWidth(width + 2 * s_keyboard.padding + 6);
        }
        auto bg = s_keyboard.color("statusbar." + mode + ".bg");
        auto fg = s_keyboard.color("statusbar." + mode + ".fg");
        if (mode_label && mode == "normal")
            bg = bg.lighter(145);
        label.setStyleSheet(QString("background-color: %1; color: %2; border: 1px solid %3; border-radius: %4px;")
                .arg(bg.name(), fg.name(), mode_label ? "rgba(255,255,255,32)" : "transparent")
                .arg(s_keyboard.radius));
        return;
    }
    label.setContentsMargins(s_keyboard.padding, 1, s_keyboard.padding, 1);
    label.setStyleSheet(QString("background-color: %1; color: %2;")
            .arg(s_keyboard.color("statusbar." + mode + ".bg").name(), s_keyboard.color("statusbar." + mode + ".fg").name()));
}

void style_keyboard_palette(QLineEdit& edit, QListWidget& rows)
{
    if (!s_keyboard.active()) {
        edit.setAttribute(Qt::WA_MacShowFocusRect, true);
        edit.setStyleSheet({});
        rows.setStyleSheet({});
        rows.setAlternatingRowColors(false);
        edit.setFont({});
        rows.setFont({});
        return;
    }
    auto color = [](QString const& key) { return s_keyboard.color(key).name(); };
    edit.setFont(keyboard_font(s_keyboard.status_size));
    rows.setFont(keyboard_font(s_keyboard.completion_size));
    if (s_keyboard.radius) {
        rows.setAlternatingRowColors(false);
        edit.setAttribute(Qt::WA_MacShowFocusRect, false);
        edit.setStyleSheet(QString("QLineEdit { background: %1; color: %2; border: 1px solid rgba(255,255,255,38);"
                                   "border-radius: %3px; margin: 4px 6px 6px; padding: 5px %4px;"
                                   "selection-background-color: %5; selection-color: %6; }"
                                   "QLineEdit:focus { border-color: %7; }")
                .arg(color("statusbar.command.bg"), color("statusbar.command.fg"))
                .arg(s_keyboard.radius).arg(s_keyboard.padding)
                .arg(color("completion.selected.bg"), color("completion.selected.fg"), color("statusbar.insert.bg")));
        rows.setStyleSheet(QString("QListWidget { background: %1; color: %2; border: 0; padding: 3px 5px; }"
                                   "QScrollBar:vertical { background: %1; width: 7px; border: none; }"
                                   "QScrollBar::handle:vertical { background: rgba(190,193,215,95); border-radius: 3px; min-height: 18px; }"
                                   "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }"
                                   "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }"
                                   "QListWidget::item { padding: 4px %3px; border-radius: %4px; border: 1px solid transparent; }"
                                   "QListWidget::item:hover { background: %5; }"
                                   "QListWidget::item:selected { background: %6; color: %7; border-color: rgba(255,255,255,32); }")
                .arg(color("completion.odd.bg"), color("completion.fg"))
                .arg(s_keyboard.padding).arg(s_keyboard.radius)
                .arg(color("tabs.hover.bg"), color("completion.selected.bg"), color("completion.selected.fg")));
        return;
    }
    rows.setAlternatingRowColors(true);
    edit.setStyleSheet(QString("QLineEdit { background: %1; color: %2; border: none; padding: 2px %3px; selection-background-color: %4; selection-color: %5; }")
            .arg(color("statusbar.command.bg"), color("statusbar.command.fg"))
            .arg(s_keyboard.padding)
            .arg(color("completion.selected.bg"), color("completion.selected.fg")));
    rows.setStyleSheet(QString("QListWidget { background: %1; alternate-background-color: %2; color: %3; border: none; }"
                               "QListWidget::item { padding: 2px %4px; } QListWidget::item:selected { background: %5; color: %6; }")
            .arg(color("completion.odd.bg"), color("completion.even.bg"), color("completion.fg"))
            .arg(s_keyboard.padding)
            .arg(color("completion.selected.bg"), color("completion.selected.fg")));
}

static ColorThemeDefinition s_color_theme;
static ChromeColors s_light_chrome = light_chrome;
static ChromeColors s_dark_chrome = dark_chrome;
static PanelColors s_light_panel = light_panel;
static PanelColors s_dark_panel = dark_panel;

void set_color_theme(WebView::ColorTheme theme)
{
    s_color_theme = color_theme_definition(theme);
    s_light_chrome = derive_chrome(light_chrome, s_color_theme.tint, SURFACE_TINT_SATURATION);
    s_dark_chrome = derive_chrome(dark_chrome, s_color_theme.tint, s_color_theme.dark_surface_saturation);
    s_light_panel = derive_panel(light_panel, s_color_theme.tint, SURFACE_TINT_SATURATION);
    s_dark_panel = derive_panel(dark_panel, s_color_theme.tint, s_color_theme.dark_surface_saturation);
}

// NB: With increased contrast, the chrome stays neutral whatever the color theme.
ChromeColors const& chrome()
{
    if (has_increased_contrast())
        return is_dark() ? dark_increased_contrast_chrome : light_increased_contrast_chrome;
    if (s_keyboard.active())
        return s_keyboard_chrome;
    return is_dark() ? s_dark_chrome : s_light_chrome;
}

static constexpr auto PRIVATE_WINDOW_PROPERTY = "ladybirdPrivateWindow";

// NB: Style sheets give each widget a whole palette of its own, so a window's palette does not reach the widgets in it.
//     The window is marked instead, and a palette marked as private is made for the chrome in it.
void mark_private_window(QWidget& window)
{
    window.setProperty(PRIVATE_WINDOW_PROPERTY, true);
}

// NB: A palette is marked as private by its color for visited links, which nothing in the chrome uses.
QPalette chrome_palette(QWidget const& widget)
{
    auto palette = widget.palette();
    if (auto const* window = widget.window(); window && window->property(PRIVATE_WINDOW_PROPERTY).toBool())
        palette.setColor(QPalette::LinkVisited, private_chrome.strip);
    return palette;
}

bool is_private(QPalette const& palette)
{
    return palette.color(QPalette::LinkVisited) == private_chrome.strip;
}

ChromeColors const& chrome(QPalette const& palette)
{
    return is_private(palette) ? private_chrome : chrome();
}

ChromeColors const& chrome(QWidget const& widget)
{
    return chrome(chrome_palette(widget));
}

bool is_dark(QPalette const& palette)
{
    return is_private(palette) || is_dark();
}

bool is_dark(QWidget const& widget)
{
    return is_dark(chrome_palette(widget));
}

QPalette interface_palette(QPalette palette)
{
    auto palette_is_dark = palette.color(QPalette::Window).lightness() < 128;
    if (palette_is_dark == is_dark())
        return palette;

    auto const& colors = panel();
    palette.setColor(QPalette::Window, colors.surface);
    palette.setColor(QPalette::WindowText, colors.text);
    palette.setColor(QPalette::Base, colors.page);
    palette.setColor(QPalette::Text, colors.text);
    palette.setColor(QPalette::Button, colors.surface);
    palette.setColor(QPalette::ButtonText, colors.body);
    palette.setColor(QPalette::PlaceholderText, colors.muted);
    palette.setColor(QPalette::Link, colors.link);
    for (auto role : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText })
        palette.setColor(QPalette::Disabled, role, colors.muted);
    return palette;
}

PanelColors const& panel()
{
    if (s_keyboard.active())
        return s_keyboard_panel;
    return is_dark() ? s_dark_panel : s_light_panel;
}

PanelColors const& panel(QPalette const& palette)
{
    return is_private(palette) ? private_panel : panel();
}

PanelColors const& panel(QWidget const& widget)
{
    return panel(chrome_palette(widget));
}

struct AccentColor {
    int hue;
    QColor light;
    QColor dark;
};

// The accent colors the system offers, each with a variant that clears 3:1 on the light toolbar and one that clears it
// on the dark toolbar. The hues are those of the system's own swatches.
static Array<AccentColor, 7> const accent_colors { {
    { 211, rgb(0x0a7aff), rgb(0x0a7aff) }, // Blue
    { 298, rgb(0xa550a7), rgb(0xc47fc6) }, // Purple
    { 332, rgb(0xe0438f), rgb(0xf2509e) }, // Pink
    { 357, rgb(0xee3b31), rgb(0xee3b31) }, // Red
    { 28, rgb(0xc96400), rgb(0xf7821b) },  // Orange
    { 46, rgb(0x9a7b00), rgb(0xf5c400) },  // Yellow
    { 104, rgb(0x208a3a), rgb(0x30b14f) }, // Green
} };
static AccentColor const graphite_accent { 0, rgb(0x7c7c82), rgb(0x8c8c92) };

static AccentColor const& system_accent_color()
{
    auto system_accent = QGuiApplication::palette().color(QPalette::Accent);
    if (system_accent.hsvSaturation() < 40)
        return graphite_accent;

    auto hue_distance = [&](int hue) {
        auto distance = abs(system_accent.hsvHue() - hue);
        return min(distance, 360 - distance);
    };

    auto const* closest = accent_colors.data();
    for (auto const& accent : accent_colors) {
        if (hue_distance(accent.hue) < hue_distance(closest->hue))
            closest = &accent;
    }
    return *closest;
}

static Optional<QColor> s_desktop_accent;

void set_desktop_accent(Optional<QColor> color)
{
    s_desktop_accent = move(color);
}

Optional<QColor> const& desktop_accent()
{
    return s_desktop_accent;
}

// The theme's accent clears 3:1 on the toolbar, darker on the light appearance and lighter on the dark one.
static QColor accent(bool dark, QColor const& toolbar)
{
    if (auto const& base_color = s_color_theme.accent.has_value() ? s_color_theme.accent : s_desktop_accent; base_color.has_value())
        return with_contrast(*base_color, toolbar, 3, dark ? Adjustment::Lighten : Adjustment::Darken);
    auto const& accent = system_accent_color();
    return dark ? accent.dark : accent.light;
}

QColor accent()
{
    return accent(is_dark(), chrome().toolbar);
}

// On the dark appearance, the focus ring is a lighter tint of the accent, as the accent itself is too deep there.
static QColor focus_color()
{
    auto color = accent();
    if (!is_dark())
        return color;
    auto lighten = [](int channel) { return channel + qRound((255 - channel) * 0.2); };
    return QColor(lighten(color.red()), lighten(color.green()), lighten(color.blue()));
}

QColor focus_edge()
{
    auto color = focus_color();
    if (is_dark())
        color.setAlphaF(0.75f);
    return color;
}

QColor focus_ring()
{
    auto color = focus_color();
    color.setAlphaF(0.16f);
    return color;
}

static TextSelectionColors text_selection(QPalette::ColorGroup group, bool dark, QColor const& toolbar, QColor const& text)
{
    // NB: The system's colors suit only chrome of the system's own appearance, which a private window may not have. A
    //     desktop accent is tinted like a theme's, as the desktop's own text fields show it.
    if (!s_color_theme.accent.has_value() && !s_desktop_accent.has_value()) {
        auto system_palette = QGuiApplication::palette();
        auto system_is_dark = system_palette.color(QPalette::Window).lightness() < 128;
        if (system_is_dark == dark)
            return { system_palette.color(group, QPalette::Highlight), system_palette.color(group, QPalette::HighlightedText) };
    }

    if (group != QPalette::Active)
        return { dark ? rgba(255, 255, 255, 0.14) : rgba(0, 0, 0, 0.10), text };

    auto background = accent(dark, toolbar);
    background.setAlphaF(dark ? 0.40f : 0.28f);
    return { background, text };
}

TextSelectionColors address_field_text_selection(QPalette const& palette, QPalette::ColorGroup group)
{
    auto const& colors = chrome(palette);
    return text_selection(group, is_dark(palette), colors.toolbar, colors.text);
}

TextSelectionColors panel_text_selection(QPalette::ColorGroup group, QColor const& text)
{
    return text_selection(group, is_dark(), chrome().toolbar, text);
}

// The accent fills primary buttons, selected rows and checked buttons deep enough that white text on them clears 4.5:1.
QColor accent_fill()
{
    if (auto const& base_color = s_color_theme.accent.has_value() ? s_color_theme.accent : s_desktop_accent; base_color.has_value())
        return with_contrast(*base_color, Qt::white, 4.5f, Adjustment::Darken);
    auto const& accent = system_accent_color();
    return with_contrast(is_dark() ? accent.dark : accent.light, Qt::white, 4.5f, Adjustment::Darken);
}

QColor primary()
{
    if (s_color_theme.accent.has_value())
        return accent_fill();
    return rgb(0x0a66d0);
}

// A selected row is filled with the primary blue, a little softer on the dark appearance.
QColor selected_row()
{
    if (s_color_theme.accent.has_value())
        return accent_fill();
    return is_dark() ? rgb(0x2463b8) : primary();
}

// The logomark clears 3:1 on both the strip and the toolbar, and 4.5:1 in a tinted theme, as the Ladybird button sits
// on either, depending on where the tabs are.
LogomarkColors logomark()
{
    auto adjustment = is_dark() ? Adjustment::Lighten : Adjustment::Darken;
    auto with_contrast_on_chrome = [&](QColor color, float minimum_ratio) {
        color = with_contrast(color, chrome().strip, minimum_ratio, adjustment);
        return with_contrast(color, chrome().toolbar, minimum_ratio, adjustment);
    };
    if (!s_color_theme.accent.has_value()) {
        if (is_dark())
            return { with_contrast_on_chrome(rgb(0x8fa8ff), 3), with_contrast_on_chrome(rgb(0xb68cff), 3) };
        return { with_contrast_on_chrome(rgb(0x301c7b), 3), with_contrast_on_chrome(rgb(0x8966e4), 3) };
    }
    auto color = with_contrast_on_chrome(*s_color_theme.accent, 4.5f);
    return { color, color };
}

// A favicon in a single color takes the color of the chrome's icons, and clears 3:1 on both the strip and the toolbar,
// as a tab sits on either.
QColor single_color_favicon(QWidget const& widget)
{
    auto const& colors = chrome(widget);
    auto adjustment = colors.toolbar.lightnessF() < 0.5f ? Adjustment::Lighten : Adjustment::Darken;
    auto color = with_contrast(colors.icon, colors.strip, 3, adjustment);
    return with_contrast(color, colors.toolbar, 3, adjustment);
}

}
