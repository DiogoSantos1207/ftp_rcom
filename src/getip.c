/**
 * Adapted from the FEUP example getip.c: the gethostbyname() lookup is the
 * same, turned into a function that returns the address instead of printing it.
 */
#include <stdio.h>
#include <netdb.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "getip.h"

int get_ip(const char *host, char *ip, size_t ipsize) {
    struct hostent *h;

    if ((h = gethostbyname(host)) == NULL)
        return -1;

    snprintf(ip, ipsize, "%s", inet_ntoa(*((struct in_addr *) h->h_addr)));
    return 0;
}
