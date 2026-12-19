/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <UI/Qt/KeyboardStylus.h>

namespace Ladybird {

QString KeyboardStylus::load(QString const& config)
{
    auto path = QFileInfo(config).absoluteDir().filePath("stylus.json");
    QFileInfo info(path);
    QFile file(path);
    constexpr qint64 max_size = 8 * 1024 * 1024;
    if (info.isSymLink() || !info.isFile() || !file.open(QIODevice::ReadOnly) || file.size() > max_size)
        return "Expected a regular stylus.json compatibility export up to 8 MiB";
    auto data = file.read(max_size + 1);
    auto document = QJsonDocument::fromJson(data);
    if (data.size() > max_size || file.error() != QFile::NoError || !document.isArray())
        return "Invalid Stylus export";
    QList<QJsonArray> styles;
    for (auto const& item : document.array()) {
        auto style = item.toObject();
        // Skip settings, disabled styles and overrides whose semantics we cannot honor.
        auto has_override = [&](QString const& key) {
            return style.contains(key) && (!style.value(key).isArray() || !style.value(key).toArray().isEmpty());
        };
        if (!style.value("enabled").toBool() || has_override("exclusions") || has_override("inclusions") || !style.value("preferScheme").toString().isEmpty())
            continue;
        auto sections = style.value("sections").toArray();
        if (!sections.isEmpty())
            styles.append(sections);
    }
    m_styles = std::move(styles);
    return {};
}

QString KeyboardStylus::css(QUrl const& url) const
{
    if ((url.scheme() != "https" && url.scheme() != "http") || url.host().isEmpty())
        return {};
    auto host = url.host(QUrl::FullyEncoded);
    auto address = url.toString(QUrl::FullyEncoded | QUrl::RemoveUserInfo);
    auto without_fragment = url.toString(QUrl::FullyEncoded | QUrl::RemoveUserInfo | QUrl::RemoveFragment);
    QString result;
    for (auto const& sections : m_styles) {
        bool targeted = false;
        QString rules;
        for (auto const& entry : sections) {
            auto section = entry.toObject();
            auto invalid = [&](QString const& key) { return section.contains(key) && !section.value(key).isArray(); };
            if (invalid("domains") || invalid("urls") || invalid("urlPrefixes") || invalid("regexps"))
                continue;
            auto domains = section.value("domains").toArray();
            auto urls = section.value("urls").toArray();
            auto prefixes = section.value("urlPrefixes").toArray();
            bool matches = urls.contains(address) || urls.contains(without_fragment);
            for (auto const& value : domains) {
                auto domain = value.toString().toLower();
                if (!domain.isEmpty() && (host == domain || host.endsWith("." + domain)))
                    matches = true;
            }
            for (auto const& value : prefixes) {
                auto prefix = value.toString();
                if (!prefix.isEmpty() && address.startsWith(prefix))
                    matches = true;
            }
            // Include shared variables in order, but never promote a regex or a
            // standalone global style to an unconditional site-wide override.
            if (!matches && (!domains.isEmpty() || !urls.isEmpty() || !prefixes.isEmpty() || !section.value("regexps").toArray().isEmpty()))
                continue;
            auto code = section.value("code").toString();
            if (code.trimmed().isEmpty())
                continue;
            targeted |= matches;
            rules += code + '\n';
        }
        if (targeted)
            result += rules;
    }
    return result;
}

}
