#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include <unistd.h>
#include <arpa/inet.h>

#include "ftp.h"
#include "clientTCP.h"

#define BUF_SIZE 4096

/* server reply codes we care about */
#define DATA_ALREADY_OPEN 125
#define OPENING_DATA      150
#define COMMAND_OK        200
#define SERVICE_READY     220
#define TRANSFER_COMPLETE 226
#define PASSIVE_MODE      227
#define LOGGED_IN         230
#define FILE_ACTION_OK    250
#define NEED_PASSWORD     331

static int set_error(ftp_t *ftp, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(ftp->error, sizeof(ftp->error), fmt, ap);
    va_end(ap);
    return -1;
}

/* code is -1 if the server closed the connection */
static int bad_reply(ftp_t *ftp, int code, const char *what) {
    if (code < 0)
        return set_error(ftp, "connection closed by the server while %s", what);
    return set_error(ftp, "server refused %s: \"%s\"", what, ftp->reply);
}

static int write_all(int fd, const char *buf, size_t len) {
    while (len > 0) {
        ssize_t n = write(fd, buf, len);
        if (n <= 0)
            return -1;
        buf += n;
        len -= n;
    }
    return 0;
}

static int read_line(ftp_t *ftp) {
    if (fgets(ftp->reply, sizeof(ftp->reply), ftp->reader) == NULL)
        return -1;

    /* line didn't fit in the buffer, skip the rest of it */
    if (strchr(ftp->reply, '\n') == NULL) {
        int c;
        do {
            c = fgetc(ftp->reader);
        } while (c != EOF && c != '\n');
    }

    ftp->reply[strcspn(ftp->reply, "\r\n")] = '\0';
    printf("< %s\n", ftp->reply);
    return 0;
}

/*
 * returns the reply code or -1.
 * replies with more than one line start with "xyz-" and the last one with "xyz "
 */
static int read_reply(ftp_t *ftp) {
    if (read_line(ftp) != 0)
        return -1;
    if (!isdigit((unsigned char) ftp->reply[0]) || !isdigit((unsigned char) ftp->reply[1]) ||
        !isdigit((unsigned char) ftp->reply[2]))
        return -1;

    char code[4];
    memcpy(code, ftp->reply, 3);
    code[3] = '\0';

    if (ftp->reply[3] == '-') {
        do {
            if (read_line(ftp) != 0)
                return -1;
        } while (strncmp(ftp->reply, code, 3) != 0 || ftp->reply[3] != ' ');
    }

    return atoi(code);
}

/* sends a command and returns the code of the reply */
static int send_command(ftp_t *ftp, const char *fmt, ...) {
    char cmd[FTP_LINE_MAX];
    va_list ap;

    va_start(ap, fmt);
    int len = vsnprintf(cmd, sizeof(cmd) - 2, fmt, ap);  /* -2 to fit the \r\n */
    va_end(ap);
    if (len < 0 || len >= (int) sizeof(cmd) - 2)
        return -1;

    if (strncmp(cmd, "PASS ", 5) == 0)
        printf("> PASS ****\n");
    else
        printf("> %s\n", cmd);

    strcat(cmd, "\r\n");
    if (write_all(ftp->socket, cmd, strlen(cmd)) != 0)
        return -1;

    return read_reply(ftp);
}

/* 227 Entering Passive Mode (h1,h2,h3,h4,p1,p2) -> ip h1.h2.h3.h4 and port p1*256+p2 */
static int parse_pasv(const char *reply, char *ip, size_t ip_size, int *port) {
    const char *s = reply + 3;
    while (*s != '\0' && !isdigit((unsigned char) *s))
        s++;

    int h1, h2, h3, h4, p1, p2;
    if (sscanf(s, "%d,%d,%d,%d,%d,%d", &h1, &h2, &h3, &h4, &p1, &p2) != 6)
        return -1;
    if (h1 < 0 || h1 > 255 || h2 < 0 || h2 > 255 || h3 < 0 || h3 > 255 ||
        h4 < 0 || h4 > 255 || p1 < 0 || p1 > 255 || p2 < 0 || p2 > 255)
        return -1;

    snprintf(ip, ip_size, "%d.%d.%d.%d", h1, h2, h3, h4);
    *port = p1 * 256 + p2;
    return 0;
}

/* reads the data socket into the file until the server closes it */
static int save_to_file(int fd, const char *filename, long long *bytes) {
    FILE *f = fopen(filename, "wb");
    if (f == NULL)
        return -1;

    char buf[BUF_SIZE];
    ssize_t n;
    int err = 0;
    *bytes = 0;

    while ((n = read(fd, buf, sizeof(buf))) > 0) {
        if (fwrite(buf, 1, n, f) != (size_t) n) {
            err = 1;
            break;
        }
        *bytes += n;
    }
    if (n < 0)
        err = 1;

    if (fclose(f) != 0)
        err = 1;
    return err ? -1 : 0;
}

int ftp_connect(ftp_t *ftp, const char *ip) {
    memset(ftp, 0, sizeof(*ftp));

    ftp->socket = tcp_connect(ip, FTP_PORT);
    if (ftp->socket < 0)
        return set_error(ftp, "could not connect to %s:%d", ip, FTP_PORT);

    ftp->reader = fdopen(ftp->socket, "r");
    if (ftp->reader == NULL) {
        close(ftp->socket);
        return set_error(ftp, "could not read from the control connection");
    }

    int code = read_reply(ftp);
    if (code != SERVICE_READY)
        return bad_reply(ftp, code, "the connection");
    return 0;
}

int ftp_login(ftp_t *ftp, const char *user, const char *password) {
    int code = send_command(ftp, "USER %s", user);
    if (code == NEED_PASSWORD)
        code = send_command(ftp, "PASS %s", password);

    if (code != LOGGED_IN)
        return bad_reply(ftp, code, "the login");
    return 0;
}

int ftp_binary_mode(ftp_t *ftp) {
    int code = send_command(ftp, "TYPE I");
    if (code != COMMAND_OK)
        return bad_reply(ftp, code, "binary mode");
    return 0;
}

int ftp_passive(ftp_t *ftp, int *data_socket) {
    int code = send_command(ftp, "PASV");
    if (code != PASSIVE_MODE)
        return bad_reply(ftp, code, "passive mode");

    char ip[INET_ADDRSTRLEN];
    int port;
    if (parse_pasv(ftp->reply, ip, sizeof(ip), &port) != 0)
        return set_error(ftp, "could not understand \"%s\"", ftp->reply);

    printf("Data connection: %s:%d\n", ip, port);
    *data_socket = tcp_connect(ip, port);
    if (*data_socket < 0)
        return set_error(ftp, "could not open the data connection to %s:%d", ip, port);
    return 0;
}

int ftp_retrieve(ftp_t *ftp, int data_socket, const char *path,
                 const char *local_file, long long *bytes) {
    int code = send_command(ftp, "RETR %s", path);
    if (code != OPENING_DATA && code != DATA_ALREADY_OPEN) {
        close(data_socket);
        return bad_reply(ftp, code, "to send the file");
    }

    int res = save_to_file(data_socket, local_file, bytes);

    /* close before reading the last reply, some servers wait for it */
    close(data_socket);

    if (res != 0)
        return set_error(ftp, "could not receive the file into '%s'", local_file);

    code = read_reply(ftp);
    if (code != TRANSFER_COMPLETE && code != FILE_ACTION_OK)
        return bad_reply(ftp, code, "to complete the transfer");
    return 0;
}

void ftp_quit(ftp_t *ftp) {
    send_command(ftp, "QUIT");  /* don't care about the answer here */
    fclose(ftp->reader);        /* closes the socket too */
}
