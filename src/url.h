#ifndef URL_H
#define URL_H

#define URL_FORMAT "ftp://[<user>:<password>@]<host>/<url-path>"

#define URL_FIELD_MAX 256
#define URL_PATH_MAX 1024

typedef struct {
    char user[URL_FIELD_MAX];
    char password[URL_FIELD_MAX];
    char host[URL_FIELD_MAX];
    char path[URL_PATH_MAX];      /* ex: pub/README */
    char filename[URL_FIELD_MAX]; /* ex: README */
} url_t;

/* returns 0 if ok, -1 if the url is invalid. uses anonymous login if there's no user */
int parse_url(const char *text, url_t *url);

#endif
