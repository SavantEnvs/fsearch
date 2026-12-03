// Fuzz fsearch's configuration loader: $XDG_CONFIG_HOME/fsearch/fsearch.conf, parsed by config_load()
// (GKeyFile sections, legacy and current include/exclude locations, filters).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

#include "fsearch_config.h"

#include "fuzz_common.h"

static char conf_path[4096];

int
LLVMFuzzerInitialize(int *argc, char ***argv) {
    (void)argc;
    (void)argv;
    fuzz_common_init();
    // GLib caches g_get_user_config_dir() on first use, so point it at a private scratch dir once.
    const char *tmpdir = getenv("TMPDIR");
    char base[4096];
    snprintf(base, sizeof(base), "%s/fsearch-fuzz-conf-XXXXXX", tmpdir && *tmpdir ? tmpdir : "/tmp");
    if (!mkdtemp(base)) {
        abort();
    }
    setenv("XDG_CONFIG_HOME", base, 1);
    char dir[4096];
    snprintf(dir, sizeof(dir), "%s/fsearch", base);
    mkdir(dir, 0700);
    snprintf(conf_path, sizeof(conf_path), "%s/fsearch.conf", dir);
    return 0;
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    // The only state shared between inputs is this file, rewritten in full for every input.
    FILE *f = fopen(conf_path, "wb");
    if (!f) {
        return 0;
    }
    fwrite(data, 1, size, f);
    fclose(f);

    FsearchConfig *config = calloc(1, sizeof(FsearchConfig));
    config_load(config);
    config_free(config);
    return 0;
}
