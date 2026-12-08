#ifndef GETIP_H
#define GETIP_H

#include <stddef.h>

/**
 * Resolve `host` to a dotted IPv4 string written into `ip` (size `ipsize`).
 * Returns 0 on success, -1 on failure (h_errno is set by gethostbyname).
 */
int get_ip(const char *host, char *ip, size_t ipsize);

#endif
