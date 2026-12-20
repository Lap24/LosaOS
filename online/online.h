/* Losa OS - online services API (owner-sealed directory, see online/README.md) */
#pragma once
#include "losa.h"

typedef struct { char name[24], host[64]; int port; char purpose[48]; } OnlineServer;

int  online_servers(OnlineServer *out, int max);              /* parsed from /etc/online/servers.conf */
bool online_nic_present(char *desc, size_t n);                /* first PCI network controller          */
/* Returns 0 on success, <0 on failure. Until a NIC driver + TCP/IP stack is added to drivers/, this
 * returns -1 ("no network stack") - the rest of the OS already talks to this API. */
int  online_connect(const OnlineServer *s);
