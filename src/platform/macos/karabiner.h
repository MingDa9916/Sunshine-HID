#pragma once
#include "protocol.h"
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <fcntl.h>
#include <mutex>
#include <cstring>

namespace sunshine_hid {
inline int usage(int vk, bool extended) {
    if (vk >= 'A' && vk <= 'Z') return 4 + vk - 'A';
    if (vk >= '1' && vk <= '9') return 30 + vk - '1';
    if (vk >= 0x70 && vk <= 0x7b) return 58 + vk - 0x70;
    if (vk >= 0x7c && vk <= 0x87) return 104 + vk - 0x7c;
    if (vk >= 0x61 && vk <= 0x69) return 89 + vk - 0x61;
    switch (vk) {
        case 0x0d: return extended ? 88 : 40;
        case 0x11: return extended ? 228 : 224;
        case 0x12: return extended ? 230 : 226;
    }
    // Win32 virtual keys to USB keyboard page 0x07.
    static constexpr int mapping[][2] = {
        {0x08,42},{0x09,43},{0x0c,83},{0x10,225},{0x13,72},{0x14,57},{0x1b,41},
        {0x20,44},{0x21,75},{0x22,78},{0x23,77},{0x24,74},{0x25,80},{0x26,82},
        {0x27,79},{0x28,81},{0x2c,70},{0x2d,73},{0x2e,76},{'0',39},
        {0x5b,227},{0x5c,231},{0x5d,101},{0x60,98},{0x6a,85},{0x6b,87},
        {0x6d,86},{0x6e,99},{0x6f,84},{0x90,83},{0x91,71},
        {0xa0,225},{0xa1,229},{0xa2,224},{0xa3,228},{0xa4,226},{0xa5,230},
        {0xba,51},{0xbb,46},{0xbc,54},{0xbd,45},{0xbe,55},{0xbf,56},{0xc0,53},
        {0xdb,47},{0xdc,49},{0xdd,48},{0xde,52},{0xe2,100}
    };
    for (auto& pair : mapping) if (pair[0] == vk) return pair[1];
    return 0;
}

class Connection {
    std::mutex lock;
    int fd = -1;
    void disconnect() {
        if (fd >= 0) close(fd);
        fd = -1;
    }
    bool transmit(Event event) {
        uint8_t response = 0;
        if (send(fd, &event, sizeof(event), 0) != sizeof(event) || recv(fd, &response, 1, 0) != 1) {
            disconnect();
            return false;
        }
        return response == 1;
    }
public:
    bool start() {
        std::lock_guard guard(lock);
        disconnect();
        fd = socket(AF_UNIX, SOCK_STREAM, 0);
        if (fd < 0) return false;
        sockaddr_un addr{};
        addr.sun_family = AF_UNIX;
        strlcpy(addr.sun_path, socketPath, sizeof(addr.sun_path));
        int yes = 1;
        timeval timeout{0, 250000};
        setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &yes, sizeof(yes));
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
        fcntl(fd, F_SETFD, FD_CLOEXEC);
        if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) ||
            !transmit({Kind::probe,0,0})) {
            disconnect();
            return false;
        }
        return true;
    }
    bool submit(Kind kind, int a, int b) {
        std::lock_guard guard(lock);
        return fd >= 0 && transmit({kind,a,b});
    }
    void stop() {
        std::lock_guard guard(lock);
        disconnect();
    }
};
inline Connection bridge;
}
