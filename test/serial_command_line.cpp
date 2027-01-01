#include "diagnostics/command_line.h"

#include <cassert>
#include <cstring>

void checkCommandLine() {
    using serialMonitor::CommandLine;
    CommandLine input;
    for (const char* p = "servo leg confirm"; *p; ++p) {
        assert(input.push(*p) == CommandLine::Event::Pending);
    }
    assert(input.push('\r') == CommandLine::Event::Ready);
    assert(strcmp(input.text(), "servo leg confirm") == 0);
    assert(input.push('\n') == CommandLine::Event::Pending);
    for (unsigned i = 0; i < 64; ++i) input.push('x');
    assert(input.push('\n') == CommandLine::Event::Rejected);
    input.push('s');
    input.push('\0');
    assert(input.push('\n') == CommandLine::Event::Rejected);
    for (const char* p = "stop"; *p; ++p) input.push(*p);
    assert(input.push('\n') == CommandLine::Event::Ready);
    assert(strcmp(input.text(), "stop") == 0);
}

#ifndef ARDUINO
int main() { checkCommandLine(); }
#endif
