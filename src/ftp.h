#ifndef FTP_H
#define FTP_H

#include <stdio.h>

#define FTP_PORT 21
#define FTP_LINE_MAX 1024

/* An FTP session: the control connection plus the latest reply/error */
typedef struct {
    int socket;                 /* control connection */
    FILE *reader;               /* same socket, read line by line */
    char reply[FTP_LINE_MAX];   /* last line received from the server */
    char error[FTP_LINE_MAX];   /* why the last call failed */
} ftp_t;

/*
 * All functions return 0 on success and -1 on failure.
 * On failure, ftp->error describes what went wrong.
 */

/* Open the control connection to `ip` and wait for the welcome message */
int ftp_connect(ftp_t *ftp, const char *ip);

/* Log in with USER/PASS */
int ftp_login(ftp_t *ftp, const char *user, const char *password);

/* Transfer files byte for byte (TYPE I), so binary files are not altered */
int ftp_binary_mode(ftp_t *ftp);

/* Enter passive mode (PASV) and open the data connection to the server */
int ftp_passive(ftp_t *ftp, int *data_socket);

/* Download `path` (RETR) through `data_socket` into `local_file`. Closes `data_socket`. */
int ftp_retrieve(ftp_t *ftp, int data_socket, const char *path,
                 const char *local_file, long long *bytes);

/* Say goodbye (QUIT) and close the control connection */
void ftp_quit(ftp_t *ftp);

#endif
