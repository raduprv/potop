// The files WreckingBall reads (its numbers, shaders, pictures) on a
// phone: they come packed in the APK, where only SDL can read them, and
// are laid out in the program's own folder the first time it starts (and
// after each update); that folder becomes the working directory, so
// everything else reads and writes as on the desktop.

#ifndef WB_FILES_H
#define WB_FILES_H

#include <stdbool.h>

// Not on a phone: nothing done, true. false: they could not be laid out
bool wb_files_unpack(void);

#endif
