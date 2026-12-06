// SPDX-License-Identifier: AGPL-3.0-or-later
/* What a client may ask of a running bridge (POST /control on the HTTP port, http.h). A pure function: the bridge
 * applies it (screencast_bridge.c), test/control.test.ts tests it.
 *
 *   POST /control?stop=1[&network=down]   ends every stream and the bridge; with network=down the network mod's link goes
 *                                         down too, whatever leave_up says
 */
#ifndef TG_SCREENCAST_CONTROL_H
#define TG_SCREENCAST_CONTROL_H

#include <stddef.h>

typedef struct {
    int stop;
    int link_down;
} control_t;

/* The query of a POST /control request: 0, or -1 with the reason in why (nothing is applied then). */
int control_parse(const char *req, size_t n, control_t *c, char *why, size_t wn);

#endif
