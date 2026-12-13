/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <QJsonArray>
#include <QUrl>

namespace Ladybird {

// A snapshot of compiled sections from a Stylus compatibility export.
// No sourceCode, extension preferences or update URLs are evaluated.
class KeyboardStylus {
public:
    QString load(QString const& config);
    QString css(QUrl const&) const;

private:
    QList<QJsonArray> m_styles;
};

}
