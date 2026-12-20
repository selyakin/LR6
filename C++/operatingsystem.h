#pragma once
#include "tablepage.h"

inline Table operatingSystems()
{
    return {"operating_systems", "Операционные системы", {
        {"name", "Операционная система"},
        {"version", "Версия"}
    }};
}
