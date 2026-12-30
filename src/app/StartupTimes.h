#pragma once
// SF_STARTUP_TIMES=1: the start-up steps on stderr, each one named and flushed when it is REACHED, with the time since main() began
// and how long the step before it took. A start that hangs then ends its log with the step it hangs in (a macOS UI test stood still for
// 258 s before the app's first log line, and nothing said where). No line at all: the system had not reached main() yet.

namespace sf::startup {

void begin();                   // main() is reached (--ui-serve: once per script)
void reached(const char* step); // `step` starts now; nothing is printed without the variable

} // namespace sf::startup
