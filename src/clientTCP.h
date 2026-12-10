#ifndef CLIENT_TCP_H
#define CLIENT_TCP_H

/* returns the socket fd or -1 */
int tcp_connect(const char *ip, int port);

#endif
