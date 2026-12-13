/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <UI/Qt/KeyboardPageStyle.h>
#include <UI/Qt/KeyboardStylus.h>

namespace Ladybird::KeyboardPageStyle {

struct Palette {
    char const* name;
    char const* background;
    char const* panel;
    char const* foreground;
    char const* muted;
    char const* accent;
    char const* edge;
    char const* visited;
};

static constexpr Palette palettes[] = {
    { "frappe", "#303446", "#414559", "#c6d0f5", "#a5adce", "#8caaee", "#626880", "#ca9ee6" },
    { "kanagawa", "#1f1f28", "#2a2a37", "#dcd7ba", "#c8c093", "#7e9cd8", "#54546d", "#957fb8" },
    { "tokyo-night", "#24283b", "#292e42", "#c0caf5", "#a9b1d6", "#7aa2f7", "#565f89", "#bb9af7" },
    { "everforest", "#2d353b", "#374145", "#d3c6aa", "#b4b9a2", "#a7c080", "#56635f", "#d699b6" },
    { "nord", "#2e3440", "#3b4252", "#eceff4", "#d8dee9", "#b5baff", "#4c566a", "#b48ead" },
    { "mocha", "#1e1e2e", "#313244", "#cdd6f4", "#bac2de", "#89b4fa", "#585b70", "#cba6f7" },
};

static QJsonObject settings;
static KeyboardStylus stylus;

QStringList presets(bool site)
{
    QStringList names;
    for (auto const& palette : palettes)
        names << palette.name;
    names << "auto" << "off";
    if (site)
        names << "stylus" << "inherit";
    return names;
}

static QString path_for(QString const& config)
{
    return QFileInfo(config).dir().filePath("page-themes.json");
}

static QString host(QUrl const& url)
{
    if (url.scheme() != "http" && url.scheme() != "https")
        return {};
    return url.host(QUrl::FullyEncoded).toLower();
}

static QString read(QString const& path, QJsonObject& result)
{
    QFile file(path);
    if (QFileInfo(path).isSymLink())
        return "Refusing a linked page-themes.json";
    if (!file.exists())
        return {};
    if (!file.open(QIODevice::ReadOnly) || file.size() > 256 * 1024)
        return "Cannot read page-themes.json or file exceeds 256 KiB";
    auto document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject())
        return "Invalid page-themes.json";
    auto names = presets(false);
    result = document.object();
    for (auto it = result.constBegin(); it != result.constEnd(); ++it) {
        auto preset = it.value().toString();
        bool site_import = it.key() != "*" && preset == "stylus";
        if (it.key().isEmpty() || (!site_import && !names.contains(preset)))
            return "Invalid entry in page-themes.json";
    }
    return {};
}

QString load(QString const& config)
{
    QJsonObject next;
    auto error = read(path_for(config), next);
    if (!error.isEmpty())
        return error;
    KeyboardStylus imported;
    for (auto const& value : next) {
        if (value.toString() == "stylus") {
            error = imported.load(config);
            break;
        }
    }
    settings = next;
    stylus = std::move(imported);
    return error;
}

QString save(QString const& config, QString const& preset, QUrl const& site)
{
    auto key = site.isEmpty() ? QString("*") : host(site);
    if (key.isEmpty() || (!site.isEmpty() && key == "*"))
        return "Site themes need an HTTP or HTTPS page";
    if (!presets(!site.isEmpty()).contains(preset))
        return "Unknown page theme";
    KeyboardStylus imported;
    if (preset == "stylus") {
        if (auto error = imported.load(config); !error.isEmpty())
            return error;
        if (imported.css(site).isEmpty())
            return "No matching CSS in stylus.json. Use a compatibility export.";
    }
    auto path = path_for(config);
    QLockFile lock(path + ".lock");
    if (!lock.tryLock(0))
        return "Page themes are busy";
    QJsonObject next;
    if (auto error = read(path, next); !error.isEmpty())
        return error;
    if (preset == "inherit")
        next.remove(key);
    else
        next.insert(key, preset);
    QSaveFile file(path);
    auto data = QJsonDocument(next).toJson();
    if (data.size() > 256 * 1024 || !file.open(QIODevice::WriteOnly)
        || !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
        || file.write(data) != data.size() || !file.commit())
        return "Cannot save page-themes.json";
    settings = next;
    if (preset == "stylus")
        stylus = std::move(imported);
    return {};
}

bool automatic(QUrl const& url)
{
    auto key = host(url);
    return !key.isEmpty() && settings.value(key).toString(settings.value("*").toString()) == "auto";
}

QString css(QUrl const& url, bool dark_canvas, bool allow_imports)
{
    auto key = host(url);
    if (key.isEmpty())
        return {};
    auto name = settings.value(key).toString(settings.value("*").toString());
    if (name == "stylus")
        return allow_imports ? stylus.css(url) : QString {};
    if (name == "auto") {
        if (!dark_canvas)
            return {};
        // Lift only the canvas. Preserve authored text, controls and branded surfaces.
        return QString("@media screen and (forced-colors: none) { html, body { background-color: #14181c !important; } }");
    }
    for (auto const& p : palettes) {
        if (name != p.name)
            continue;
        // Preserve layered controls and state colors. Painting each nested label, input,
        // diff line and link independently can obscure the site's own contrast pairs.
        QString rules = R"CSS(
@media screen and (forced-colors: none) {
    ::selection { background-color: %5 !important; color: %1 !important; }
)CSS";
        if (key == "github.com") {
            // Follow Primer's own dark surfaces. Leave light islands and semantic colors alone.
            rules += R"CSS(
    [data-color-mode="dark"] {
        --bgColor-default: %1 !important; --bgColor-muted: %2 !important;
        --bgColor-inset: %1 !important; --bgColor-overlay: %2 !important;
        --fgColor-default: %3 !important; --fgColor-muted: %4 !important;
        --fgColor-accent: %5 !important; --borderColor-default: %6 !important;
        --borderColor-muted: %6 !important;
    }
    @media (prefers-color-scheme: dark) {
        [data-color-mode="auto"] {
            --bgColor-default: %1 !important; --bgColor-muted: %2 !important;
            --bgColor-inset: %1 !important; --bgColor-overlay: %2 !important;
            --fgColor-default: %3 !important; --fgColor-muted: %4 !important;
            --fgColor-accent: %5 !important; --borderColor-default: %6 !important;
            --borderColor-muted: %6 !important;
        }
    }
)CSS";
        } else if (key == "www.google.com" || key == "google.com") {
            // Google's search box is a composite control. Tint its canvas only in dark mode.
            rules += R"CSS(
    @media (prefers-color-scheme: dark) {
        html, body { background-color: %1 !important; }
    }
)CSS";
        } else {
            rules += R"CSS(
    :root { color-scheme: dark !important; }
    html, body { background-color: %1 !important; color: %3 !important; }
    :where(body > main, body > article, main > article):not([role], [style]) {
        background-color: %1 !important; color: %3 !important;
    }
    :where(article, main) :is(p, h1, h2, h3, h4, h5, h6, li, blockquote):not([class], [style], [role]) {
        color: inherit !important;
    }
    :where(article, main) a:any-link:not([class], [style], [role]) { color: %5 !important; }
    :where(article, main) a:visited:not([class], [style], [role]) { color: %7 !important; }
    pre:not([class], [style]) { background-color: %2 !important; color: %3 !important; border-color: %6 !important; }
    article :is(time, figcaption):not([class], [style]) { color: %4 !important; }
)CSS";
        }
        rules.replace("%1", p.background).replace("%2", p.panel).replace("%3", p.foreground)
            .replace("%4", p.muted).replace("%5", p.accent).replace("%6", p.edge).replace("%7", p.visited);
        return rules + "}";
    }
    return {};
}

}
