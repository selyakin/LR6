-- 1. Где находится каждая ВМ и какая ОС на ней установлена?
SELECT vm.hostname AS vm_name, host(vm.ip_address) AS ip,
       os.name || ' ' || os.version AS guest_os,
       s.hostname AS server_name, r.code AS rack, dc.name AS data_center
FROM virtual_machines AS vm
INNER JOIN servers AS s ON s.id = vm.server_id
INNER JOIN racks AS r ON r.id = s.rack_id
INNER JOIN data_centers AS dc ON dc.id = r.data_center_id
INNER JOIN operating_systems AS os ON os.id = vm.os_id
ORDER BY vm.hostname;

-- 2. Какие ВМ выключены и в каком состоянии их физические серверы?
SELECT vm.hostname AS vm_name, s.hostname AS server_name, s.status AS server_status
FROM virtual_machines AS vm
JOIN servers AS s ON s.id = vm.server_id
WHERE vm.status = 'stopped'
ORDER BY vm.hostname;

-- 3. Какое оборудование недоступно и куда идти для его обслуживания?
SELECT s.inventory_no, s.hostname, s.model, s.status, dc.city, dc.name AS data_center, r.code AS rack
FROM servers AS s
JOIN racks AS r ON r.id = s.rack_id
JOIN data_centers AS dc ON dc.id = r.data_center_id
WHERE s.status IN ('offline', 'maintenance')
ORDER BY s.hostname;

-- 4. Сколько серверов и физических ядер в каждой стойке, включая пустые?
SELECT dc.name AS data_center, r.code AS rack,
       COUNT(s.id) AS server_count, COALESCE(SUM(s.cpu_cores), 0) AS total_cores
FROM racks AS r
JOIN data_centers AS dc ON dc.id = r.data_center_id
LEFT JOIN servers AS s ON s.rack_id = r.id
GROUP BY dc.id, dc.name, r.id, r.code
ORDER BY dc.id, r.code;

-- 5. Какие гостевые ОС наиболее распространены? Включаем и неиспользуемые ОС.
SELECT os.name, os.version, COUNT(vm.id) AS vm_count
FROM operating_systems AS os
LEFT JOIN virtual_machines AS vm ON vm.os_id = os.id
GROUP BY os.id, os.name, os.version
ORDER BY vm_count DESC, os.name, os.version;

-- 6. Какие работающие серверы пока не имеют ни одной ВМ?
SELECT s.hostname, s.cpu_cores, s.ram_gb, s.disk_gb
FROM servers AS s
WHERE s.status = 'online'
  AND NOT EXISTS (
      SELECT 1 FROM virtual_machines AS vm WHERE vm.server_id = s.id
  )
ORDER BY s.hostname;

-- 7. На каких серверах запущено хотя бы две ВМ?
SELECT s.hostname, COUNT(vm.id) AS running_vms
FROM servers AS s
JOIN virtual_machines AS vm ON vm.server_id = s.id
WHERE vm.status = 'running'
GROUP BY s.id, s.hostname
HAVING COUNT(vm.id) >= 2
ORDER BY running_vms DESC, s.hostname;

-- 8. Каким трём ВМ выделено больше всего места на диске?
SELECT vm.hostname AS vm_name, vm.disk_gb, s.hostname AS server_name
FROM virtual_machines AS vm
JOIN servers AS s ON s.id = vm.server_id
ORDER BY vm.disk_gb DESC, vm.hostname
LIMIT 3;

-- 9. Какая доля ОЗУ каждого сервера выделена ВМ? Это резерв, не показания мониторинга.
SELECT s.hostname, s.ram_gb AS total_gb,
       COALESCE(SUM(vm.ram_gb), 0) AS reserved_gb,
       s.ram_gb - COALESCE(SUM(vm.ram_gb), 0) AS free_gb,
       ROUND(100.0 * COALESCE(SUM(vm.ram_gb), 0) / s.ram_gb, 1) AS reserved_pct
FROM servers AS s
LEFT JOIN virtual_machines AS vm ON vm.server_id = s.id
GROUP BY s.id, s.hostname, s.ram_gb
ORDER BY reserved_pct DESC, s.hostname;

-- 10. Куда поместится новая ВМ с 4 vCPU, 16 ГБ ОЗУ и 200 ГБ диска?
-- Условие модели: 1 vCPU на 1 ядро. Считаем резерв всех ВМ, даже выключенных.
WITH capacity AS (
    SELECT s.hostname,
           s.cpu_cores - COALESCE(SUM(vm.vcpu), 0) AS free_cores,
           s.ram_gb - COALESCE(SUM(vm.ram_gb), 0) AS free_ram_gb,
           s.disk_gb - COALESCE(SUM(vm.disk_gb), 0) AS free_disk_gb
    FROM servers AS s
    LEFT JOIN virtual_machines AS vm ON vm.server_id = s.id
    WHERE s.status = 'online'
    GROUP BY s.id, s.hostname, s.cpu_cores, s.ram_gb, s.disk_gb
)
SELECT hostname, free_cores, free_ram_gb, free_disk_gb
FROM capacity
WHERE free_cores >= 4 AND free_ram_gb >= 16 AND free_disk_gb >= 200
ORDER BY free_ram_gb DESC, hostname;
