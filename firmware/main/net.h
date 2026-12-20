/* Wi-Fi, finding the frame on the network, the time, and calls to the mailbox. */
#pragma once

#include "pf_frame.h"

/* Once, before anything else here. */
esp_err_t pf_net_start(void);
int pf_net_scan(pf_network *out, int max);
pf_wifi_result pf_net_join(const char *name, const char *password, const atomic_bool *stop);
bool pf_net_status(int *rssi);
void pf_net_announce(const char *id, const char *name, char host[33]);
void pf_net_web(pf_web_call *call);
int64_t pf_net_time(void);
