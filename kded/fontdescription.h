// SPDX-FileCopyrightText: 2026 Alexander Berg <wehrwolfmann@gmail.com>
// SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL

#pragma once

class QFont;
class QString;

// The font as a Pango font description string, e.g. "Noto Sans Bold 10".
// Pango writes the string itself, so it can always read it back, including
// families that end in a style word: "Roboto Condensed, 12".
QString pangoFontName(const QFont &font);
