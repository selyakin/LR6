package main

import (
	"strings"
	"testing"
)

func TestReports(t *testing.T) {
	if len(reports) != 10 {
		t.Fatal("Ожидается десять запросов")
	}
	for i, r := range reports {
		if r.Number != i+1 || r.Title == "" || !strings.HasSuffix(r.SQL, ";") {
			t.Errorf("Проверьте запрос № %d", i+1)
		}
	}
	if !strings.Contains(reports[9].SQL, "WITH capacity") {
		t.Fatal("Нет подбора сервера")
	}
}

func TestInput(t *testing.T) {
	vm, ok := findTable("virtual_machines")
	if !ok || len(tables) != 5 {
		t.Fatal("Проверьте список таблиц")
	}
	if _, ok := findTable("other"); ok {
		t.Fatal("Неизвестная таблица")
	}
	for _, test := range []struct {
		key, value string
		valid      bool
	}{
		{"hostname", "web-01", true}, {"hostname", "", false},
		{"ip_address", "10.20.1.61", true}, {"ip_address", "2001:db8::1", true},
		{"ip_address", "10.20.1.61/24", false}, {"ip_address", "255.320.1.1", false},
		{"ram_gb", "8", true}, {"ram_gb", "0", false}, {"vcpu", "1.5", false},
		{"disk_gb", "2147483648", false}, {"server_id", "-2", false},
		{"status", "online", false}, {"status", "running", true},
	} {
		found := false
		for _, f := range vm.Fields {
			if f.Key == test.key {
				found = true
				if (f.validate(test.value) == nil) != test.valid {
					t.Errorf("%s = %q", test.key, test.value)
				}
			}
		}
		if !found {
			t.Errorf("Нет поля %s", test.key)
		}
	}
}
