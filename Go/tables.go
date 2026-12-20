package main

import (
	"context"
	"database/sql"
	"errors"
	"fmt"
	"net/netip"

	"strconv"
	"strings"
	"unicode/utf8"
)

type option struct{ Value, Label string }
type field struct {
	Key, Label, Kind string
	Max              int
	Lookup           string
	Choices          []option
}
type table struct {
	Key, Title, Entity string
	Fields             []field
}

func text(key, label string, max int) field {
	return field{Key: key, Label: label, Kind: "text", Max: max}
}
func number(key, label string) field { return field{Key: key, Label: label, Kind: "number"} }
func link(key, label, query string) field {
	return field{Key: key, Label: label, Kind: "select", Lookup: query}
}

// Этот список задаёт вкладки, столбцы и поля форм.
var tables = []table{
	{"virtual_machines", "Виртуальные машины", "виртуальную машину", []field{
		text("hostname", "Имя ВМ", 63), text("ip_address", "IP-адрес", 45),
		link("server_id", "Сервер", "SELECT id, hostname FROM servers ORDER BY hostname"),
		link("os_id", "Гостевая ОС", "SELECT id, name || ' ' || version FROM operating_systems ORDER BY name, version"),
		number("vcpu", "vCPU"), number("ram_gb", "ОЗУ, ГБ"), number("disk_gb", "Диск, ГБ"),
		{Key: "status", Label: "Состояние", Kind: "select", Choices: []option{{"stopped", "Остановлена"}, {"running", "Запущена"}}},
	}},
	{"servers", "Серверы", "сервер", []field{
		link("rack_id", "ЦОД / стойка", `SELECT r.id, dc.name || ' / ' || r.code FROM racks r
                JOIN data_centers dc ON dc.id = r.data_center_id ORDER BY dc.name,r.code`),
		text("inventory_no", "Инв. номер", 30), text("hostname", "Сервер", 63), text("model", "Модель", 80),
		number("cpu_cores", "Ядра"), number("ram_gb", "ОЗУ, ГБ"), number("disk_gb", "Диск, ГБ"),
		{Key: "status", Label: "Состояние", Kind: "select", Choices: []option{
			{"online", "В сети"}, {"maintenance", "Обслуживание"}, {"offline", "Не в сети"},
		}},
	}},
	{"racks", "Стойки", "стойку", []field{
		link("data_center_id", "ЦОД", "SELECT id,name FROM data_centers ORDER BY name"), text("code", "Код стойки", 20),
	}},
	{"data_centers", "ЦОД", "ЦОД", []field{text("name", "Название", 80), text("city", "Город", 80)}},
	{"operating_systems", "Операционные системы", "операционную систему", []field{
		text("name", "Операционная система", 60), text("version", "Версия", 30),
	}},
}

func findTable(key string) (table, bool) {
	for _, t := range tables {
		if t.Key == key {
			return t, true
		}
	}
	return table{}, false
}

// Для Qt сохраняем и внешний ключ, и подпись из справочника.
type cell struct{ Key, Value, Label string }
type record struct {
	ID, Version string
	Cells       []cell
}
type grid struct {
	table
	Records []record
}

func loadTable(ctx context.Context, db *sql.DB, t table) (grid, error) {
	g := grid{table: t}
	g.Fields = append([]field(nil), t.Fields...)
	cols := []string{"id", "xmin::text"}
	labels := make([]map[string]string, len(g.Fields))
	for i, f := range g.Fields {
		col := f.Key
		if col == "ip_address" {
			col = "host(ip_address)"
		}
		cols = append(cols, col)
		if f.Lookup != "" {
			_, pairs, err := readRows(ctx, db, f.Lookup)
			if err != nil {
				return grid{}, err
			}
			for _, p := range pairs {
				g.Fields[i].Choices = append(g.Fields[i].Choices, option{p[0], p[1]})
			}
		}
		labels[i] = make(map[string]string)
		for _, c := range g.Fields[i].Choices {
			labels[i][c.Value] = c.Label
		}
	}
	query := "SELECT " + strings.Join(cols, ", ") + " FROM " + t.Key + " ORDER BY id"
	_, rows, err := readRows(ctx, db, query)
	if err != nil {
		return grid{}, err
	}
	for _, row := range rows {
		r := record{ID: row[0], Version: row[1]}
		for i, v := range row[2:] {
			label, ok := labels[i][v]
			if !ok {
				label = v
			}
			r.Cells = append(r.Cells, cell{g.Fields[i].Key, v, label})
		}
		g.Records = append(g.Records, r)
	}
	return g, nil
}

type inputError string

func (e inputError) Error() string { return string(e) }

func (f field) validate(s string) error {
	if s == "" || strings.ContainsRune(s, 0) {
		return inputError("Заполните поле «" + f.Label + "».")
	}
	if f.Max > 0 && utf8.RuneCountInString(s) > f.Max {
		return inputError("Слишком длинное значение в поле «" + f.Label + "».")
	}
	if f.Kind == "number" || f.Lookup != "" {
		if n, err := strconv.ParseInt(s, 10, 32); err != nil || n < 1 {
			return inputError("Поле «" + f.Label + "» требует целого числа от 1 до 2147483647.")
		}
	}
	if f.Key == "ip_address" {
		if a, err := netip.ParseAddr(s); err != nil || a.Zone() != "" {
			return inputError("Введите адрес IPv4 или IPv6 без маски сети.")
		}
	}
	if f.Key == "status" {
		for _, opt := range f.Choices {
			if opt.Value == s {
				return nil
			}
		}
		return inputError("Выберите состояние из списка.")
	}
	return nil
}

// Имена берём из tables. Значения передаём отдельными параметрами.
func change(ctx context.Context, db *sql.DB, action string, form map[string]string) (int, error) {
	t, ok := findTable(form["table"])
	if !ok {
		return 0, inputError("Неизвестная таблица.")
	}
	var cols, params, sets []string
	var args []any
	param := func(v any) string {
		args = append(args, v)
		return fmt.Sprintf("$%d", len(args))
	}
	if action == "add" || action == "edit" {
		for _, f := range t.Fields {
			value := strings.TrimSpace(form[f.Key])
			if err := f.validate(value); err != nil {
				return 0, err
			}
			p := param(value)
			cols = append(cols, f.Key)
			params = append(params, p)
			sets = append(sets, f.Key+" = "+p)
		}
	}
	var query string
	switch action {
	case "add":
		query = "INSERT INTO " + t.Key + " (" + strings.Join(cols, ", ") + ") VALUES (" + strings.Join(params, ", ") + ")"
	case "edit", "delete":
		id, err := strconv.ParseInt(form["id"], 10, 32)
		version := form["_revision"]
		if err != nil || id < 1 || version == "" {
			return 0, inputError("Выберите запись ещё раз.")
		}
		// xmin меняется после правки той же строки в pgAdmin или в другом окне.
		where := " WHERE id = " + param(id) + " AND xmin::text = " + param(version)
		if action == "edit" {
			query = "UPDATE " + t.Key + " SET " + strings.Join(sets, ", ") + where
		} else {
			query = "DELETE FROM " + t.Key + where
		}
	default:
		return 0, inputError("Неизвестная операция.")
	}
	var id int
	err := db.QueryRowContext(ctx, query+" RETURNING id", args...).Scan(&id)
	if errors.Is(err, sql.ErrNoRows) {
		return 0, inputError("Эту запись уже изменили или удалили. Обновите таблицу.")
	}
	return id, err
}
