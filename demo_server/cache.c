#include "cache.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CACHE_MAX_KEY_LENGTH 64U
#define CACHE_MAX_HEADER_LENGTH 512U

struct cache_entry
{
  char key[CACHE_MAX_KEY_LENGTH];
  unsigned char *data;
  size_t size;
};

static struct cache_entry entries[CACHE_MAX_ENTRIES];
static size_t num_entries = 0U;
static int initialised = 0;

int cache_init(void)
{
  memset(entries, 0, sizeof(entries));
  num_entries = 0U;
  initialised = 1;
  return 0;
}

void cache_destroy(void)
{
  for(size_t i = 0U; i < num_entries; ++i)
  {
    free(entries[i].data);
    entries[i].data = NULL;
    entries[i].size = 0U;
    entries[i].key[0] = '\0';
  }
  num_entries = 0U;
  initialised = 0;
}

static struct cache_entry *find_entry(const char *key)
{
  for(size_t i = 0U; i < num_entries; ++i)
  {
    if(strcmp(entries[i].key, key) == 0)
      return &entries[i];
  }
  return NULL;
}

int cache_store_raw(const char *key, const void *data, size_t size)
{
  if(!initialised || key == NULL || (data == NULL && size != 0U))
  {
    errno = EINVAL;
    return -1;
  }

  const size_t key_len = strlen(key);
  if(key_len == 0U || key_len >= CACHE_MAX_KEY_LENGTH)
  {
    errno = EINVAL;
    return -1;
  }

  unsigned char *copy = NULL;
  if(size > 0U)
  {
    copy = malloc(size);
    if(copy == NULL)
      return -1;
    memcpy(copy, data, size);
  }

  struct cache_entry *existing = find_entry(key);
  if(existing != NULL)
  {
    free(existing->data);
    existing->data = copy;
    existing->size = size;
    return 0;
  }

  if(num_entries >= CACHE_MAX_ENTRIES)
  {
    free(copy);
    errno = ENOSPC;
    return -1;
  }

  struct cache_entry *slot = &entries[num_entries];
  memcpy(slot->key, key, key_len);
  slot->key[key_len] = '\0';
  slot->data = copy;
  slot->size = size;
  ++num_entries;
  return 0;
}

int cache_store_http(const char *key, const char *status,
                     const char *content_type,
                     const void *body, size_t body_size)
{
  if(!initialised || key == NULL || status == NULL || content_type == NULL
     || (body == NULL && body_size != 0U))
  {
    errno = EINVAL;
    return -1;
  }

  char header[CACHE_MAX_HEADER_LENGTH];
  const int header_len = snprintf(header, sizeof(header),
      "HTTP/1.1 %s\r\n"
      "Server: SnailLoadPlotgen\r\n"
      "Content-Length: %zu\r\n"
      "Content-Language: en\r\n"
      "Connection: close\r\n"
      "Content-Type: %s\r\n"
      "\r\n",
      status, body_size, content_type);
  if(header_len < 0 || (size_t)header_len >= sizeof(header))
  {
    errno = EOVERFLOW;
    return -1;
  }

  const size_t total = (size_t)header_len + body_size;
  unsigned char *buf = malloc(total);
  if(buf == NULL)
    return -1;

  memcpy(buf, header, (size_t)header_len);
  if(body_size > 0U)
    memcpy(buf + header_len, body, body_size);

  const int rc = cache_store_raw(key, buf, total);
  free(buf);
  return rc;
}

int cache_has(const char *key)
{
  if(!initialised || key == NULL)
    return 0;
  return find_entry(key) != NULL ? 1 : 0;
}

int cache_send(int client_sock, const char *key)
{
  if(!initialised || key == NULL)
  {
    errno = EINVAL;
    return -1;
  }

  const struct cache_entry *entry = find_entry(key);
  if(entry == NULL)
  {
    errno = ENOENT;
    return -1;
  }

  const unsigned char *p = entry->data;
  size_t remaining = entry->size;
  while(remaining > 0U)
  {
    const ssize_t written = write(client_sock, p, remaining);
    if(written == -1)
    {
      if(errno == EINTR)
        continue;
      return -1;
    }
    p += (size_t)written;
    remaining -= (size_t)written;
  }

  return 0;
}
