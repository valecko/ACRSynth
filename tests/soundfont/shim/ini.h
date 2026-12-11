// ini.h – host test SoundFontů: jen deklarace z inih (efektové profily .cfg test nečte)
#ifndef _ini_h
#define _ini_h
typedef int (*ini_handler)(void* user, const char* section, const char* name, const char* value);
int ini_parse_string(const char* string, ini_handler handler, void* user);
#endif
