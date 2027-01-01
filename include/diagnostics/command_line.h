#pragma once

#include <stddef.h>

namespace serialMonitor {

class CommandLine {
public:
    enum class Event { Pending, Ready, Rejected };

    Event push(char byte) {
        if (byte == '\r' || byte == '\n') {
            buffer[length] = '\0';
            const auto event = invalid ? Event::Rejected : length ? Event::Ready : Event::Pending;
            length = 0;
            invalid = false;
            return event;
        }
        if (byte < ' ' || byte > '~' || length == sizeof(buffer) - 1) invalid = true;
        if (!invalid) buffer[length++] = byte;
        return Event::Pending;
    }

    const char* text() const { return buffer; }

private:
    char buffer[64]{};
    size_t length = 0;
    bool invalid = false;
};

}  // namespace serialMonitor
