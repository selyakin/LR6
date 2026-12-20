package main

/*
#cgo linux pkg-config: Qt6Widgets
#cgo CXXFLAGS: -std=c++17 -fPIC
#cgo LDFLAGS: -lstdc++
#include "qt.h"
*/
import "C"

import (
	_ "embed"
	"fmt"
	"strconv"
	"unsafe"
)

//go:embed style.qss
var style string

// Qt копирует UTF-8 в свои строки до возврата из вызова.
type stringsC []*C.char

func (b *stringsC) str(s string) *C.char {
	p := C.CString(s)
	*b = append(*b, p)
	return p
}
func (b *stringsC) free() {
	for _, p := range *b {
		C.free(unsafe.Pointer(p))
	}
	*b = (*b)[:0]
}
func flag(v bool) C.int {
	if v {
		return 1
	}
	return 0
}
func initQt() {
	var b stringsC
	defer b.free()
	C.startQt(b.str(style))
}
func closeQt() { C.stopQt() }

func warn(title, detail string) {
	var b stringsC
	defer b.free()
	C.warning(b.str(title), b.str(detail))
}
func confirmDelete(title, id string) bool {
	var b stringsC
	defer b.free()
	question := fmt.Sprintf("Удалить запись № %s из таблицы «%s»?", id, title)
	return C.confirm(b.str(question)) != 0
}

type form struct {
	dialog *C.Form
	stringsC
}

func newForm(title, heading string) *form {
	d := &form{}
	d.dialog = C.newForm(d.str(title), d.str(heading))
	return d
}
func (d *form) close() { C.freeForm(d.dialog); d.free() }
func (d *form) text(key, label, value string, secret bool) {
	C.addText(d.dialog, d.str(key), d.str(label), d.str(value), flag(secret))
}
func (d *form) number(key, label string, value, max int) {
	C.addNumber(d.dialog, d.str(key), d.str(label), C.int(value), C.int(max))
}
func (d *form) choice(f field, value string) {
	key := d.str(f.Key)
	C.addChoice(d.dialog, key, d.str(f.Label))
	for _, opt := range f.Choices {
		C.addOption(d.dialog, key, d.str(opt.Value), d.str(opt.Label), flag(opt.Value == value))
	}
}
func (d *form) value(key string) string {
	k := C.CString(key)
	defer C.free(unsafe.Pointer(k))
	p := C.readField(d.dialog, k)
	defer C.free(unsafe.Pointer(p))
	return C.GoString(p)
}

// Диалоги модальные. Проверка выполняется до закрытия окна.
var onSubmit func() bool

func (d *form) show(ok, cancel string, submit func() bool) bool {
	onSubmit = submit
	defer func() { onSubmit = nil }()
	return C.showForm(d.dialog, d.str(ok), d.str(cancel)) != 0
}

//export goSubmit
func goSubmit() C.int { return flag(onSubmit != nil && onSubmit()) }

type window struct{ handle *C.Window }

func newWindow(cfg loginForm) window {
	var b stringsC
	defer b.free()
	w := window{C.newWindow(b.str(cfg.User+"  /  "+cfg.Database), b.str(cfg.Host+" • "+cfg.Port))}
	for _, tab := range tables {
		C.addTab(w.handle, b.str(tab.Title))
	}
	C.addQueriesTab(w.handle)
	for _, r := range reports {
		C.addQuery(w.handle, b.str(fmt.Sprintf("%d. %s", r.Number, r.Title)), b.str(r.SQL))
	}
	return w
}
func (w window) close() { C.freeWindow(w.handle) }
func (w window) run()   { C.runWindow(w.handle) }

const (
	refresh   = C.Refresh
	addRow    = C.AddRow
	editRow   = C.EditRow
	deleteRow = C.DeleteRow
	runQuery  = C.RunQuery
)

//export goAction
func goAction(action, page, id C.int) {
	if current != nil {
		current.handle(int(action), int(page), int(id))
	}
}

// Формируем таблицу до включения сортировки.
func (w window) fill(page int, columns []string, rows, selected int, cellAt func(int, int) (string, bool, string)) {
	var buf stringsC
	defer buf.free()
	p := C.int(page)
	C.resetGrid(w.handle, p, C.int(rows), C.int(len(columns)))
	for i, c := range columns {
		C.columnName(w.handle, p, C.int(i), buf.str(c))
	}
	for i := 0; i < rows; i++ {
		for j := range columns {
			label, numeric, status := cellAt(i, j)
			C.putCell(w.handle, p, C.int(i), C.int(j), buf.str(label), flag(numeric), buf.str(status))
		}
		buf.free()
	}
	C.finishGrid(w.handle, p, C.int(selected))
}
func (w window) display(page int, g grid, selected int) {
	headers := []string{"ID"}
	for _, f := range g.Fields {
		headers = append(headers, f.Label)
	}
	w.fill(page, headers, len(g.Records), selected, func(i, j int) (string, bool, string) {
		r := g.Records[i]
		if j == 0 {
			return r.ID, true, ""
		}
		c := r.Cells[j-1]
		status := ""
		if c.Key == "status" {
			status = c.Value
		}
		return c.Label, g.Fields[j-1].Kind == "number", status
	})
}
func (w window) report(columns []string, rows [][]string) {
	w.fill(len(tables), columns, len(rows), 0, func(i, j int) (string, bool, string) {
		return rows[i][j], false, ""
	})
}

func (d *form) addField(f field, value string) {
	switch f.Kind {
	case "number":
		n, _ := strconv.Atoi(value)
		if n < 1 {
			n = 1
		}
		d.number(f.Key, f.Label, n, 2147483647)
	case "select":
		d.choice(f, value)
	default:
		d.text(f.Key, f.Label, value, false)
	}
}
