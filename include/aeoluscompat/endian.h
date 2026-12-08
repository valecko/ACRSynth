//
// endian.h
//
// ACRSynth: replacement for the glibc header <endian.h> included by Aeolus
// global.h. Neither newlib (aarch64-none-elf) nor MinGW-w64 provides it; both
// targets (Raspberry Pi 3 AArch64, Windows x86-64) are little endian. Only on
// the include path of the Aeolus sources (-I include/aeoluscompat).
//

#ifndef _aeoluscompat_endian_h
#define _aeoluscompat_endian_h

#ifndef __LITTLE_ENDIAN
#define __LITTLE_ENDIAN 1234
#endif
#ifndef __BIG_ENDIAN
#define __BIG_ENDIAN 4321
#endif
#ifndef __BYTE_ORDER
#define __BYTE_ORDER __LITTLE_ENDIAN
#endif

#endif
