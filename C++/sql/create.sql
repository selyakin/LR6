-- Запустить один раз в пустой базе dc_inventory.
BEGIN;
SET LOCAL search_path TO public;

-- Центры обработки данных
CREATE TABLE data_centers (
    id   integer GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    name varchar(80) NOT NULL UNIQUE CHECK (btrim(name) <> ''),
    city varchar(80) NOT NULL CHECK (btrim(city) <> '')
);

-- Номер стойки уникален в пределах ЦОД.
CREATE TABLE racks (
    id             integer GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    data_center_id integer NOT NULL REFERENCES data_centers(id) ON DELETE RESTRICT,
    code           varchar(20) NOT NULL CHECK (btrim(code) <> ''),
    UNIQUE (data_center_id, code)
);

-- Физические серверы и их ресурсы
CREATE TABLE servers (
    id           integer GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    rack_id      integer NOT NULL REFERENCES racks(id) ON DELETE RESTRICT,
    inventory_no varchar(30) NOT NULL UNIQUE CHECK (btrim(inventory_no) <> ''),
    hostname     varchar(63) NOT NULL UNIQUE CHECK (btrim(hostname) <> ''),
    model        varchar(80) NOT NULL CHECK (btrim(model) <> ''),
    cpu_cores    integer NOT NULL CHECK (cpu_cores > 0),
    ram_gb       integer NOT NULL CHECK (ram_gb > 0),
    disk_gb      integer NOT NULL CHECK (disk_gb > 0),
    status       varchar(16) NOT NULL DEFAULT 'online'
                 CHECK (status IN ('online', 'maintenance', 'offline'))
);

-- Гостевые ОС и их версии
CREATE TABLE operating_systems (
    id      integer GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    name    varchar(60) NOT NULL CHECK (btrim(name) <> ''),
    version varchar(30) NOT NULL CHECK (btrim(version) <> ''),
    UNIQUE (name, version)
);

-- Виртуальные машины и их размещение
CREATE TABLE virtual_machines (
    id         integer GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    server_id  integer NOT NULL REFERENCES servers(id) ON DELETE RESTRICT,
    os_id      integer NOT NULL REFERENCES operating_systems(id) ON DELETE RESTRICT,
    hostname   varchar(63) NOT NULL UNIQUE CHECK (btrim(hostname) <> ''),
    ip_address inet NOT NULL UNIQUE
               CHECK (masklen(ip_address) = CASE family(ip_address) WHEN 4 THEN 32 ELSE 128 END),
    vcpu       integer NOT NULL CHECK (vcpu > 0),
    ram_gb     integer NOT NULL CHECK (ram_gb > 0),
    disk_gb    integer NOT NULL CHECK (disk_gb > 0),
    status     varchar(16) NOT NULL DEFAULT 'stopped'
               CHECK (status IN ('running', 'stopped'))
);

-- Индексы для внешних ключей
CREATE INDEX servers_rack_idx ON servers (rack_id);
CREATE INDEX vm_server_idx ON virtual_machines (server_id);
CREATE INDEX vm_os_idx ON virtual_machines (os_id);

-- Тестовые данные
INSERT INTO data_centers (name, city) VALUES
    ('Север', 'Санкт-Петербург'),
    ('Восток', 'Казань');

INSERT INTO racks (data_center_id, code) VALUES
    (1, 'A-01'), (1, 'A-02'), (2, 'A-01'), (2, 'B-01');

INSERT INTO servers (rack_id, inventory_no, hostname, model, cpu_cores, ram_gb, disk_gb, status) VALUES
    (1, 'INV-001', 'srv-01', 'Dell PowerEdge R740',    16,  64, 1000, 'online'),
    (1, 'INV-002', 'srv-02', 'HPE ProLiant DL380',     24, 128, 2000, 'online'),
    (2, 'INV-003', 'srv-03', 'Lenovo ThinkSystem SR650', 16, 64, 1000, 'maintenance'),
    (2, 'INV-004', 'srv-04', 'Dell PowerEdge R640',     8,  32,  500, 'offline'),
    (3, 'INV-005', 'srv-05', 'HPE ProLiant DL360',     16,  64, 1000, 'online'),
    (3, 'INV-006', 'srv-06', 'Dell PowerEdge R750',    32, 256, 4000, 'online');

INSERT INTO operating_systems (name, version) VALUES
    ('Ubuntu Server', '24.04 LTS'),
    ('Debian', '12'),
    ('Windows Server', '2022'),
    ('Rocky Linux', '9');

INSERT INTO virtual_machines (server_id, os_id, hostname, ip_address, vcpu, ram_gb, disk_gb, status) VALUES
    (1, 1, 'web-01',     '10.10.1.11',  4,  8,  80, 'running'),
    (1, 2, 'db-01',      '10.10.1.12',  8, 32, 500, 'running'),
    (1, 1, 'test-01',    '10.10.1.13',  2,  8,  60, 'stopped'),
    (2, 3, 'files-01',   '10.10.1.21',  8, 32, 800, 'running'),
    (2, 2, 'monitor-01', '10.10.1.22',  4,  8, 120, 'running'),
    (2, 1, 'app-01',     '10.10.1.23',  4, 16, 150, 'running'),
    (3, 2, 'backup-01',  '10.10.1.31',  4, 16, 700, 'stopped'),
    (5, 1, 'web-02',     '10.20.1.51',  4,  8,  80, 'running'),
    (5, 2, 'db-02',      '10.20.1.52',  8, 32, 500, 'running'),
    (5, 3, 'test-02',    '10.20.1.53',  4, 16, 120, 'stopped');

COMMIT;

-- Проверка количества записей в таблицах
SELECT (SELECT count(*) FROM public.data_centers) AS data_centers,
       (SELECT count(*) FROM public.racks) AS racks,
       (SELECT count(*) FROM public.servers) AS servers,
       (SELECT count(*) FROM public.operating_systems) AS operating_systems,
       (SELECT count(*) FROM public.virtual_machines) AS virtual_machines;
