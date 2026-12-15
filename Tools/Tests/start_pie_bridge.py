# Launcher for pie_console_bridge (see that file). Importing keeps the module's globals alive.
import os
import sys
sys.path.insert(0, "C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests")
if "pie_console_bridge" not in sys.modules:
    import pie_console_bridge  # noqa: F401
