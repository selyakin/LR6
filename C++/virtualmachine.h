#pragma once
#include "tablepage.h"

inline Table virtualMachines()
{
    return {"virtual_machines", "Виртуальные машины", {
        {"hostname", "Имя ВМ"},
        {"ip_address", "IP-адрес"},
        {"server_id", "Сервер", Kind::Reference, "SELECT id, hostname FROM servers ORDER BY hostname"},
        {"os_id", "Гостевая ОС", Kind::Reference,
         "SELECT id, name || ' ' || version FROM operating_systems ORDER BY name, version"},
        {"vcpu", "vCPU", Kind::Number},
        {"ram_gb", "ОЗУ, ГБ", Kind::Number},
        {"disk_gb", "Диск, ГБ", Kind::Number},
        {"status", "Состояние", Kind::Status, {}, {"stopped", "running"}}
    }};
}
