/* mouse_dos.h: the mouse, through the driver that DOS has for it (interrupt 33h). It also has host.h's functions for the
 * mouse. A program that does not use them never calls the driver. */
#ifndef HOST_DOS_MOUSE_DOS_H
#define HOST_DOS_MOUSE_DOS_H

#include <stdbool.h>

#include "host/host.h"

/* Takes the next event of a button. Asks the driver when none waits, at most once a millisecond. */
bool mouse_dos_take(host_event_t *event);

/* Leaves the driver as its own reset does, for the screen as it is now. Harmless twice. */
void mouse_dos_stop(void);

#endif
