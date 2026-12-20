/* The profile-free SQLite policy prefers the two built-in comparators.
 * Search an index whose application-defined ordering requires the fallback. */
#include "sqlite3.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int calls;

static int reverse(void *context, int n, const void *x, int m, const void *y) {
    if (context != &calls) abort();
    ++calls;
    int result = memcmp(y, x, n < m ? n : m);
    return result ? result : (m > n) - (m < n);
}

static void check(sqlite3 *db, int result) {
    if (result != SQLITE_OK) {
        fprintf(stderr, "SQLite returned %d (%s)\n", result, sqlite3_errmsg(db));
        exit(1);
    }
}

static void query(sqlite3 *db, const char *sql, const char *expected) {
    sqlite3_stmt *statement;
    check(db, sqlite3_prepare_v2(db, sql, -1, &statement, NULL));
    if (sqlite3_step(statement) != SQLITE_ROW) {
        fprintf(stderr, "Expected one row for %s\n", sql);
        exit(1);
    }
    const char *value = (const char *)sqlite3_column_text(statement, 0);
    if (!value || strcmp(value, expected)) {
        fprintf(stderr, "%s produced '%s', expected '%s'\n", sql, value ? value : "(null)", expected);
        exit(1);
    }
    if (sqlite3_step(statement) != SQLITE_DONE) {
        fprintf(stderr, "Unexpected extra result or error for %s\n", sql);
        exit(1);
    }
    check(db, sqlite3_finalize(statement));
}

int main(void) {
    sqlite3 *db = NULL;
    if (sqlite3_open(":memory:", &db) != SQLITE_OK) return 1;
    check(db, sqlite3_create_collation(db, "rev", SQLITE_UTF8, &calls, reverse));
    check(db, sqlite3_exec(db,
        "CREATE TABLE keys(k TEXT COLLATE rev UNIQUE, payload INT);"
        "WITH RECURSIVE n(i) AS (VALUES(0) UNION ALL SELECT i+1 FROM n WHERE i < 10000)"
        "INSERT INTO keys SELECT printf('K%05d', i), i*3 FROM n;"
        "CREATE INDEX nocase_keys ON keys(k COLLATE NOCASE);", NULL, NULL, NULL));
    calls = 0;
    query(db, "SELECT k FROM keys ORDER BY k LIMIT 1", "K10000");
    query(db, "SELECT sum(payload) FROM keys WHERE k>='K00030' AND k<='K00010'", "1260");
    query(db, "SELECT payload FROM keys WHERE k='K04567'", "13701");
    if (!calls) {
        fprintf(stderr, "Index lookup bypassed the custom comparator\n");
        return 1;
    }
    query(db, "SELECT count(*) FROM keys WHERE k COLLATE NOCASE='k09123'", "1");
    query(db, "PRAGMA integrity_check", "ok");
    if (sqlite3_close(db) != SQLITE_OK) return 1;
    puts("PASS SQLite index with a custom collation");
    return 0;
}
