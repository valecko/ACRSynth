//
// propertiesfatfsfile.h – ACRSynth for Windows: stand-in for Circle's Properties
// addon as used by MiniSynth Pi's CPatch ("Name=Value" lines), on the FatFs shim.
//

#ifndef _properties_propertiesfatfsfile_h
#define _properties_propertiesfatfsfile_h

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

#include <circle/types.h>
#include <fatfs/ff.h>

class CPropertiesFatFsFile
{
public:
	CPropertiesFatFsFile(const char* pFileName, FATFS* pFileSystem) : m_FileName(pFileName) { (void)pFileSystem; }

	boolean Load()
	{
		RemoveAll();
		char Path[512];
		FILE* f = fopen(ACR_MapPath(m_FileName.c_str(), Path, sizeof(Path)), "r");
		if (!f)
			return FALSE;
		char Line[256];
		while (fgets(Line, sizeof(Line), f))
		{
			Line[strcspn(Line, "\r\n")] = 0;
			if (Line[0] == '#')
				continue;
			char* pEq = strchr(Line, '=');
			if (!pEq)
				continue;
			*pEq = 0;
			m_Map[Line] = pEq + 1;
		}
		fclose(f);
		return TRUE;
	}

	boolean Save()
	{
		char Path[512];
		FILE* f = fopen(ACR_MapPath(m_FileName.c_str(), Path, sizeof(Path)), "w");
		if (!f)
			return FALSE;
		for (const auto& Entry : m_Map)
			fprintf(f, "%s=%s\n", Entry.first.c_str(), Entry.second.c_str());
		fclose(f);
		return TRUE;
	}

	void RemoveAll() { m_Map.clear(); }

	const char* GetString(const char* pName, const char* pDefault) const
	{
		auto it = m_Map.find(pName);
		return it == m_Map.end() ? pDefault : it->second.c_str();
	}

	unsigned GetNumber(const char* pName, unsigned nDefault) const
	{
		auto it = m_Map.find(pName);
		return it == m_Map.end() || it->second.empty() ? nDefault : static_cast<unsigned>(strtoul(it->second.c_str(), nullptr, 10));
	}

	void SetString(const char* pName, const char* pValue) { m_Map[pName] = pValue; }
	void SetNumber(const char* pName, unsigned nValue) { m_Map[pName] = std::to_string(nValue); }

private:
	std::string m_FileName;
	std::map<std::string, std::string> m_Map;
};

#endif
