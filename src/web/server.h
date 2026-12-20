#ifndef MYSTERYMESH_WEB_SERVER_H
#define MYSTERYMESH_WEB_SERVER_H

#include "../core/case_model.h"
#include "../core/game.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <pthread.h>
#endif

#include <stdbool.h>

#define MM_MAX_CATALOG_CASES 16
#define MM_PATH_MAX          260

typedef struct CaseCatalogEntry {
    char id[64];
    char title[128];
    char difficulty[32];
    char estimated_duration[32];
    char briefing[512];
    char filepath[MM_PATH_MAX];
    int suspect_count;
    int location_count;
    int playable_evidence_count;
} CaseCatalogEntry;

typedef struct WebServerContext {
    GameState game;
    Case *loaded_case;
    char cases_dir[MM_PATH_MAX];
    CaseCatalogEntry catalog[MM_MAX_CATALOG_CASES];
    int catalog_count;
    int port;
    struct mg_context *mg_ctx;
#ifdef _WIN32
    CRITICAL_SECTION mutex;
#else
    pthread_mutex_t mutex;
#endif
    bool mutex_initialized;
} WebServerContext;

bool web_context_init(WebServerContext *ctx, const char *cases_dir, int port,
                      char *err_buf, size_t err_cap);
void web_context_free(WebServerContext *ctx);

void web_context_lock(WebServerContext *ctx);
void web_context_unlock(WebServerContext *ctx);

bool web_context_load_case_by_id(WebServerContext *ctx, const char *case_id,
                                 char *err_buf, size_t err_cap);

bool web_server_start(WebServerContext *ctx, char *err_buf, size_t err_cap);
void web_server_stop(WebServerContext *ctx);

#endif /* MYSTERYMESH_WEB_SERVER_H */
