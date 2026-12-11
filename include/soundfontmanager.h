//
// soundfontmanager.h
//
// mt32-pi - A baremetal MIDI synthesizer for Raspberry Pi
// Copyright (C) 2020-2023 Dale Whinham <daleyo@gmail.com>
//
// This file is part of mt32-pi.
//
// mt32-pi is free software: you can redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the Free Software
// Foundation, either version 3 of the License, or (at your option) any later
// version.
//
// mt32-pi is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
// FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
// details.
//
// You should have received a copy of the GNU General Public License along with
// mt32-pi. If not, see <http://www.gnu.org/licenses/>.
//

#ifndef _soundfontmanager_h
#define _soundfontmanager_h

#include <circle/string.h>

#include "synth/fxprofile.h"

class CSoundFontManager
{
public:
	CSoundFontManager();
	~CSoundFontManager() = default;

	bool ScanSoundFonts();
	size_t GetSoundFontCount() const { return m_nSoundFonts; }
	const char* GetSoundFontPath(size_t nIndex) const;
	const char* GetSoundFontName(size_t nIndex) const;
	TFXProfile GetSoundFontFXProfile(size_t nIndex) const;
	const char* GetFirstValidSoundFontPath() const;

	// ACRSynth: SoundFont groups. Files directly in soundfonts/ form the group
	// "SoundFont", each subfolder soundfonts/<name>/ the group "SF <name>". The list
	// is sorted by group (root first, then folders A-Z) and path, so a group's
	// SoundFonts are contiguous. Each group is a separate engine entry in the menu.
	size_t GetGroupCount() const { return m_nGroups; }
	const char* GetGroupName(size_t nGroup) const;
	size_t GetGroupFirstSoundFont(size_t nGroup) const;
	size_t GetGroupSoundFontCount(size_t nGroup) const;
	size_t GetSoundFontGroup(size_t nIndex) const;

	static constexpr size_t MaxSoundFonts = 512;
	static constexpr size_t MaxGroups = 16;

private:
	struct TSoundFontListEntry
	{
		CString Name;
		CString Path;
		size_t nGroup;
	};

	static constexpr size_t MaxSoundFontNameLength = 256;
	// Folder name as found on disk / name shown in the menu (fits the OLED line)
	static constexpr size_t MaxFolderNameLength = 64;
	static constexpr size_t MaxGroupNameLength = 16;

	void ScanDirectory(const char* pDirectoryPath, size_t nGroup);
	size_t FindOrAddGroup(const char* pFolderName);
	void SortGroups();
	void CheckSoundFont(const char* pFullPath, const char* pFileName, size_t nGroup);

	size_t m_nSoundFonts;
	TSoundFontListEntry m_SoundFontList[MaxSoundFonts];

	// Fixed buffers: the menu keeps pointers to the group names across rescans
	size_t m_nGroups;
	char m_GroupFolders[MaxGroups][MaxFolderNameLength];
	char m_GroupNames[MaxGroups][MaxGroupNameLength];
	size_t m_GroupFirst[MaxGroups];
	size_t m_GroupCount[MaxGroups];

	static int INIHandler(void* pUser, const char* pSection, const char* pName, const char* pValue);
	inline static bool SoundFontListComparator(const TSoundFontListEntry& lhs, const TSoundFontListEntry& rhs);
};

#endif
