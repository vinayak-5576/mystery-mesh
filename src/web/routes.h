#ifndef MYSTERYMESH_WEB_ROUTES_H
#define MYSTERYMESH_WEB_ROUTES_H

#include "server.h"
#include "../../vendor/civetweb/civetweb.h"

/* Primary CivetWeb request handler for API routes. */
int web_api_handler(struct mg_connection *conn, void *cbdata);

#endif /* MYSTERYMESH_WEB_ROUTES_H */
