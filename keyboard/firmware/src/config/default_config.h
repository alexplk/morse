// What config.md holds on a new disk.
#pragma once

namespace config {

static const char FILE_NAME[] = "config.md";

static const char DEFAULT_TEXT[] =
    "/t\n"
    "trainer\n"
    "param1: string value\n"
    "param2: 42\n"
    "\n"
    "/i\n"
    "keyboard\n"
    "layout: layout-1\n"
    "\n"
    "/c\n"
    "config\n"
    "layout: layout-1\n";

}  // namespace config
