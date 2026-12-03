// Shared setup for the fsearch harnesses.
#pragma once
#include <glib.h>
#include <locale.h>

// fsearch logs heavily through g_debug/g_warning; drop non-fatal messages so they neither slow
// the fuzzer nor flood the output. Fatal ones (g_error, failed g_assert) still abort.
static void
fuzz_quiet_log(const gchar *domain, GLogLevelFlags level, const gchar *msg, gpointer data) {
    (void)domain;
    (void)level;
    (void)msg;
    (void)data;
}

static void
fuzz_common_init(void) {
    // The app runs under the user's (UTF-8) locale; pin one so results don't depend on the host.
    setlocale(LC_ALL, "C.UTF-8");
    g_log_set_default_handler(fuzz_quiet_log, NULL);
}
