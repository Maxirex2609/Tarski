#ifndef TARSKI_SERVER_HTTP_SERVER_H
#define TARSKI_SERVER_HTTP_SERVER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct TarskiHttpRequest {
    char method[16];
    char path[256];
    const char *body;
    size_t body_len;
} TarskiHttpRequest;

typedef struct TarskiHttpResponse {
    int status_code;
    const char *status_text;
    const char *content_type;
    char *body;
    size_t body_len;
} TarskiHttpResponse;

/* Parses a raw HTTP/1.1 request buffer into method, path, and body slice. */
bool tarski_http_parse_request(const char *raw, size_t raw_len, TarskiHttpRequest *out);

/* Dispatches a parsed request into a response (caller frees res->body). */
void tarski_http_dispatch(const TarskiHttpRequest *req, TarskiHttpResponse *res);

/* Starts the local TARSKI Verification Studio HTTP server on host:port (blocking). */
int tarski_http_serve(const char *host, uint16_t port);

#endif /* TARSKI_SERVER_HTTP_SERVER_H */