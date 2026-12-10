#include <ctype.h>
#include <string.h>
#include <strings.h>

#include "url.h"

static int hex_value(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

/* copies len chars from src to dst and decodes the %XX escapes (ex: %20 -> space) */
static int decode(char *dst, size_t dst_size, const char *src, size_t len) {
    size_t j = 0;

    for (size_t i = 0; i < len; i++) {
        char c = src[i];

        if (c == '%') {
            if (i + 2 >= len)
                return -1;
            int hi = hex_value(src[i + 1]);
            int lo = hex_value(src[i + 2]);
            if (hi < 0 || lo < 0)
                return -1;
            c = (char) (hi * 16 + lo);
            i += 2;
        }

        if (j + 1 >= dst_size)
            return -1;
        dst[j++] = c;
    }

    dst[j] = '\0';
    return 0;
}

/* user:password (password is optional) */
static int parse_login(const char *s, size_t len, url_t *url) {
    const char *colon = memchr(s, ':', len);

    if (colon == NULL) {
        url->password[0] = '\0';
        return decode(url->user, sizeof(url->user), s, len);
    }

    size_t user_len = colon - s;
    if (decode(url->user, sizeof(url->user), s, user_len) != 0)
        return -1;
    return decode(url->password, sizeof(url->password), colon + 1, len - user_len - 1);
}

/* [user:password@]host */
static int parse_host(const char *s, size_t len, url_t *url) {
    /* use the last @ because the password can have an @ in it */
    const char *at = NULL;
    for (size_t i = 0; i < len; i++)
        if (s[i] == '@')
            at = s + i;

    const char *host = s;
    if (at == NULL) {
        strcpy(url->user, "anonymous");
        strcpy(url->password, "anonymous@");
    } else {
        if (parse_login(s, at - s, url) != 0)
            return -1;
        host = at + 1;
    }

    size_t host_len = len - (host - s);
    if (url->user[0] == '\0' || host_len == 0)
        return -1;
    return decode(url->host, sizeof(url->host), host, host_len);
}

static int parse_path(const char *s, url_t *url) {
    /* ignore ";type=X" at the end, we always use binary mode anyway */
    size_t len = strcspn(s, ";");
    if (decode(url->path, sizeof(url->path), s, len) != 0)
        return -1;

    const char *name = strrchr(url->path, '/');
    name = name ? name + 1 : url->path;

    /* has to be a file, not a directory */
    if (name[0] == '\0' || strlen(name) >= sizeof(url->filename))
        return -1;
    strcpy(url->filename, name);
    return 0;
}

int parse_url(const char *text, url_t *url) {
    memset(url, 0, sizeof(*url));

    if (strncasecmp(text, "ftp://", 6) != 0)
        return -1;
    text += 6;

    const char *slash = strchr(text, '/');
    if (slash == NULL)
        return -1;

    if (parse_host(text, slash - text, url) != 0)
        return -1;
    return parse_path(slash + 1, url);
}
