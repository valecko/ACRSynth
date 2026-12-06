/* Náhrada POSIX <strings.h> pro MSVC */
#pragma once
#include <string.h>
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
