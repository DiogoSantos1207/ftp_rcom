#ifndef FTP_H
#define FTP_H

#include <stdio.h>

#define FTP_PORT 21
#define FTP_LINE_MAX 1024

typedef struct {
    int socket;                 /* control connection */
    FILE *reader;               /* to read the socket line by line */
    char reply[FTP_LINE_MAX];   /* last line the server sent */
    char error[FTP_LINE_MAX];   /* error message when something fails */
} ftp_t;

/* all of these return 0 on success, -1 on error (message in ftp->error) */
int ftp_connect(ftp_t *ftp, const char *ip);
int ftp_login(ftp_t *ftp, const char *user, const char *password);
int ftp_binary_mode(ftp_t *ftp);
int ftp_passive(ftp_t *ftp, int *data_socket);
int ftp_retrieve(ftp_t *ftp, int data_socket, const char *path,
                 const char *local_file, long long *bytes);
void ftp_quit(ftp_t *ftp);

#endif
