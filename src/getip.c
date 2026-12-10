/* based on the getip.c example given in the lab */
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
