/*
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

#include <QColor>
#include <QFont>
#include <QMap>

class QLabel;
class QLineEdit;
class QListWidget;

namespace Ladybird::Theme {

struct KeyboardTheme {
    QString preset { "native" };
    QString omnibar { "docked" };
    QString floating_style { "matte" };
    QString family { "JetBrains Mono" };
    int tabs_size { 14 };
    int status_size { 18 };
    int completion_size { 18 };
    int hints_size { 18 };
    int tab_width { 180 };
    int rows { 6 };
    int padding { 6 };
    int radius { 7 };
    QMap<QString, QColor> colors;

    bool active() const;
    QColor color(QString const& key) const { return colors.value(key); }
};

KeyboardTheme const& keyboard_theme();
QString load_keyboard_theme(QString const& config_path, QString const& preset = {});
void style_keyboard_status(QLabel&);
void style_keyboard_palette(QLineEdit&, QListWidget&);
void notify_widgets_of_palette_change();

}
