/* SQLite 3 extension for Edoxa.
 * Link with: edoxac --link edoxac/lib/sqlite_ext.c -lsqlite3 your_program.edoxa
 */
#include <edoxart.h>
#include <sqlite3.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static char *dup_cstr(edoxaTerm *t) {
  size_t n = 0;
  const char *p = edoxa_string_value(t, &n);
  if (!p) return NULL;
  char *s = (char *)malloc(n + 1);
  if (!s) return NULL;
  memcpy(s, p, n);
  s[n] = '\0';
  return s;
}

int32_t edoxa_sqlite_open(edoxaTerm **a) {
  char *path = dup_cstr(a[0]);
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
  char *sql = dup_cstr(a[1]);
  if (!db || !sql) { free(sql); return 0; }
  char *errmsg = NULL;
  int rc = sqlite3_exec(db, sql, NULL, NULL, &errmsg);
  free(sql);
  if (errmsg) sqlite3_free(errmsg);
  return rc == SQLITE_OK ? 1 : 0;
}

int32_t edoxa_sqlite_query_scalar(edoxaTerm **a) {
  sqlite3 *db = (sqlite3 *)(uintptr_t)edoxa_int_value(a[0]);
  char *sql = dup_cstr(a[1]);
  if (!db || !sql) { free(sql); return 0; }
  sqlite3_stmt *stmt = NULL;
  int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
  free(sql);
  if (rc != SQLITE_OK || !stmt) return 0;
  int32_t ok = 0;
  if (sqlite3_step(stmt) == SQLITE_ROW) {
    const unsigned char *txt = sqlite3_column_text(stmt, 0);
    int nbytes = sqlite3_column_bytes(stmt, 0);
    if (txt) {
      ok = edoxa_unify(a[2], edoxa_string_n((const char *)txt, (size_t)nbytes));
    } else {
      ok = edoxa_unify(a[2], edoxa_string(""));
    }
  }
  sqlite3_finalize(stmt);
  return ok;
}
