package main

import (
	"context"
	"database/sql"
	"errors"
	"net"
	"strconv"
	"strings"
	"time"

	"github.com/lib/pq"
)

type loginForm struct{ Host, User, Database, Port string }

func connect(ctx context.Context, form loginForm, password string) (*sql.DB, error) {
	port, err := strconv.ParseUint(form.Port, 10, 16)
	if err != nil || port == 0 {
		return nil, inputError("Укажите порт от 1 до 65535.")
	}
	if form.Database == "" || form.User == "" || password == "" || strings.ContainsRune(form.Database+form.User+password, 0) {
		return nil, inputError("Укажите базу, пользователя и пароль.")
	}
	if form.Host == "" || strings.ContainsRune(form.Host, 0) {
		return nil, inputError("Укажите адрес сервера PostgreSQL.")
	}
	mode := pq.SSLModeVerifyFull
	if ip := net.ParseIP(form.Host); ip.IsLoopback() || form.Host == "localhost" {
		mode = pq.SSLModeDisable
	}
	connector, err := pq.NewConnectorConfig(pq.Config{
		Host: form.Host, Port: uint16(port), Database: form.Database, User: form.User, Password: password,
		ApplicationName: "DataCenterGoQt", SSLMode: mode, ConnectTimeout: 5 * time.Second,
		ClientEncoding: "UTF8", Datestyle: "ISO, MDY", Runtime: map[string]string{"search_path": "public", "statement_timeout": "10000"},
	})
	if err != nil {
		return nil, err
	}
	db := sql.OpenDB(connector)
	db.SetMaxOpenConns(4)
	db.SetMaxIdleConns(2)
	if err = db.PingContext(ctx); err == nil {
		for _, t := range tables {
			columns := []string{"id"}
			for _, f := range t.Fields {
				columns = append(columns, f.Key)
			}
			_, err = db.ExecContext(ctx, "SELECT "+strings.Join(columns, ",")+" FROM public."+t.Key+" LIMIT 0")
			if err != nil {
				break
			}
		}
	}
	if err != nil {
		db.Close()
		return nil, err
	}
	return db, nil
}

// Читаем столбцы произвольного отчёта, включая COUNT, SUM и NUMERIC.
func readRows(ctx context.Context, db *sql.DB, query string) ([]string, [][]string, error) {
	rows, err := db.QueryContext(ctx, query)
	if err != nil {
		return nil, nil, err
	}
	defer rows.Close()
	cols, err := rows.Columns()
	if err != nil {
		return nil, nil, err
	}
	var result [][]string
	values := make([]sql.NullString, len(cols))
	dest := make([]any, len(cols))
	for i := range values {
		dest[i] = &values[i]
	}
	for rows.Next() {
		if err := rows.Scan(dest...); err != nil {
			return nil, nil, err
		}
		row := make([]string, len(cols))
		for i, v := range values {
			if v.Valid {
				row[i] = v.String
			} else {
				row[i] = "NULL"
			}
		}
		result = append(result, row)
	}
	return cols, result, rows.Err()
}

func message(err error) string {
	if err == nil {
		return ""
	}
	var bad inputError
	if errors.As(err, &bad) {
		return bad.Error()
	}
	var pg *pq.Error
	if errors.As(err, &pg) {
		switch pg.SQLState() {
		case "28P01", "28000":
			return "Проверьте имя пользователя PostgreSQL и его пароль."
		case "3D000":
			return "База данных с таким именем не найдена."
		case "42P01", "42703":
			return "Проверьте базу и структуру пяти таблиц в схеме public."
		case "42501":
			return "У пользователя PostgreSQL недостаточно прав для этой операции."
		case "23505":
			switch pg.Constraint {
			case "virtual_machines_ip_address_key":
				return "Этот IP-адрес уже занят другой ВМ."
			case "virtual_machines_hostname_key", "servers_hostname_key":
				return "Это имя уже используется в таблице."
			case "servers_inventory_no_key":
				return "Такой инвентарный номер уже есть."
			case "racks_data_center_id_code_key":
				return "В этом ЦОД уже есть стойка с таким кодом."
			case "operating_systems_name_version_key":
				return "Эта версия ОС уже есть в справочнике."
			}
			return "Запись с такими данными уже существует."
		case "23503":
			return "Проверьте связи. Для удаления сначала перенесите связанные записи. При добавлении обновите справочники."
		case "23514", "23502", "22001", "22P02":
			return "Проверьте формат и длину значений в форме."
		case "57014":
			return "Время выполнения запроса истекло. Повторите попытку."
		}
		return "PostgreSQL отклонил запрос. Код ошибки " + pg.SQLState() + "."
	}
	var network net.Error
	if errors.As(err, &network) || errors.Is(err, context.DeadlineExceeded) {
		return "Нет ответа от PostgreSQL. Проверьте его состояние и порт в Ubuntu."
	}
	return "Не удалось выполнить операцию. Проверьте подключение и обновите страницу."
}
