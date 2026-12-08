/**
 * FTP client protocol (RFC959): just what is needed to download one file.
 *
 * Commands are text lines sent on the control connection; each one gets a
 * reply starting with a 3-digit code. The file itself arrives on a separate
 * data connection, which the server closes when the file ends.
 */
#include <ctype.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>

#include "ftp.h"
#include "clientTCP.h"

#define BUFFER_SIZE 4096

/* Reply codes used (RFC959, section 4.2.2) */
enum reply_code {
    REPLY_DATA_ALREADY_OPEN   = 125,
    REPLY_OPENING_DATA        = 150,
    REPLY_COMMAND_OK          = 200,
    REPLY_SERVICE_READY       = 220,
    REPLY_GOODBYE             = 221,
    REPLY_TRANSFER_COMPLETE   = 226,
    REPLY_PASSIVE_MODE        = 227,
    REPLY_LOGGED_IN           = 230,
    REPLY_FILE_ACTION_OK      = 250,
    REPLY_NEED_PASSWORD       = 331,
};

/* ------------------------------------------------------------------ */
/* Errors                                                              */
/* ------------------------------------------------------------------ */

static int set_error(ftp_t *ftp, const char *format, ...) {
    va_list args;
    va_start(args, format);
    vsnprintf(ftp->error, sizeof(ftp->error), format, args);
    va_end(args);
    return -1;
}

/* The server answered with a code we did not expect (or did not answer) */
static int unexpected_reply(ftp_t *ftp, int code, const char *action) {
    if (code < 0)
        return set_error(ftp, "connection closed by the server while %s", action);
    return set_error(ftp, "server refused %s: \"%s\"", action, ftp->reply);
}

/* ------------------------------------------------------------------ */
/* Sending commands and reading replies                                */
/* ------------------------------------------------------------------ */

static int write_all(int socket, const char *data, size_t length) {
    while (length > 0) {
        ssize_t written = write(socket, data, length);
        if (written <= 0) return -1;
        data += written;
        length -= (size_t) written;
    }
    return 0;
}

/* Read one line into ftp->reply, without the "\r\n" */
static int read_line(ftp_t *ftp) {
    if (fgets(ftp->reply, sizeof(ftp->reply), ftp->reader) == NULL) return -1;

    bool line_too_long = strchr(ftp->reply, '\n') == NULL;
    if (line_too_long) {
        int c;
        while ((c = fgetc(ftp->reader)) != EOF && c != '\n') {}
    }

    ftp->reply[strcspn(ftp->reply, "\r\n")] = '\0';
    printf("< %s\n", ftp->reply);
    return 0;
}

static bool starts_with_code(const char *line) {
    return isdigit((unsigned char) line[0]) &&
           isdigit((unsigned char) line[1]) &&
           isdigit((unsigned char) line[2]);
}

/*
 * Read a reply and return its code, or -1 if the connection was lost.
 *
 * A reply is usually one line, "230 Login successful.". Longer replies use
 * "230-" on every line except the last one, which uses "230 " (RFC959 4.2).
 */
static int read_reply(ftp_t *ftp) {
    if (read_line(ftp) != 0 || !starts_with_code(ftp->reply)) return -1;

    char code[4];
    memcpy(code, ftp->reply, 3);
    code[3] = '\0';

    bool more_lines = ftp->reply[3] == '-';
    while (more_lines) {
        if (read_line(ftp) != 0) return -1;
        more_lines = !(strncmp(ftp->reply, code, 3) == 0 && ftp->reply[3] == ' ');
    }

    return atoi(code);
}

/* Send a command (printf-style, e.g. "USER %s") and return the reply code */
static int send_command(ftp_t *ftp, const char *format, ...) {
    char line[FTP_LINE_MAX];

    va_list args;
    va_start(args, format);
    int length = vsnprintf(line, sizeof(line) - 2, format, args);  /* room for "\r\n" */
    va_end(args);
    if (length < 0 || (size_t) length >= sizeof(line) - 2) return -1;

    bool is_password = strncmp(line, "PASS ", 5) == 0;
    printf("> %s\n", is_password ? "PASS ****" : line);

    strcat(line, "\r\n");  /* every FTP command ends in CRLF */
    if (write_all(ftp->socket, line, strlen(line)) != 0) return -1;

    return read_reply(ftp);
}

/* ------------------------------------------------------------------ */
/* Passive mode                                                        */
/* ------------------------------------------------------------------ */

static bool is_byte(int n) {
    return n >= 0 && n <= 255;
}

/*
 * "227 Entering Passive Mode (h1,h2,h3,h4,p1,p2)" means the server waits for
 * the data connection at IP h1.h2.h3.h4, port p1*256 + p2 (the port is sent
 * as its two bytes).
 */
static int parse_passive_reply(const char *reply, char *ip, size_t ip_size, int *port) {
    const char *numbers = reply + 3;
    while (*numbers != '\0' && !isdigit((unsigned char) *numbers))
        numbers++;  /* skip " Entering Passive Mode (" */

    int h1, h2, h3, h4, p1, p2;
    if (sscanf(numbers, "%d,%d,%d,%d,%d,%d", &h1, &h2, &h3, &h4, &p1, &p2) != 6) return -1;
    if (!is_byte(h1) || !is_byte(h2) || !is_byte(h3) || !is_byte(h4) ||
        !is_byte(p1) || !is_byte(p2))
        return -1;

    snprintf(ip, ip_size, "%d.%d.%d.%d", h1, h2, h3, h4);
    *port = p1 * 256 + p2;
    return 0;
}

/* ------------------------------------------------------------------ */
/* Receiving the file                                                  */
/* ------------------------------------------------------------------ */

/* Copy everything from `socket` into a new file, until the server closes it */
static int save_to_file(int socket, const char *filename, long long *bytes) {
    FILE *file = fopen(filename, "wb");
    if (file == NULL) return -1;

    char buffer[BUFFER_SIZE];
    ssize_t received;
    bool ok = true;
    *bytes = 0;

    while (ok && (received = read(socket, buffer, sizeof(buffer))) > 0) {
        ok = fwrite(buffer, 1, (size_t) received, file) == (size_t) received;
        *bytes += received;
    }

    if (received < 0) ok = false;
    if (fclose(file) != 0) ok = false;
    return ok ? 0 : -1;
}

/* ------------------------------------------------------------------ */
/* Public functions                                                    */
/* ------------------------------------------------------------------ */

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
    if (code != REPLY_SERVICE_READY)
        return unexpected_reply(ftp, code, "the connection");

    return 0;
}

int ftp_login(ftp_t *ftp, const char *user, const char *password) {
    int code = send_command(ftp, "USER %s", user);

    if (code == REPLY_NEED_PASSWORD)
        code = send_command(ftp, "PASS %s", password);

    if (code != REPLY_LOGGED_IN)
        return unexpected_reply(ftp, code, "the login");

    return 0;
}

int ftp_binary_mode(ftp_t *ftp) {
    int code = send_command(ftp, "TYPE I");
    if (code != REPLY_COMMAND_OK)
        return unexpected_reply(ftp, code, "binary mode");

    return 0;
}

int ftp_passive(ftp_t *ftp, int *data_socket) {
    int code = send_command(ftp, "PASV");
    if (code != REPLY_PASSIVE_MODE)
        return unexpected_reply(ftp, code, "passive mode");

    char ip[INET_ADDRSTRLEN];
    int port;
    if (parse_passive_reply(ftp->reply, ip, sizeof(ip), &port) != 0)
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
    if (code != REPLY_OPENING_DATA && code != REPLY_DATA_ALREADY_OPEN) {
        close(data_socket);
        return unexpected_reply(ftp, code, "to send the file");
    }

    /* The local file is only created once the server agreed to send it */
    int saved = save_to_file(data_socket, local_file, bytes);

    /* Close our side before waiting for the final reply: some servers only
     * confirm the transfer once both sides have closed the data connection */
    close(data_socket);

    if (saved != 0)
        return set_error(ftp, "could not receive the file into '%s'", local_file);

    code = read_reply(ftp);
    if (code != REPLY_TRANSFER_COMPLETE && code != REPLY_FILE_ACTION_OK)
        return unexpected_reply(ftp, code, "to complete the transfer");

    return 0;
}

void ftp_quit(ftp_t *ftp) {
    /* The file is already saved, so the answer to QUIT does not matter */
    send_command(ftp, "QUIT");
    fclose(ftp->reader);  /* also closes ftp->socket */
}
