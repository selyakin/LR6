package main

import (
	"context"
	"database/sql"
	"runtime"
	"strconv"
	"strings"
	"time"
)

// Qt обрабатывает сигналы в главном потоке.
var current *application

type application struct {
	db    *sql.DB
	view  window
	pages []grid
}

func main() {
	runtime.LockOSThread()
	initQt()
	defer closeQt()
	db, cfg := login()
	if db == nil {
		return
	}
	defer db.Close()
	view := newWindow(cfg)
	defer view.close()
	current = &application{db, view, make([]grid, len(tables))}
	current.reload(0, 0)
	view.run()
	current = nil
}

func login() (*sql.DB, loginForm) {
	d := newForm("Подключение к PostgreSQL", "Учёт оборудования ЦОД")
	defer d.close()
	d.text("host", "Сервер", "127.0.0.1", false)
	d.number("port", "Порт", 5432, 65535)
	d.text("database", "База данных", "dc_inventory", false)
	d.text("user", "Пользователь", "dc_user", false)
	d.text("password", "Пароль", "", true)
	var cfg loginForm
	var db *sql.DB
	d.show("Подключиться", "Выход", func() bool {
		cfg = loginForm{Host: strings.TrimSpace(d.value("host")), Port: d.value("port"),
			Database: strings.TrimSpace(d.value("database")), User: strings.TrimSpace(d.value("user"))}
		ctx, cancel := context.WithTimeout(context.Background(), 10*time.Second)
		defer cancel()
		var err error
		db, err = connect(ctx, cfg, d.value("password"))
		if err != nil {
			warn("Ошибка подключения", message(err))
			return false
		}
		return true
	})
	return db, cfg
}

func (a *application) reload(page, selected int) {
	ctx, cancel := context.WithTimeout(context.Background(), 12*time.Second)
	defer cancel()
	g, err := loadTable(ctx, a.db, tables[page])
	if err != nil {
		g = grid{table: tables[page]}
		warn("Чтение таблицы", message(err))
	}
	a.pages[page] = g
	a.view.display(page, g, selected)
}

func (a *application) execute(index int) {
	if index < 0 || index >= len(reports) {
		return
	}
	ctx, cancel := context.WithTimeout(context.Background(), 12*time.Second)
	defer cancel()
	columns, rows, err := readRows(ctx, a.db, reports[index].SQL)
	if err != nil {
		warn("SQL-запрос", message(err))
		return
	}
	a.view.report(columns, rows)
}

// Выбор привязан к ключу записи даже после сортировки и поиска.
func (a *application) handle(action, page, id int) {
	if action == runQuery {
		a.execute(id)
		return
	}
	if page < 0 || page >= len(tables) {
		return
	}
	switch action {
	case refresh:
		a.reload(page, 0)
	case addRow:
		a.edit(page, record{})
	case editRow, deleteRow:
		for _, r := range a.pages[page].Records {
			if r.ID != strconv.Itoa(id) {
				continue
			}
			if action == editRow {
				a.edit(page, r)
			} else {
				a.remove(page, r)
			}
			return
		}
	}
}

func (a *application) edit(page int, r record) {
	t := tables[page]
	title, action := " • новая запись", "add"
	if r.ID != "" {
		title, action = " • редактирование", "edit"
	}
	d := newForm(t.Title+title, "")
	defer d.close()
	for i, f := range t.Fields {
		value := ""
		if r.ID != "" {
			value = r.Cells[i].Value
		}
		if f.Lookup != "" {
			// Справочник мог измениться в pgAdmin с момента открытия вкладки.
			ctx, cancel := context.WithTimeout(context.Background(), 10*time.Second)
			_, pairs, err := readRows(ctx, a.db, f.Lookup)
			cancel()
			if err != nil {
				warn("Справочник", message(err))
				return
			}
			if len(pairs) == 0 {
				warn("Нет записей", "Сначала заполните справочник «"+f.Label+"».")
				return
			}
			for _, p := range pairs {
				f.Choices = append(f.Choices, option{p[0], p[1]})
			}
		}
		d.addField(f, value)
	}
	var selected int
	saved := d.show("Сохранить", "Отмена", func() bool {
		values := map[string]string{"table": t.Key, "id": r.ID, "_revision": r.Version}
		for _, f := range t.Fields {
			values[f.Key] = d.value(f.Key)
		}
		ctx, cancel := context.WithTimeout(context.Background(), 12*time.Second)
		defer cancel()
		var err error
		selected, err = change(ctx, a.db, action, values)
		if err != nil {
			warn("Ошибка сохранения", message(err))
			return false
		}
		return true
	})
	if saved {
		a.reload(page, selected)
	}
}

func (a *application) remove(page int, r record) {
	t := tables[page]
	if !confirmDelete(t.Title, r.ID) {
		return
	}
	ctx, cancel := context.WithTimeout(context.Background(), 12*time.Second)
	defer cancel()
	_, err := change(ctx, a.db, "delete", map[string]string{"table": t.Key, "id": r.ID, "_revision": r.Version})
	if err != nil {
		warn("Ошибка удаления", message(err))
	}
	a.reload(page, 0)
}
