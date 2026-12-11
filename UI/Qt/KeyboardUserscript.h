/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <QObject>
#include <QUrl>
#include <functional>

namespace Ladybird {

bool valid_keyboard_userscript_name(QString const& name);

// Only a user-entered browser command can invoke this helper.
void run_keyboard_userscript(QString const& directory, QString const& name, QUrl const&, QObject& receiver, std::function<void(QString)> report);

}
