#ifndef URL_H
#define URL_H

#define URL_FORMAT "ftp://[<user>:<password>@]<host>/<url-path>"

#define URL_FIELD_MAX 256
#define URL_PATH_MAX 1024

typedef struct {
    char user[URL_FIELD_MAX];
    char password[URL_FIELD_MAX];
    char host[URL_FIELD_MAX];
    char path[URL_PATH_MAX];      /* path on the server, e.g. "pub/README" */
    char filename[URL_FIELD_MAX]; /* last part of the path, e.g. "README" */
} url_t;

/**
 * Split an FTP URL (RFC1738) into its parts.
 * Without "<user>:<password>@" the anonymous login is used.
 * Returns 0 on success, -1 if the URL is invalid.
 */
int parse_url(const char *text, url_t *url);

#endif
