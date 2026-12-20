#pragma once
#include "tablepage.h"

inline Table servers()
{
    return {"servers", "Серверы", {
        {"rack_id", "ЦОД / стойка", Kind::Reference,
         "SELECT r.id, dc.name || ' / ' || r.code FROM racks r "
         "JOIN data_centers dc ON dc.id = r.data_center_id ORDER BY dc.name, r.code"},
        {"inventory_no", "Инв. номер"},
        {"hostname", "Сервер"},
        {"model", "Модель"},
        {"cpu_cores", "Ядра", Kind::Number},
        {"ram_gb", "ОЗУ, ГБ", Kind::Number},
        {"disk_gb", "Диск, ГБ", Kind::Number},
        {"status", "Состояние", Kind::Status, {}, {"online", "maintenance", "offline"}}
    }};
}
