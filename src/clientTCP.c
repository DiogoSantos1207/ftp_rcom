/**
 * Adapted from the FEUP example clientTCP.c ((C)2000-2021 FEUP): same
 * socket()/connect() sequence, with the address and port given as arguments
 * (instead of SERVER_ADDR/SERVER_PORT) so the same code opens both the FTP
 * control connection and the passive-mode data connection.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "clientTCP.h"

int tcp_connect(const char *ip, int port) {
    int sockfd;
    struct sockaddr_in server_addr;

    /*server address handling*/
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = inet_addr(ip);        /*32 bit Internet address network byte ordered*/
    server_addr.sin_port = htons((uint16_t) port);      /*server TCP port must be network byte ordered */

    /*open a TCP socket*/
    if ((sockfd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        perror("socket()");
        return -1;
    }
    /*connect to the server*/
    if (connect(sockfd, (struct sockaddr *) &server_addr, sizeof(server_addr)) < 0) {
        perror("connect()");
        close(sockfd);
        return -1;
    }
    return sockfd;
}
