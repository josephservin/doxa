/* SQLite 3 extension for Edoxa.
 * Link with: edoxac --link edoxac/lib/sqlite_ext.c -lsqlite3 your_program.edoxa
 */
#include <edoxart.h>
#include <sqlite3.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static char *dup_cstr(edoxaTerm *t, size_t *out_len) {
  size_t n = 0;
  const char *p = edoxa_string_value(t, &n);
  if (!p) return NULL;
  char *s = (char *)malloc(n + 1);
  if (!s) return NULL;
  memcpy(s, p, n);
  s[n] = '\0';
  if (out_len) *out_len = n;
  return s;
}

int32_t edoxa_sqlite_open(edoxaTerm **a) {
  char *path = dup_cstr(a[0], NULL);
  if (!path) return 0;
  sqlite3 *db = NULL;
  int rc = sqlite3_open(path, &db);
  free(path);
  if (rc != SQLITE_OK) {
    if (db) sqlite3_close(db);
    return 0;
  }
  return edoxa_unify(a[1], edoxa_int((int64_t)(uintptr_t)db));
}

int32_t edoxa_sqlite_close(edoxaTerm **a) {
  sqlite3 *db = (sqlite3 *)(uintptr_t)edoxa_int_value(a[0]);
  if (!db) return 0;
  return sqlite3_close(db) == SQLITE_OK ? 1 : 0;
}

int32_t edoxa_sqlite_exec(edoxaTerm **a) {
  sqlite3 *db = (sqlite3 *)(uintptr_t)edoxa_int_value(a[0]);
  char *sql = dup_cstr(a[1], NULL);
  if (!db || !sql) { free(sql); return 0; }
  char *errmsg = NULL;
  int rc = sqlite3_exec(db, sql, NULL, NULL, &errmsg);
  free(sql);
  if (errmsg) sqlite3_free(errmsg);
  return rc == SQLITE_OK ? 1 : 0;
}

int32_t edoxa_sqlite_query_scalar(edoxaTerm **a) {
  sqlite3 *db = (sqlite3 *)(uintptr_t)edoxa_int_value(a[0]);
  char *sql = dup_cstr(a[1], NULL);
  if (!db || !sql) { free(sql); return 0; }
  sqlite3_stmt *stmt = NULL;
  int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
  free(sql);
  if (rc != SQLITE_OK || !stmt) return 0;
  int32_t ok = 0;
  if (sqlite3_step(stmt) == SQLITE_ROW) {
    const unsigned char *txt = sqlite3_column_text(stmt, 0);
    int nbytes = sqlite3_column_bytes(stmt, 0);
    ok = edoxa_unify(a[2], txt ? edoxa_string_n((const char *)txt, (size_t)nbytes) : edoxa_string(""));
  }
  sqlite3_finalize(stmt);
  return ok;
}

/* Prepared statements: parameter binding and multi-row iteration */

int32_t edoxa_sqlite_prepare(edoxaTerm **a) {
  sqlite3 *db = (sqlite3 *)(uintptr_t)edoxa_int_value(a[0]);
  char *sql = dup_cstr(a[1], NULL);
  if (!db || !sql) { free(sql); return 0; }
  sqlite3_stmt *stmt = NULL;
  int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
  free(sql);
  if (rc != SQLITE_OK || !stmt) return 0;
  return edoxa_unify(a[2], edoxa_int((int64_t)(uintptr_t)stmt));
}

int32_t edoxa_sqlite_bind_text(edoxaTerm **a) {
  sqlite3_stmt *stmt = (sqlite3_stmt *)(uintptr_t)edoxa_int_value(a[0]);
  int idx = (int)edoxa_int_value(a[1]);
  size_t n = 0;
  const char *p = edoxa_string_value(a[2], &n);
  if (!stmt || !p) return 0;
  return sqlite3_bind_text(stmt, idx, p, (int)n, SQLITE_TRANSIENT) == SQLITE_OK ? 1 : 0;
}

int32_t edoxa_sqlite_bind_int(edoxaTerm **a) {
  sqlite3_stmt *stmt = (sqlite3_stmt *)(uintptr_t)edoxa_int_value(a[0]);
  int idx = (int)edoxa_int_value(a[1]);
  int64_t v = edoxa_int_value(a[2]);
  if (!stmt) return 0;
  return sqlite3_bind_int64(stmt, idx, v) == SQLITE_OK ? 1 : 0;
}

int32_t edoxa_sqlite_step_row(edoxaTerm **a) {
  sqlite3_stmt *stmt = (sqlite3_stmt *)(uintptr_t)edoxa_int_value(a[0]);
  if (!stmt) return 0;
  return sqlite3_step(stmt) == SQLITE_ROW ? 1 : 0;
}

int32_t edoxa_sqlite_step_done(edoxaTerm **a) {
  sqlite3_stmt *stmt = (sqlite3_stmt *)(uintptr_t)edoxa_int_value(a[0]);
  if (!stmt) return 0;
  int rc = sqlite3_step(stmt);
  return (rc == SQLITE_DONE || rc == SQLITE_ROW) ? 1 : 0;
}

int32_t edoxa_sqlite_column_count(edoxaTerm **a) {
  sqlite3_stmt *stmt = (sqlite3_stmt *)(uintptr_t)edoxa_int_value(a[0]);
  if (!stmt) return 0;
  return edoxa_unify(a[1], edoxa_int(sqlite3_column_count(stmt)));
}

int32_t edoxa_sqlite_column_text(edoxaTerm **a) {
  sqlite3_stmt *stmt = (sqlite3_stmt *)(uintptr_t)edoxa_int_value(a[0]);
  int col = (int)edoxa_int_value(a[1]);
  if (!stmt) return 0;
  const unsigned char *txt = sqlite3_column_text(stmt, col);
  int nbytes = sqlite3_column_bytes(stmt, col);
  return edoxa_unify(a[2], txt ? edoxa_string_n((const char *)txt, (size_t)nbytes) : edoxa_string(""));
}

int32_t edoxa_sqlite_column_int(edoxaTerm **a) {
  sqlite3_stmt *stmt = (sqlite3_stmt *)(uintptr_t)edoxa_int_value(a[0]);
  int col = (int)edoxa_int_value(a[1]);
  if (!stmt) return 0;
  return edoxa_unify(a[2], edoxa_int(sqlite3_column_int64(stmt, col)));
}

int32_t edoxa_sqlite_finalize(edoxaTerm **a) {
  sqlite3_stmt *stmt = (sqlite3_stmt *)(uintptr_t)edoxa_int_value(a[0]);
  if (!stmt) return 0;
  return sqlite3_finalize(stmt) == SQLITE_OK ? 1 : 0;
}
