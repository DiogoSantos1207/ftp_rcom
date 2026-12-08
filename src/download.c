/**
 * download - downloads a single file from an FTP server.
 *
 * Usage: download ftp://[<user>:<password>@]<host>/<url-path>
 *
 * The file is saved in the current directory. If something fails, the
 * program says in which phase and exits with that phase's number.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <netdb.h>
#include <arpa/inet.h>

#include "url.h"
#include "getip.h"
#include "ftp.h"

/* Phases of the download; the number is also the exit code on failure */
enum phase {
    PHASE_ARGUMENTS = 1,
    PHASE_URL,
    PHASE_RESOLVE,
    PHASE_CONNECT,
    PHASE_LOGIN,
    PHASE_BINARY_MODE,
    PHASE_PASSIVE,
    PHASE_RETRIEVE,
};

static const char *phase_names[] = {
    [PHASE_ARGUMENTS]   = "arguments",
    [PHASE_URL]         = "URL parsing",
    [PHASE_RESOLVE]     = "host resolution",
    [PHASE_CONNECT]     = "connection",
    [PHASE_LOGIN]       = "login",
    [PHASE_BINARY_MODE] = "binary mode",
    [PHASE_PASSIVE]     = "passive mode",
    [PHASE_RETRIEVE]    = "retrieve",
};

static void fail(enum phase phase, const char *format, ...) {
    fprintf(stderr, "[FAILED: %s] ", phase_names[phase]);

    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);

    fprintf(stderr, "\n");
    exit(phase);
}

static void print_summary(const url_t *url, const char *ip) {
    printf("Host     : %s (%s)\n", url->host, ip);
    printf("User     : %s\n", url->user);
    printf("Path     : %s\n", url->path);
    printf("Filename : %s\n\n", url->filename);
}

int main(int argc, char *argv[]) {
    url_t url;
    char ip[INET_ADDRSTRLEN];
    ftp_t ftp;
    int data_socket;
    long long bytes;

    /* stdout is line buffered, so the log stays in order with the errors on stderr */
    setvbuf(stdout, NULL, _IOLBF, 0);

    if (argc != 2)
        fail(PHASE_ARGUMENTS, "usage: %s %s", argv[0], URL_FORMAT);

    if (parse_url(argv[1], &url) != 0)
        fail(PHASE_URL, "invalid URL '%s', expected %s", argv[1], URL_FORMAT);

    if (get_ip(url.host, ip, sizeof(ip)) != 0)
        fail(PHASE_RESOLVE, "could not find host '%s' (%s)", url.host, hstrerror(h_errno));

    print_summary(&url, ip);

    if (ftp_connect(&ftp, ip) != 0)
        fail(PHASE_CONNECT, "%s", ftp.error);

    if (ftp_login(&ftp, url.user, url.password) != 0)
        fail(PHASE_LOGIN, "%s", ftp.error);

    if (ftp_binary_mode(&ftp) != 0)
        fail(PHASE_BINARY_MODE, "%s", ftp.error);

    if (ftp_passive(&ftp, &data_socket) != 0)
        fail(PHASE_PASSIVE, "%s", ftp.error);

    if (ftp_retrieve(&ftp, data_socket, url.path, url.filename, &bytes) != 0)
        fail(PHASE_RETRIEVE, "%s", ftp.error);

    ftp_quit(&ftp);

    printf("\nSuccess: saved '%s' (%lld bytes)\n", url.filename, bytes);
    return 0;
}
