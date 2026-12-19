/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <QStringList>
#include <QUrl>

namespace Ladybird::KeyboardPageStyle {

QStringList presets(bool site);
QString load(QString const& config);
QString save(QString const& config, QString const& preset, QUrl const& site = {});
bool automatic(QUrl const&);
QString css(QUrl const&, bool dark_canvas = false, bool allow_imports = true);

}
