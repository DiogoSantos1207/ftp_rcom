/**
 * Parsing of FTP URLs (RFC1738):  ftp://[<user>:<password>@]<host>/<url-path>
 */
#include <ctype.h>
#include <string.h>
#include <strings.h>

#include "url.h"

#define URL_PREFIX "ftp://"
#define ANONYMOUS_USER "anonymous"
#define ANONYMOUS_PASSWORD "anonymous@"

static int hex_value(char c) {
    if (isdigit((unsigned char) c)) return c - '0';
    c = (char) tolower((unsigned char) c);
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

/*
 * Copy `length` chars of `src` into `dst`, decoding "%XX" escapes
 * (URLs write special characters this way, e.g. "%20" is a space).
 */
static int copy_decoded(char *dst, size_t dst_size, const char *src, size_t length) {
    size_t out = 0;

    for (size_t in = 0; in < length; in++) {
        char c = src[in];

        if (c == '%') {
            if (in + 2 >= length) return -1;
            int high = hex_value(src[in + 1]);
            int low = hex_value(src[in + 2]);
            if (high < 0 || low < 0) return -1;
            c = (char) (high * 16 + low);
            in += 2;
        }

        if (out + 1 >= dst_size) return -1;
        dst[out++] = c;
    }

    dst[out] = '\0';
    return 0;
}

/* "<user>:<password>" (the password may be missing) */
static int parse_credentials(const char *text, size_t length, url_t *url) {
    const char *colon = memchr(text, ':', length);

    if (colon == NULL) {
        url->password[0] = '\0';
        return copy_decoded(url->user, sizeof(url->user), text, length);
    }

    size_t user_length = (size_t) (colon - text);
    size_t password_length = length - user_length - 1;

    if (copy_decoded(url->user, sizeof(url->user), text, user_length) != 0) return -1;
    return copy_decoded(url->password, sizeof(url->password), colon + 1, password_length);
}

/* "[<user>:<password>@]<host>" */
static int parse_authority(const char *text, size_t length, url_t *url) {
    /* The last '@' separates the login from the host, since a password may contain '@' */
    const char *at = NULL;
    for (size_t i = 0; i < length; i++)
        if (text[i] == '@') at = &text[i];

    const char *host = text;
    if (at == NULL) {
        strcpy(url->user, ANONYMOUS_USER);
        strcpy(url->password, ANONYMOUS_PASSWORD);
    } else {
        if (parse_credentials(text, (size_t) (at - text), url) != 0) return -1;
        host = at + 1;
    }

    size_t host_length = length - (size_t) (host - text);
    if (url->user[0] == '\0' || host_length == 0) return -1;
    return copy_decoded(url->host, sizeof(url->host), host, host_length);
}

/* "<url-path>", which must name a file, not a directory */
static int parse_path(const char *text, url_t *url) {
    /* RFC1738 allows a ";type=X" suffix; it is ignored since we always transfer in binary */
    size_t length = strcspn(text, ";");
    if (copy_decoded(url->path, sizeof(url->path), text, length) != 0) return -1;

    const char *last_slash = strrchr(url->path, '/');
    const char *filename = last_slash ? last_slash + 1 : url->path;

    if (filename[0] == '\0' || strlen(filename) >= sizeof(url->filename)) return -1;
    strcpy(url->filename, filename);
    return 0;
}

int parse_url(const char *text, url_t *url) {
    memset(url, 0, sizeof(*url));

    if (strncasecmp(text, URL_PREFIX, strlen(URL_PREFIX)) != 0) return -1;
    const char *authority = text + strlen(URL_PREFIX);

    const char *slash = strchr(authority, '/');
    if (slash == NULL) return -1;

    if (parse_authority(authority, (size_t) (slash - authority), url) != 0) return -1;
    return parse_path(slash + 1, url);
}
