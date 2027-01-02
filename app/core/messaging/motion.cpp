#include "core/messaging/motion.hpp"

#include <memory>

#include "cJSON.h"

std::optional<Text<256>> motion_message(const char *device, const Sample &sample)
{
    Text<256> json;
    bool empty = true;

    json.append("{\"device\":\"%s\"", device);
    for (const Sample::Column &column : Sample::columns)
    {
        if (const auto value = column.value(sample))
        {
            json.append(",\"%s\":%s", column.name, format_decimal(*value, column.places, column.places).c_str());
            empty = false;
        }
    }
    json.append("}");
    return empty ? std::nullopt : std::optional(json);
}

bool is_watched(std::string_view reply)
{
    const std::unique_ptr<cJSON, decltype(&cJSON_Delete)> json(cJSON_ParseWithLength(reply.data(), reply.size()),
                                                               cJSON_Delete);

    return cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(json.get(), "watched"));
}
