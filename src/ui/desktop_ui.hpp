#pragma once

#include "app/app_state.hpp"
#include "ui/commands.hpp"

namespace sjt::ui {

// Draws the full desktop window contents and returns requested actions.
UiCommands draw_desktop(AppState& st);

} // namespace sjt::ui
