#ifndef SNAILLOAD_DEMO_CACHE_H
#define SNAILLOAD_DEMO_CACHE_H

#include <stddef.h>
#include <sys/types.h>

/*
 * A minimal in-memory cache for fully pre-built HTTP responses.
 *
 * The SnailLoad demo server serves a small number of static resources
 * (the index page, a "not found" response and a pre-rendered error
 * image) whose bytes never change between requests. Rebuilding the
 * HTTP headers and the bitmap payload on every connection is wasteful;
 * instead we build each response exactly once at startup and keep the
 * finished bytes in memory. Request handlers can then write the cached
 * response straight to the client socket.
 *
 * The cache is intentionally simple: a small, fixed-size table of
 * named entries with linear lookup. It is populated once in the parent
 * process before any clients are accepted, so the per-connection child
 * processes inherit it via copy-on-write and never mutate it.
 */

/* Maximum number of entries the cache can hold. */
#define CACHE_MAX_ENTRIES 8U

/* Initialise an empty cache. Must be called before any other cache_*
 * function. Returns 0 on success, -1 on failure (with errno set). */
int cache_init(void);

/* Free all memory owned by the cache and reset it to the uninitialised
 * state. Safe to call multiple times. */
void cache_destroy(void);

/* Store a raw, fully-formed HTTP response (status line, headers and
 * body) under the given key. The cache takes a private copy of the
 * bytes, so the caller may free/modify the original buffer afterwards.
 *
 * If an entry with the same key already exists it is replaced.
 *
 * Returns 0 on success, -1 on failure (with errno set). */
int cache_store_raw(const char *key, const void *data, size_t size);

/* Build an HTTP/1.1 response from the given pieces and store it under
 * the given key. The status line must not contain a trailing CRLF
 * (e.g. "200 OK" or "404 File not found"). The body is copied into the
 * cached response verbatim.
 *
 * Returns 0 on success, -1 on failure (with errno set). */
int cache_store_http(const char *key, const char *status,
                     const char *content_type,
                     const void *body, size_t body_size);

/* Returns non-zero iff the cache contains an entry for the given key. */
int cache_has(const char *key);

/* Write the cached response for the given key to the given socket.
 * Returns 0 on success, -1 on failure (with errno set). If the key is
 * not present, errno is set to ENOENT. */
int cache_send(int client_sock, const char *key);

#endif /* SNAILLOAD_DEMO_CACHE_H */
