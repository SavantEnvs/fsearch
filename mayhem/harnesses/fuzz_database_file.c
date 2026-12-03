// Fuzz the fsearch on-disk index loader (fsearch.db, read at every start): header, include/exclude
// blocks, folder and file records, sorted index arrays.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "fsearch_database_exclude_manager.h"
#include "fsearch_database_file.h"
#include "fsearch_database_include_manager.h"
#include "fsearch_database_index_store.h"

#include "fuzz_common.h"

int
LLVMFuzzerInitialize(int *argc, char ***argv) {
    (void)argc;
    (void)argv;
    fuzz_common_init();
    return 0;
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const char *tmpdir = getenv("TMPDIR");
    char path[4096];
    snprintf(path, sizeof(path), "%s/fsearch-fuzz-db-XXXXXX", tmpdir && *tmpdir ? tmpdir : "/tmp");
    int fd = mkstemp(path);
    if (fd < 0) {
        return 0;
    }
    size_t off = 0;
    while (off < size) {
        ssize_t w = write(fd, data + off, size - off);
        if (w <= 0) {
            break;
        }
        off += (size_t)w;
    }
    close(fd);

    FsearchDatabaseIndexStore *store = NULL;
    if (fsearch_database_file_load(path, NULL, &store, NULL, NULL, NULL, NULL) && store) {
        fsearch_database_index_store_get_num_files(store);
        fsearch_database_index_store_get_num_folders(store);
    }
    if (store) {
        fsearch_database_index_store_unref(store);
    }

    FsearchDatabaseIncludeManager *includes = NULL;
    FsearchDatabaseExcludeManager *excludes = NULL;
    FsearchDatabaseIndexPropertyFlags flags = 0;
    fsearch_database_file_load_config(path, &includes, &excludes, &flags);
    g_clear_object(&includes);
    g_clear_object(&excludes);

    unlink(path);
    return 0;
}
