// ACRSynth: newlib v Circle nemá sys/ioctl.h; ioctl() (FIONBIO u socketů) je
// deklarované v pd_net.h, náhrada v src/synth/pd/pdcompat.c vrací -1.
#include "../pd_net.h"
