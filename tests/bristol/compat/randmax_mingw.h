/* Host test: RAND_MAX jako v MinGW (32767), vynuceno -include pro kopii Bristolu */
#include <stdlib.h>
#undef RAND_MAX
#define RAND_MAX 32767
