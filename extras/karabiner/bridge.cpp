#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <pqrs/karabiner/driverkit/virtual_hid_device_driver.hpp>
#include <pqrs/karabiner/driverkit/virtual_hid_device_service.hpp>
#include <pqrs/osx/autorelease_pool.hpp>
#include "protocol.h"

using namespace sunshine_hid;
namespace service = pqrs::karabiner::driverkit::virtual_hid_device_service;
namespace hid = pqrs::karabiner::driverkit::virtual_hid_device_driver::hid_report;

bool authorized(int fd, SecRequirementRef requirement) {
    audit_token_t token{};
    socklen_t size = sizeof(token);
    if (getsockopt(fd, SOL_LOCAL, LOCAL_PEERTOKEN, &token, &size) || size != sizeof(token)) return false;
    auto data = CFDataCreate(nullptr, reinterpret_cast<const UInt8*>(&token), size);
    const void* keys[] = {kSecGuestAttributeAudit};
    const void* values[] = {data};
    auto attrs = CFDictionaryCreate(nullptr, keys, values, 1, nullptr, nullptr);
    SecCodeRef guest = nullptr;
    bool valid = SecCodeCopyGuestWithAttributes(nullptr, attrs, kSecCSDefaultFlags, &guest) == errSecSuccess &&
                 SecCodeCheckValidity(guest, kSecCSDefaultFlags, requirement) == errSecSuccess;
    if (guest) CFRelease(guest);
    CFRelease(attrs);
    CFRelease(data);
    return valid;
}

// Keep the raw key state intact when adapting the Capso capture chord.
static hid::keyboard_input mappedReport(hid::keyboard_input report) {
    constexpr uint16_t keyA = 4;
    const auto mods = report.modifiers.get_raw_value();
    const auto combined = (mods | (mods >> 4)) & 0x0f;
    constexpr int captureModifiers = static_cast<int>(hid::modifier::left_command) |
                                     static_cast<int>(hid::modifier::left_option) |
                                     static_cast<int>(hid::modifier::left_shift);
    if (combined == captureModifiers && report.keys.count() == 1 && report.keys.exists(keyA)) {
        report.modifiers.erase(hid::modifier::left_option);
        report.modifiers.erase(hid::modifier::right_option);
        report.modifiers.insert(hid::modifier::left_control);
    }
    return report;
}

// Sunshine sends absolute coordinates to CoreGraphics. Route the standard
// buttons and drag motions there too so that it emits mouseDragged events.
struct MouseRouting {
    unsigned held = 0;
    bool useCoreGraphics(Event event) {
        if (event.kind == Kind::button && event.a >= 1 && event.a <= 3) {
            const unsigned mask = 1u << (event.a - 1);
            if (event.b) held |= mask;
            else held &= ~mask;
            return true;
        }
        return event.kind == Kind::motion && held != 0;
    }
};

struct Devices {
    MouseRouting routing;
    service::client client;
    std::atomic<bool> keyboardReady{false}, mouseReady{false};
    hid::keyboard_input keyboard;
    hid::buttons buttons;
    int horizontal = 0, vertical = 0;
    void reset() {
        keyboard = {};
        buttons.clear();
        routing = {};
        horizontal = vertical = 0;
        if (keyboardReady) client.async_post_report(keyboard);
        if (mouseReady) client.async_post_report(hid::pointing_input{});
    }
    static uint8_t take(int& value) {
        int amount = std::clamp(value, -127, 127);
        value -= amount;
        return static_cast<uint8_t>(amount);
    }
    bool handle(Event event) {
        if (event.kind == Kind::reset) {reset(); return true;}
        if (event.kind == Kind::probe) return keyboardReady && mouseReady;
        if (event.kind == Kind::key) {
            if (!keyboardReady || event.a < 4 || event.a > 231) return false;
            if (event.a >= 224) {
                auto mod = static_cast<hid::modifier>(1u << (event.a - 224));
                if (event.b) keyboard.modifiers.insert(mod);
                else keyboard.modifiers.erase(mod);
            } else if (event.b) keyboard.keys.insert(event.a);
            else keyboard.keys.erase(event.a);
            client.async_post_report(mappedReport(keyboard));
            return true;
        }
        if (routing.useCoreGraphics(event)) return false;
        if (!mouseReady || event.a < -32768 || event.a > 32767 || event.b < -32768 || event.b > 32767) return false;
        int x=0, y=0, h=0, v=0;
        switch (event.kind) {
            case Kind::motion:
                x = event.a; y = event.b;
                break;
            case Kind::button:
                if (event.a < 1 || event.a > 5) return false;
                if (event.b) buttons.insert(event.a);
                else buttons.erase(event.a);
                break;
            case Kind::scroll:
                horizontal += event.a;
                vertical += event.b;
                h = horizontal / 120; v = vertical / 120;
                horizontal %= 120; vertical %= 120;
                break;
            default: return false;
        }
        do {
            hid::pointing_input report;
            report.buttons = buttons;
            report.x = take(x);
            report.y = take(y);
            report.vertical_wheel = take(v);
            report.horizontal_wheel = take(h);
            client.async_post_report(report);
        } while (x || y || h || v);
        return true;
    }
};

int main(int argc, char** argv) {
    if (argc != 3 || geteuid() != 0) return 1;
    auto rule = CFStringCreateWithCString(nullptr, argv[2], kCFStringEncodingUTF8);
    SecRequirementRef requirement = nullptr;
    if (SecRequirementCreateWithString(rule, kSecCSDefaultFlags, &requirement)) return 2;
    CFRelease(rule);
    signal(SIGPIPE, SIG_IGN);
    int server = socket(AF_UNIX, SOCK_STREAM, 0);
    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    strlcpy(addr.sun_path, socketPath, sizeof(addr.sun_path));
    unlink(socketPath);
    umask(0077);
    if (bind(server, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) ||
        chown(socketPath, std::stoul(argv[1]), 0) || listen(server, 2)) return 3;
    pqrs::dispatcher::extra::initialize_shared_dispatcher(pqrs::osx::autorelease_pool::execute_with_autorelease_pool);
    Devices devices;
    auto callbacks = devices.client.connect({
        .warning_reported = [](auto&& message){std::cerr << message << std::endl;},
        .connected = [&] {
            service::virtual_hid_keyboard_parameters params;
            params.set_country_code(pqrs::hid::country_code::us);
            devices.client.async_virtual_hid_keyboard_initialize(params);
            devices.client.async_virtual_hid_pointing_initialize();
        },
        .closed = [&] {devices.keyboardReady = devices.mouseReady = false;},
        .virtual_hid_keyboard_ready = [&](bool ready){devices.keyboardReady = ready;},
        .virtual_hid_pointing_ready = [&](bool ready){devices.mouseReady = ready;}
    });
    devices.client.async_start();
    for (;;) {
        int fd = accept(server, nullptr, nullptr);
        if (fd < 0) {if (errno == EINTR) continue; return 4;}
        if (authorized(fd, requirement)) {
            Event event{};
            while (recv(fd, &event, sizeof(event), MSG_WAITALL) == sizeof(event)) {
                uint8_t result = devices.handle(event);
                if (send(fd, &result, 1, 0) != 1) break;
            }
            devices.reset();
        }
        close(fd);
    }
}
