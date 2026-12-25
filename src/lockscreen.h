// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class QWindow;

namespace wattling {

// Asks KWin to show the window above the lock screen as well. Call it right after show(), before the first frame.
bool showAboveLockScreen(QWindow *window);

}
