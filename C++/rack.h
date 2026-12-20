#pragma once
#include "tablepage.h"

inline Table racks()
{
    return {"racks", "Стойки", {
        {"data_center_id", "ЦОД", Kind::Reference, "SELECT id, name FROM data_centers ORDER BY name"},
        {"code", "Код стойки"}
    }};
}
