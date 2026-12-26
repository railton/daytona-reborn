#pragma once

struct ImDrawList;
struct ImVec2;

namespace app {

// The Daytona Reborn logo (assets/logo.png, built into the program), for the
// home screen and the Daytona Builder.
float logo_aspect(); // its width over its height

// Draws it `height` pixels tall, its top left corner at `at`. Inside an ImGui
// frame; false when the picture could not be read (the caller draws text).
bool draw_logo(ImDrawList *draw, const ImVec2 &at, float height, float opacity = 1.f);

} // namespace app
