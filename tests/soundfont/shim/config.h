// config.h – host test SoundFontů: jen CConfig::ParseOption, který používá
// CSoundFontManager::INIHandler (skutečný config.h táhne celé Munt).
#ifndef _config_h
#define _config_h
class CConfig
{
public:
	static bool ParseOption(const char* pString, bool* pOut);
	static bool ParseOption(const char* pString, int* pOut, bool bHex = false);
	static bool ParseOption(const char* pString, float* pOutFloat);
};
#endif
