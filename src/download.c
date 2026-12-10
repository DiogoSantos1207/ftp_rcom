/* usage: ./download ftp://[<user>:<password>@]<host>/<url-path> */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <netdb.h>
#include <arpa/inet.h>

#include "url.h"
#include "getip.h"
#include "ftp.h"

/* each step has its own exit code so we know where it failed */
enum {
    ERR_ARGS = 1,
    ERR_URL,
    ERR_RESOLVE,
    ERR_CONNECT,
    ERR_LOGIN,
    ERR_BINARY,
    ERR_PASSIVE,
    ERR_RETRIEVE
};

static const char *step_names[] = {
    "", "arguments", "URL parsing", "host resolution", "connection",
    "login", "binary mode", "passive mode", "retrieve"
};

static void fail(int step, const char *fmt, ...) {
    va_list ap;

    fprintf(stderr, "[FAILED: %s] ", step_names[step]);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fprintf(stderr, "\n");

    exit(step);
}

int main(int argc, char *argv[]) {
    url_t url;
    char ip[INET_ADDRSTRLEN];
    ftp_t ftp;
    int data_socket;
    long long bytes;

    /* so the prints don't get mixed up with stderr */
    setvbuf(stdout, NULL, _IOLBF, 0);

    if (argc != 2)
        fail(ERR_ARGS, "usage: %s %s", argv[0], URL_FORMAT);

    if (parse_url(argv[1], &url) != 0)
        fail(ERR_URL, "invalid URL '%s', expected %s", argv[1], URL_FORMAT);

    if (get_ip(url.host, ip, sizeof(ip)) != 0)
        fail(ERR_RESOLVE, "could not find host '%s' (%s)", url.host, hstrerror(h_errno));

    printf("Host     : %s (%s)\n", url.host, ip);
    printf("User     : %s\n", url.user);
    printf("Path     : %s\n", url.path);
    printf("Filename : %s\n\n", url.filename);

    if (ftp_connect(&ftp, ip) != 0)
        fail(ERR_CONNECT, "%s", ftp.error);

    if (ftp_login(&ftp, url.user, url.password) != 0)
        fail(ERR_LOGIN, "%s", ftp.error);

    if (ftp_binary_mode(&ftp) != 0)
        fail(ERR_BINARY, "%s", ftp.error);

    if (ftp_passive(&ftp, &data_socket) != 0)
        fail(ERR_PASSIVE, "%s", ftp.error);

    if (ftp_retrieve(&ftp, data_socket, url.path, url.filename, &bytes) != 0)
        fail(ERR_RETRIEVE, "%s", ftp.error);

    ftp_quit(&ftp);

    printf("\nSuccess: saved '%s' (%lld bytes)\n", url.filename, bytes);
    return 0;
}
