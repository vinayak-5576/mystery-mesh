#ifndef MYSTERYMESH_CASE_LOADER_H
#define MYSTERYMESH_CASE_LOADER_H

#include "case_model.h"

#include <stdbool.h>
#include <stddef.h>

/* Load and strictly validate a Case from a JSON string or file path. */
bool case_load_from_json_string(const char *json_text, Case **out_case,
                                 char *err_buf, size_t err_cap);

bool case_load_from_file(const char *filepath, Case **out_case,
                         char *err_buf, size_t err_cap);

/* Free a dynamically loaded Case and all strings in its pool (safe no-op for static cases). */
void case_free(Case *c);

#endif /* MYSTERYMESH_CASE_LOADER_H */
