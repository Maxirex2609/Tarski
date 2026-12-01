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
    const char *extra_headers; /* Optional CRLF-terminated extra headers (e.g. Content-Disposition) */
    bool no_cache;
    char *body;
    size_t body_len;
} TarskiHttpResponse;

/* Parses a raw HTTP/1.1 request buffer into method, path, and body slice. */
bool tarski_http_parse_request(const char *raw, size_t raw_len, TarskiHttpRequest *out);

/* Dispatches a parsed request into a response (caller frees res->body). */
void tarski_http_dispatch(const TarskiHttpRequest *req, TarskiHttpResponse *res);

/* Formats HTTP/1.1 response headers (including Cache-Control: no-store when res->no_cache is set). */
size_t tarski_http_format_headers(const TarskiHttpResponse *res, char *out, size_t cap);

/* Detects whether a Lean 4 repository depends on Mathlib (checks lakefile.lean/toml/lake-manifest.json). */
bool tarski_repo_uses_mathlib(const char *repo_path);

/* Starts the local TARSKI Verification Studio HTTP server on host:port (blocking). */
int tarski_http_serve(const char *host, uint16_t port);

#endif /* TARSKI_SERVER_HTTP_SERVER_H */