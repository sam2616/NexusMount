#ifndef SM_PS4PKG_H
#define SM_PS4PKG_H

#include <stdbool.h>

/* PS4 PKG from USB ("ps4mount" mode): PS4 fake PKGs found on the connected drives are played
 * from the drive without being installed. The code is PS4Mount 0.8.0 by gasb07 (GPL-3.0-or-later),
 * run as one thread inside NexusMount. Its web panel listens on port 8770. */

// Start the thread (scans the drives, serves the panel). Returns false when it could not start.
bool nm_ps4pkg_start(void);
// Unmount every game this thread mounted and stop it. Waits for the thread.
void nm_ps4pkg_stop(void);
// True while the thread runs ("Stop" in the panel ends it until the next payload start).
bool nm_ps4pkg_running(void);
// True when title_id is one of the games this thread keeps in the library, or an add-on of one.
bool nm_ps4pkg_owns_title(const char *title_id);

#endif
