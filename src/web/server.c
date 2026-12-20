#include "server.h"
#include "routes.h"
#include "../core/case_loader.h"
#include "../../vendor/civetweb/civetweb.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef _WIN32
#include <dirent.h>
#include <unistd.h>
#endif

static volatile sig_atomic_t g_keep_running = 1;

#ifndef MM_WEB_NO_MAIN
static void handle_sigint(int sig) {
    (void)sig;
    g_keep_running = 0;
}
#endif

static void add_catalog_file(WebServerContext *ctx, const char *filepath) {
    Case *c = NULL;
    char err[256];
    int i;
    int playable = 0;
    CaseCatalogEntry *entry;

    if (!ctx || ctx->catalog_count >= MM_MAX_CATALOG_CASES) {
        return;
    }
    if (!case_load_from_file(filepath, &c, err, sizeof(err))) {
        fprintf(stderr, "Warning: skipping invalid case '%s': %s\n", filepath, err);
        return;
    }

    for (i = 0; i < c->evidence_count; ++i) {
        if (!c->evidence[i].is_epilogue) {
            playable++;
        }
    }

    entry = &ctx->catalog[ctx->catalog_count++];
    snprintf(entry->id, sizeof(entry->id), "%s", c->id);
    snprintf(entry->title, sizeof(entry->title), "%s", c->title);
    snprintf(entry->difficulty, sizeof(entry->difficulty), "%s",
             c->difficulty ? c->difficulty : "Standard");
    snprintf(entry->estimated_duration, sizeof(entry->estimated_duration), "%s",
             c->estimated_duration ? c->estimated_duration : "8-12 min");
    snprintf(entry->briefing, sizeof(entry->briefing), "%s", c->briefing);
    snprintf(entry->filepath, sizeof(entry->filepath), "%s", filepath);
    entry->suspect_count = c->suspect_count;
    entry->location_count = c->location_count;
    entry->playable_evidence_count = playable;

    case_free(c);
}

static void scan_cases_directory(WebServerContext *ctx, const char *cases_dir) {
#ifdef _WIN32
    char pattern[MM_PATH_MAX];
    WIN32_FIND_DATAA fd;
    HANDLE hFind;

    snprintf(pattern, sizeof(pattern), "%s\\*.json", cases_dir);
    hFind = FindFirstFileA(pattern, &fd);
    if (hFind == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            char fullpath[MM_PATH_MAX];
            snprintf(fullpath, sizeof(fullpath), "%s/%s", cases_dir, fd.cFileName);
            add_catalog_file(ctx, fullpath);
        }
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);
#else
    DIR *dir = opendir(cases_dir);
    struct dirent *de;
    if (!dir) {
        return;
    }
    while ((de = readdir(dir)) != NULL) {
        size_t len = strlen(de->d_name);
        if (len > 5 && strcmp(de->d_name + len - 5, ".json") == 0) {
            char fullpath[MM_PATH_MAX];
            snprintf(fullpath, sizeof(fullpath), "%s/%s", cases_dir, de->d_name);
            add_catalog_file(ctx, fullpath);
        }
    }
    closedir(dir);
#endif
}

void web_context_lock(WebServerContext *ctx) {
    if (!ctx || !ctx->mutex_initialized) {
        return;
    }
#ifdef _WIN32
    EnterCriticalSection(&ctx->mutex);
#else
    pthread_mutex_lock(&ctx->mutex);
#endif
}

void web_context_unlock(WebServerContext *ctx) {
    if (!ctx || !ctx->mutex_initialized) {
        return;
    }
#ifdef _WIN32
    LeaveCriticalSection(&ctx->mutex);
#else
    pthread_mutex_unlock(&ctx->mutex);
#endif
}

bool web_context_load_case_by_id(WebServerContext *ctx, const char *case_id,
                                 char *err_buf, size_t err_cap) {
    const CaseCatalogEntry *found = NULL;
    Case *new_case = NULL;
    GameState new_game;
    int i;

    if (!ctx || !case_id) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, err_cap, "Invalid case request.");
        }
        return false;
    }

    for (i = 0; i < ctx->catalog_count; ++i) {
        if (strcmp(ctx->catalog[i].id, case_id) == 0) {
            found = &ctx->catalog[i];
            break;
        }
    }
    if (!found) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, err_cap, "Unknown case ID '%s'.", case_id);
        }
        return false;
    }

    if (!case_load_from_file(found->filepath, &new_case, err_buf, err_cap)) {
        return false;
    }

    if (!game_init(&new_game, new_case, err_buf, (int)err_cap)) {
        case_free(new_case);
        return false;
    }

    /* Preserve mode across reloads if already initialized, or default Player Mode on fresh start. */
    if (ctx->loaded_case) {
        game_set_mode(&new_game, ctx->game.mode);
        game_free(&ctx->game);
        case_free(ctx->loaded_case);
    }

    ctx->loaded_case = new_case;
    ctx->game = new_game;
    return true;
}

bool web_context_init(WebServerContext *ctx, const char *cases_dir, int port,
                      char *err_buf, size_t err_cap) {
    if (!ctx) {
        return false;
    }
    memset(ctx, 0, sizeof(*ctx));
    snprintf(ctx->cases_dir, sizeof(ctx->cases_dir), "%s",
             cases_dir ? cases_dir : "cases");
    ctx->port = (port > 0) ? port : 8080;

#ifdef _WIN32
    InitializeCriticalSection(&ctx->mutex);
#else
    pthread_mutex_init(&ctx->mutex, NULL);
#endif
    ctx->mutex_initialized = true;

    scan_cases_directory(ctx, ctx->cases_dir);
    if (ctx->catalog_count == 0) {
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, err_cap, "No valid JSON cases found in '%s'.", ctx->cases_dir);
        }
        web_context_free(ctx);
        return false;
    }

    if (!web_context_load_case_by_id(ctx, ctx->catalog[0].id, err_buf, err_cap)) {
        web_context_free(ctx);
        return false;
    }

    return true;
}

void web_context_free(WebServerContext *ctx) {
    if (!ctx) {
        return;
    }
    web_server_stop(ctx);
    if (ctx->loaded_case) {
        game_free(&ctx->game);
        case_free(ctx->loaded_case);
        ctx->loaded_case = NULL;
    }
    if (ctx->mutex_initialized) {
#ifdef _WIN32
        DeleteCriticalSection(&ctx->mutex);
#else
        pthread_mutex_destroy(&ctx->mutex);
#endif
        ctx->mutex_initialized = false;
    }
}

bool web_server_start(WebServerContext *ctx, char *err_buf, size_t err_cap) {
    char listen_opt[64];
    const char *options[11];

    if (!ctx) {
        return false;
    }

    snprintf(listen_opt, sizeof(listen_opt), "127.0.0.1:%d", ctx->port);
    options[0] = "listening_ports";
    options[1] = listen_opt;
    options[2] = "document_root";
    options[3] = "public";
    options[4] = "enable_directory_listing";
    options[5] = "no";
    options[6] = "num_threads";
    options[7] = "4";
    options[8] = "static_file_max_age";
    options[9] = "0";
    options[10] = NULL;

    mg_init_library(0);
    ctx->mg_ctx = mg_start(NULL, NULL, options);
    if (!ctx->mg_ctx) {
        mg_exit_library();
        if (err_buf && err_cap > 0) {
            snprintf(err_buf, err_cap, "Failed to bind CivetWeb on %s.", listen_opt);
        }
        return false;
    }

    mg_set_request_handler(ctx->mg_ctx, "/api", web_api_handler, ctx);
    return true;
}

void web_server_stop(WebServerContext *ctx) {
    if (!ctx || !ctx->mg_ctx) {
        return;
    }
    mg_stop(ctx->mg_ctx);
    ctx->mg_ctx = NULL;
    mg_exit_library();
}

#ifndef MM_WEB_NO_MAIN
int main(int argc, char **argv) {
    WebServerContext ctx;
    char err_buf[256];
    int port = 8080;
    const char *cases_dir = "cases";
    int i;

    for (i = 1; i < argc; ++i) {
        if ((strcmp(argv[i], "--port") == 0 || strcmp(argv[i], "-p") == 0) && i + 1 < argc) {
            port = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--cases") == 0 && i + 1 < argc) {
            cases_dir = argv[++i];
        }
    }

    if (!web_context_init(&ctx, cases_dir, port, err_buf, sizeof(err_buf))) {
        fprintf(stderr, "Server initialization failed: %s\n", err_buf);
        return 1;
    }

    if (!web_server_start(&ctx, err_buf, sizeof(err_buf))) {
        fprintf(stderr, "Server start failed: %s\n", err_buf);
        web_context_free(&ctx);
        return 1;
    }

    printf("MysteryMesh HTTP Backend running at http://127.0.0.1:%d\n", ctx.port);
    printf("Loaded case: %s (%s)\n", ctx.game.case_data->id, ctx.game.case_data->title);
    printf("Press Ctrl+C to stop.\n");
    fflush(stdout);

    signal(SIGINT, handle_sigint);
    signal(SIGTERM, handle_sigint);

    while (g_keep_running) {
#ifdef _WIN32
        Sleep(200);
#else
        usleep(200000);
#endif
    }

    printf("\nShutting down MysteryMesh HTTP Backend...\n");
    web_context_free(&ctx);
    return 0;
}
#endif
