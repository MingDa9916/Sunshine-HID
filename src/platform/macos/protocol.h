#pragma once
#include <cstdint>
namespace sunshine_hid {
constexpr char socketPath[] = "/var/run/local.sunshine-hid.sock";
enum class Kind : int32_t { key, button, motion, scroll, reset, probe };
struct Event {
    Kind kind;
    int32_t a;
    int32_t b;
};
}
