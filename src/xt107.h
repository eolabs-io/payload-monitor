#ifndef XT107_H
#define XT107_H

#include <optional>

#include "vector3.h"

/* XT-107 magnetic field: the MMC5983MA on SparkFun SEN-19895. */
class Xt107
{
public:
    /* In nT, up to +/-800000, or nothing if it does not answer or never finishes. */
    std::optional<Vector3> read();
};

#endif
