#pragma once
#include "tablepage.h"

inline Table dataCenters()
{
    return {"data_centers", "ЦОД", {
        {"name", "Название"},
        {"city", "Город"}
    }};
}
