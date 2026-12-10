#ifndef GETIP_H
#define GETIP_H

#include <stddef.h>

/* writes the IPv4 address of host into ip. returns 0 or -1 (h_errno set) */
int get_ip(const char *host, char *ip, size_t ipsize);

#endif
