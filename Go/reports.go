package main

import (
	_ "embed"
	"regexp"
	"strconv"
	"strings"
)

//go:embed sql/queries.sql
var queryFile string

type report struct {
	Number     int
	Title, SQL string
}

// Каждый запрос начинается со строки вида «-- 1. Вопрос».
func parseReports(source string) []report {
	header := regexp.MustCompile(`(?m)^-- ([0-9]+)\. ([^\r\n]+)`)
	positions := header.FindAllStringSubmatchIndex(source, -1)
	var reports []report
	for i, p := range positions {
		end := len(source)
		if i+1 < len(positions) {
			end = positions[i+1][0]
		}
		n, _ := strconv.Atoi(source[p[2]:p[3]])
		query := strings.TrimSpace(source[p[1]:end])
		if n != i+1 || query == "" {
			panic("Проверьте нумерацию и текст запросов в sql/queries.sql")
		}
		reports = append(reports, report{n, source[p[4]:p[5]], query})
	}
	if len(reports) == 0 {
		panic("Нет запросов в sql/queries.sql")
	}
	return reports
}

var reports = parseReports(queryFile)
