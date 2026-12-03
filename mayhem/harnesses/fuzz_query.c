// Fuzz the fsearch search-query language: lexer, parser (field functions such as size:, ext:,
// dm:, regex:), query tree, matchers and highlighters.
//
// Input layout: byte 0 = FsearchQueryFlags (match case, regex, search in path, ...); the rest is
// "<query>\n<haystack path>". The haystack becomes the database entry matched against: a path
// starting with '/' builds a parent chain of folders, otherwise a single file entry.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "fsearch_database_entry.h"
#include "fsearch_filter_manager.h"
#include "fsearch_query.h"

#include "fuzz_common.h"

#define FUZZ_NAME_MAX 255 // NAME_MAX: entry names come from readdir(), one path component each

static FsearchFilterManager *filter_manager;

int
LLVMFuzzerInitialize(int *argc, char ***argv) {
    (void)argc;
    (void)argv;
    fuzz_common_init();
    // Read-only after construction: fsearch_query_new only takes a reference.
    filter_manager = fsearch_filter_manager_new_with_defaults();
    return 0;
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 1) {
        return -1;
    }
    const FsearchQueryFlags flags = (FsearchQueryFlags)data[0];
    const char *rest = (const char *)data + 1;
    const size_t rest_len = size - 1;

    const char *nl = memchr(rest, '\n', rest_len);
    const size_t query_len = nl ? (size_t)(nl - rest) : rest_len;
    const char *hay = nl ? nl + 1 : "";
    const size_t hay_len = nl ? rest_len - query_len - 1 : 0;

    // Precondition: the query comes from a GtkEntry / the --search argument, which GLib/GTK only
    // deliver as NUL-terminated, valid UTF-8 (node_init_needle asserts it). File names in the index
    // are likewise normalized to valid UTF-8 strings. g_utf8_validate with a length also rejects NULs.
    if (!g_utf8_validate(rest, (gssize)query_len, NULL) || !g_utf8_validate(hay, (gssize)hay_len, NULL)) {
        return -1;
    }

    char *query_str = g_strndup(rest, query_len);
    char *hay_str = g_strndup(hay, hay_len);

    const FsearchDatabaseIndexPropertyFlags prop_flags = DATABASE_INDEX_PROPERTY_FLAG_DEFAULT;
    const int64_t entry_size = (int64_t)hay_len * 1013;
    const int64_t entry_mtime = 1700000000 + (int64_t)query_len * 86400;
    const FsearchDatabaseEntryType leaf_type =
        (flags & QUERY_FLAG_FOLDERS_ONLY) ? DATABASE_ENTRY_TYPE_FOLDER : DATABASE_ENTRY_TYPE_FILE;

    FsearchDatabaseEntry *entry = NULL;
    bool ok = true;
    if (hay_str[0] == '/') {
        char **names = g_strsplit(hay_str + 1, "/", -1);
        const guint n = g_strv_length(names);
        for (guint i = 0; i < n; i++) {
            if (strlen(names[i]) > FUZZ_NAME_MAX) {
                ok = false;
            }
        }
        if (ok) {
            entry = db_entry_new(prop_flags, "", NULL, DATABASE_ENTRY_TYPE_FOLDER);
            for (guint i = 0; i + 1 < n; i++) {
                entry = db_entry_new(prop_flags, names[i], entry, DATABASE_ENTRY_TYPE_FOLDER);
            }
            if (n > 0) {
                entry = db_entry_new_with_attributes(prop_flags,
                                                     names[n - 1],
                                                     entry,
                                                     leaf_type,
                                                     DATABASE_INDEX_PROPERTY_SIZE,
                                                     entry_size,
                                                     DATABASE_INDEX_PROPERTY_MODIFICATION_TIME,
                                                     entry_mtime,
                                                     DATABASE_INDEX_PROPERTY_NONE);
            }
        }
        g_strfreev(names);
    }
    else if (strlen(hay_str) <= FUZZ_NAME_MAX) {
        entry = db_entry_new_with_attributes(prop_flags,
                                             hay_str,
                                             NULL,
                                             leaf_type,
                                             DATABASE_INDEX_PROPERTY_SIZE,
                                             entry_size,
                                             DATABASE_INDEX_PROPERTY_MODIFICATION_TIME,
                                             entry_mtime,
                                             DATABASE_INDEX_PROPERTY_NONE);
    }
    else {
        ok = false;
    }

    if (!ok) {
        g_free(query_str);
        g_free(hay_str);
        return -1;
    }

    FsearchQuery *q = fsearch_query_new(query_str, NULL, filter_manager, flags, "fuzz");
    if (q && entry) {
        FsearchQueryMatchData *match_data = fsearch_query_match_data_new(NULL, NULL);
        fsearch_query_match_data_set_entry(match_data, entry);
        if (fsearch_query_match(q, match_data)) {
            fsearch_query_highlight(q, match_data);
        }
        fsearch_query_match_data_free(match_data);
    }
    if (q) {
        fsearch_query_matches_everything(q);
        fsearch_query_unref(q);
    }
    db_entry_free_full(entry);
    g_free(query_str);
    g_free(hay_str);
    return 0;
}
