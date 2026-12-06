/* Náhrada POSIX <unistd.h> pro MSVC */
#pragma once
#include <io.h>
#ifndef R_OK
#define R_OK 4
#endif
#define access _access
