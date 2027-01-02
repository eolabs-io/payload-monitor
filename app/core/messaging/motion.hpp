#ifndef MOTION_HPP
#define MOTION_HPP

#include <optional>
#include <string_view>

#include "core/sampling/sample.hpp"

/* Movements go to the server many times a second, apart from the usual readings, but only
 * while someone watches. docs/api.md describes them. */

/* The readings there are in `sample`, as JSON. Nothing if there are none. */
std::optional<Text<256>> motion_message(const char *device, const Sample &sample);

/* Whether the server's reply, to either kind of message, asks for movements. */
bool is_watched(std::string_view reply);

#endif
