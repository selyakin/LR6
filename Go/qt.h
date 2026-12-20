#pragma once
#include <stdlib.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct Form Form;
typedef struct Window Window;
enum { Refresh, AddRow, EditRow, DeleteRow, RunQuery };

void startQt(const char *style);
void stopQt(void);
void warning(const char *title, const char *message);
int confirm(const char *message);

Form *newForm(const char *title, const char *heading);
void addText(Form *, const char *key, const char *label, const char *value, int secret);
void addNumber(Form *, const char *key, const char *label, int value, int maximum);
void addChoice(Form *, const char *key, const char *label);
void addOption(Form *, const char *key, const char *value, const char *label, int selected);
char *readField(Form *, const char *key);
int showForm(Form *, const char *ok, const char *cancel);
void freeForm(Form *);

Window *newWindow(const char *connection, const char *hint);
void addTab(Window *, const char *title);
void addQueriesTab(Window *);
void addQuery(Window *, const char *title, const char *sql);
void resetGrid(Window *, int page, int rows, int cols);
void columnName(Window *, int page, int col, const char *label);
void putCell(Window *, int page, int row, int col, const char *value, int numeric, const char *status);
void finishGrid(Window *, int page, int selected);
int runWindow(Window *);
void freeWindow(Window *);

// Обработчики, реализованные в Go.
int goSubmit(void);
void goAction(int action, int page, int id);

#ifdef __cplusplus
}
#endif
