#ifndef CLIENT_TCP_H
#define CLIENT_TCP_H

/**
 * Open a TCP connection to `ip`:`port`.
 * Returns the connected socket descriptor, or -1 on failure.
 */
int tcp_connect(const char *ip, int port);

#endif
