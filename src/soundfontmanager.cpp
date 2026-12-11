//
// soundfontmanager.cpp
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

#include <circle/logger.h>
#include <circle/util.h>
#include <fatfs/ff.h>

#include <stdio.h>

#include <ini.h>

#include "config.h"
#include "soundfontmanager.h"
#include "utility.h"

LOGMODULE("soundfontmanager");
const char* const Disks[] = { "SD", "USB" };
const char SoundFontDirectory[] = "soundfonts";

// Four-character codes used throughout SoundFont RIFF structure
constexpr u32 FourCC(const char pFourCC[4])
{
	return pFourCC[3] << 24 | pFourCC[2] << 16 | pFourCC[1] << 8 | pFourCC[0];
}

constexpr u32 FourCCINAM = FourCC("INAM");
constexpr u32 FourCCINFO = FourCC("INFO");
constexpr u32 FourCCLIST = FourCC("LIST");
constexpr u32 FourCCRIFF = FourCC("RIFF");
constexpr u32 FourCCSFBK = FourCC("sfbk");

struct TSoundFontChunk
{
	u32 FourCC;
	u32 Size;
}
PACKED;

CSoundFontManager::CSoundFontManager()
	: m_nSoundFonts(0),
	  m_nGroups(0),
	  m_GroupFolders{},
	  m_GroupNames{},
	  m_GroupFirst{},
	  m_GroupCount{}
{
}

bool CSoundFontManager::ScanSoundFonts()
{
	// Clear existing SoundFont list entries
	for (size_t i = 0; i < m_nSoundFonts; ++i)
		m_SoundFontList[i] = TSoundFontListEntry();

	m_nSoundFonts = 0;
	m_nGroups = 0;

	DIR Dir;
	FILINFO FileInfo;
	FRESULT Result;
	CString DirectoryPath;

	// Loop over each disk
	for (auto pDisk : Disks)
	{
		DirectoryPath.Format("%s:%s", pDisk, SoundFontDirectory);

		// ACRSynth: files directly in soundfonts/ form the group "SoundFont"
		ScanDirectory(DirectoryPath, FindOrAddGroup(""));

		// ACRSynth: one level of subfolders, one group per folder
		Result = f_findfirst(&Dir, &FileInfo, DirectoryPath, "*");
		const bool bOpened = Result == FR_OK;
		while (Result == FR_OK && *FileInfo.fname)
		{
			if ((FileInfo.fattrib & AM_DIR) && !(FileInfo.fattrib & (AM_HID | AM_SYS)) && FileInfo.fname[0] != '.')
			{
				const size_t nGroup = FindOrAddGroup(FileInfo.fname);
				if (nGroup < MaxGroups)
				{
					CString FolderPath;
					FolderPath.Format("%s/%s", static_cast<const char*>(DirectoryPath), FileInfo.fname);
					ScanDirectory(FolderPath, nGroup);
				}
				else
					LOGWARN("Too many SoundFont folders; skipping \"%s\"", FileInfo.fname);
			}

			Result = f_findnext(&Dir, &FileInfo);
		}
		if (bOpened)
			f_closedir(&Dir);
	}

	if (m_nSoundFonts > 0)
	{
		// ACRSynth: drop empty groups, order them (root first, then A-Z) and sort
		// the SoundFonts by group and path, so each group is contiguous
		SortGroups();
		Utility::QSort(m_SoundFontList, SoundFontListComparator, 0, m_nSoundFonts - 1);

		for (size_t i = 0; i < m_nGroups; ++i)
			m_GroupCount[i] = 0;
		for (size_t i = m_nSoundFonts; i-- > 0;)
		{
			const size_t nGroup = m_SoundFontList[i].nGroup;
			m_GroupFirst[nGroup] = i;
			++m_GroupCount[nGroup];
		}

		LOGNOTE("%d SoundFonts found in %d groups:", m_nSoundFonts, m_nGroups);
		for (size_t i = 0; i < m_nSoundFonts; ++i)
			LOGNOTE("%d: [%s] %s (%s)", i, m_GroupNames[m_SoundFontList[i].nGroup], static_cast<const char*>(m_SoundFontList[i].Path), static_cast<const char*>(m_SoundFontList[i].Name));

		return true;
	}

	m_nGroups = 0;
	return false;
}

void CSoundFontManager::ScanDirectory(const char* pDirectoryPath, size_t nGroup)
{
	DIR Dir;
	FILINFO FileInfo;
	FRESULT Result = f_findfirst(&Dir, &FileInfo, pDirectoryPath, "*");
	const bool bOpened = Result == FR_OK;

	// Loop over each file in the directory
	while (Result == FR_OK && *FileInfo.fname && m_nSoundFonts < MaxSoundFonts)
	{
		// Ensure not directory, hidden, or system file
		if (!(FileInfo.fattrib & (AM_DIR | AM_HID | AM_SYS)))
		{
			// Assemble path
			CString SoundFontPath;
			SoundFontPath.Format("%s/%s", pDirectoryPath, FileInfo.fname);

			CheckSoundFont(SoundFontPath, FileInfo.fname, nGroup);
		}

		Result = f_findnext(&Dir, &FileInfo);
	}

	if (bOpened)
		f_closedir(&Dir);
}

size_t CSoundFontManager::FindOrAddGroup(const char* pFolderName)
{
	// The same folder on SD and USB is one group
	char Folder[MaxFolderNameLength];
	snprintf(Folder, sizeof(Folder), "%s", pFolderName);

	for (size_t i = 0; i < m_nGroups; ++i)
		if (strcasecmp(m_GroupFolders[i], Folder) == 0)
			return i;

	if (m_nGroups >= MaxGroups)
		return MaxGroups;

	strcpy(m_GroupFolders[m_nGroups], Folder);
	return m_nGroups++;
}

void CSoundFontManager::SortGroups()
{
	// Groups that contain SoundFonts, in display order: root ("") first, then A-Z
	size_t Counts[MaxGroups] = {};
	for (size_t i = 0; i < m_nSoundFonts; ++i)
		++Counts[m_SoundFontList[i].nGroup];

	size_t Order[MaxGroups];
	size_t nOrdered = 0;
	for (size_t i = 0; i < m_nGroups; ++i)
	{
		if (!Counts[i])
			continue;

		// Insertion sort ("" sorts before any name)
		size_t j = nOrdered++;
		for (; j > 0 && strcasecmp(m_GroupFolders[Order[j - 1]], m_GroupFolders[i]) > 0; --j)
			Order[j] = Order[j - 1];
		Order[j] = i;
	}

	size_t NewIndex[MaxGroups];
	char Folders[MaxGroups][MaxFolderNameLength];
	for (size_t i = 0; i < nOrdered; ++i)
	{
		NewIndex[Order[i]] = i;
		strcpy(Folders[i], m_GroupFolders[Order[i]]);
	}

	m_nGroups = nOrdered;
	for (size_t i = 0; i < m_nGroups; ++i)
	{
		strcpy(m_GroupFolders[i], Folders[i]);
		if (m_GroupFolders[i][0])
			snprintf(m_GroupNames[i], MaxGroupNameLength, "SF %s", m_GroupFolders[i]);
		else
			snprintf(m_GroupNames[i], MaxGroupNameLength, "SoundFont");
	}

	for (size_t i = 0; i < m_nSoundFonts; ++i)
		m_SoundFontList[i].nGroup = NewIndex[m_SoundFontList[i].nGroup];
}

const char* CSoundFontManager::GetGroupName(size_t nGroup) const
{
	return nGroup < m_nGroups ? m_GroupNames[nGroup] : nullptr;
}

size_t CSoundFontManager::GetGroupFirstSoundFont(size_t nGroup) const
{
	return nGroup < m_nGroups ? m_GroupFirst[nGroup] : 0;
}

size_t CSoundFontManager::GetGroupSoundFontCount(size_t nGroup) const
{
	return nGroup < m_nGroups ? m_GroupCount[nGroup] : 0;
}

size_t CSoundFontManager::GetSoundFontGroup(size_t nIndex) const
{
	return nIndex < m_nSoundFonts ? m_SoundFontList[nIndex].nGroup : 0;
}

const char* CSoundFontManager::GetSoundFontPath(size_t nIndex) const
{
	// Return the path if in-range
	return nIndex < m_nSoundFonts ? static_cast<const char*>(m_SoundFontList[nIndex].Path) : nullptr;
}

const char* CSoundFontManager::GetSoundFontName(size_t nIndex) const
{
	// Out of range
	if (nIndex >= m_nSoundFonts)
		return nullptr;

	// If name empty, return path
	if (m_SoundFontList[nIndex].Name.GetLength() == 0)
		return static_cast<const char*>(m_SoundFontList[nIndex].Path);

	return static_cast<const char*>(m_SoundFontList[nIndex].Name);
}

TFXProfile CSoundFontManager::GetSoundFontFXProfile(size_t nIndex) const
{
	TFXProfile FXProfile;

	const char* const pSoundFontPath = GetSoundFontPath(nIndex);
	if (!pSoundFontPath)
		return FXProfile;

	// +5 bytes in case we need to add an extension (4 chars + null terminator)
	const size_t nPathLength = strlen(pSoundFontPath) + 5;
	char PathBuffer[nPathLength];
	strcpy(PathBuffer, pSoundFontPath);

	// Replace file extension if present
	char* const pExtension = strrchr(PathBuffer, '.');
	if (pExtension)
		strcpy(pExtension, ".cfg");
	else
		strcat(PathBuffer, ".cfg");

	FIL File;
	if (f_open(&File, PathBuffer, FA_READ) != FR_OK)
		return FXProfile;

	// +1 byte for null terminator
	const UINT nSize = f_size(&File);
	char Buffer[nSize + 1];
	UINT nRead;

	if (f_read(&File, Buffer, nSize, &nRead) != FR_OK)
	{
		LOGERR("Error reading effects profile");
		f_close(&File);
		return FXProfile;
	}

	// Ensure null-terminated
	Buffer[nRead] = '\0';

	const int nResult = ini_parse_string(Buffer, INIHandler, &FXProfile);
	if (nResult > 0)
		LOGWARN("Effects profile parse error on line %d", nResult);

	f_close(&File);
	return FXProfile;
}

const char* CSoundFontManager::GetFirstValidSoundFontPath() const
{
	return m_nSoundFonts > 0 ? static_cast<const char*>(m_SoundFontList[0].Path) : nullptr;
}

void CSoundFontManager::CheckSoundFont(const char* pFullPath, const char* pFileName, size_t nGroup)
{
	FIL File;
	UINT nBytesRead;
	TSoundFontChunk Chunk;
	u32 nFourCC;
	u32 nInfoListChunkSize;
	char Name[MaxSoundFontNameLength];

	// Init with null terminator
	Name[0] = '\0';

	// Try to open file
	if (f_open(&File, pFullPath, FA_READ) != FR_OK)
		return;

#define CHECK_CHUNK_ID(EXPECTED_CHUNK_ID)                                                                \
	if (f_read(&File, &Chunk, sizeof(Chunk), &nBytesRead) != FR_OK || Chunk.FourCC != EXPECTED_CHUNK_ID) \
	{                                                                                                    \
		f_close(&File);                                                                                  \
		return;                                                                                          \
	}

#define CHECK_FORM_ID(EXPECTED_FORM_ID)                                                                \
	if (f_read(&File, &nFourCC, sizeof(nFourCC), &nBytesRead) != FR_OK || nFourCC != EXPECTED_FORM_ID) \
	{                                                                                                  \
		f_close(&File);                                                                                \
		return;                                                                                        \
	}

	CHECK_CHUNK_ID(FourCCRIFF);
	CHECK_FORM_ID(FourCCSFBK);
	CHECK_CHUNK_ID(FourCCLIST);
	CHECK_FORM_ID(FourCCINFO);

	#undef CHECK_CHUNK_ID
	#undef CHECK_FORM_ID

	// Loop over info list chunks and look for name chunk
	nInfoListChunkSize = Chunk.Size;
	size_t nTotalBytesRead = 4;

	while (nTotalBytesRead < nInfoListChunkSize && f_read(&File, &Chunk, sizeof(Chunk), &nBytesRead) == FR_OK)
	{
		nTotalBytesRead += nBytesRead;

		// Extract name
		if (Chunk.FourCC == FourCCINAM)
		{
			if (Chunk.Size <= sizeof(Name))
				f_read(&File, Name, Chunk.Size, &nBytesRead);

			break;
		}

		// Skip to start of next chunk
		else
			f_lseek(&File, f_tell(&File) + Chunk.Size);

		nTotalBytesRead += Chunk.Size;
	}

	// Clean up
	f_close(&File);

	TSoundFontListEntry& Entry = m_SoundFontList[m_nSoundFonts++];
	Entry.Path = pFullPath;
	Entry.nGroup = nGroup;

	// If we got a name, use it, otherwise fall back on filename
	if (Name[0] != '\0')
		Entry.Name = Name;
	else
		Entry.Name = pFileName;
}

inline bool CSoundFontManager::SoundFontListComparator(const TSoundFontListEntry& EntryA, const TSoundFontListEntry& EntryB)
{
	// ACRSynth: by group first, so each group's SoundFonts are contiguous
	if (EntryA.nGroup != EntryB.nGroup)
		return EntryA.nGroup < EntryB.nGroup;

	return strcasecmp(EntryA.Path, EntryB.Path) < 0;
}

int CSoundFontManager::INIHandler(void* pUser, const char* pSection, const char* pName, const char* pValue)
{
	TFXProfile* const pFXProfile = static_cast<TFXProfile*>(pUser);

	#define MATCH(NAME, TYPE, STRUCT_MEMBER)                            \
		if (!strcmp(NAME, pName))                                   \
		{                                                           \
			auto Temp = decltype(*pFXProfile->STRUCT_MEMBER){}; \
			if (CConfig::ParseOption(pValue, &Temp))            \
			{                                                   \
				pFXProfile->STRUCT_MEMBER = Temp;           \
				return 1;                                   \
			}                                                   \
			return 0;                                           \
		}

	MATCH("gain", float, nGain);

	MATCH("reverb", bool, bReverbActive);
	MATCH("reverb_damping", float, nReverbDamping);
	MATCH("reverb_level", float, nReverbLevel);
	MATCH("reverb_room_size", float, nReverbRoomSize);
	MATCH("reverb_width", float, nReverbWidth);

	MATCH("chorus", bool, bChorusActive);
	MATCH("chorus_depth", float, nChorusDepth);
	MATCH("chorus_level", float, nChorusLevel);
	MATCH("chorus_voices", int, nChorusVoices);
	MATCH("chorus_speed", float, nChorusSpeed);

	#undef MATCH
	return 0;
}
