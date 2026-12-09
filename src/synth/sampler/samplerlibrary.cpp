//
// samplerlibrary.cpp
//
// ACRSynth: engine Sampler – katalog obrazů (společná část, viz samplerlibrary.h).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#include "synth/sampler/samplerlibrary.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace
{
	bool HasExtension(const std::string& Name, const char* const* pExtensions)
	{
		const size_t nDot = Name.rfind('.');
		if (nDot == std::string::npos)
			return false;
		std::string Ext = Name.substr(nDot + 1);
		for (char& c : Ext)
			c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		for (; *pExtensions; ++pExtensions)
			if (Ext == *pExtensions)
				return true;
		return false;
	}

	const char* const ImageExtensions[] = {"iso", "img", "hda", "hds", "bin", "e4b", "eb4", "e3b", "e3x", "esi", nullptr};
}

CSamplerLibrary::CSamplerLibrary()
	: m_pStorage(nullptr),
	  m_nSelected(0),
	  m_nFile(0),
	  m_nOpenImage(-1),
	  m_nImageSize(0),
	  m_nLastRequired(0)
{
}

CSamplerLibrary::~CSamplerLibrary()
{
	CloseImage();
}

size_t CSamplerLibrary::Scan(CSamplerStorage* pStorage, const char* pDirectory)
{
	CloseImage();
	m_pStorage = pStorage;
	m_Directory = pDirectory;
	m_Images.clear();
	m_Variants.clear();
	m_Presets.clear();

	std::vector<std::string> Names;
	if (!pStorage || !pStorage->List(pDirectory, Names))
		return 0;

	std::sort(Names.begin(), Names.end());
	for (const std::string& Name : Names)
	{
		if (!HasExtension(Name, ImageExtensions) || m_Images.size() >= 0xFFFF)
			continue;
		TImage Image;
		Image.Path = m_Directory + "/" + Name;
		const size_t nDot = Name.rfind('.');
		Image.Stem = Name.substr(0, nDot);
		Image.nSize = 0;
		m_Images.push_back(Image);
	}

	for (uint16_t i = 0; i < m_Images.size(); ++i)
	{
		if (!OpenImage(i))
			continue;
		const size_t nBefore = m_Variants.size();
		ScanEmu(i);
		if (m_Variants.size() == nBefore)
			ScanAkai(i);
	}
	CloseImage();

	// Více obrazů: zkratka obrazu před názvem svazku / banky
	if (m_Images.size() > 1)
		for (TVariant& Variant : m_Variants)
		{
			char Name[sizeof(Variant.Name)];
			snprintf(Name, sizeof(Name), "%.6s %s", m_Images[Variant.nImage].Stem.c_str(), Variant.Name);
			memcpy(Variant.Name, Name, sizeof(Name));
		}

	m_nSelected = 0;
	return m_Variants.size();
}

void CSamplerLibrary::AddVariant(const TVariant& Variant)
{
	if (m_Variants.size() < 1000)
		m_Variants.push_back(Variant);
}

const char* CSamplerLibrary::GetVariantName(size_t nIndex) const
{
	return nIndex < m_Variants.size() ? m_Variants[nIndex].Name : "";
}

TSamplerFormat CSamplerLibrary::GetVariantFormat(size_t nIndex) const
{
	return nIndex < m_Variants.size() ? m_Variants[nIndex].Format : TSamplerFormat::Akai;
}

const char* CSamplerLibrary::GetPresetName(size_t nIndex) const
{
	return nIndex < m_Presets.size() ? m_Presets[nIndex].Name : "";
}

bool CSamplerLibrary::OpenImage(uint16_t nImage)
{
	if (m_nOpenImage == nImage && m_nFile)
		return true;
	CloseImage();
	if (nImage >= m_Images.size())
		return false;
	uint64_t nSize = 0;
	m_nFile = m_pStorage->Open(m_Images[nImage].Path.c_str(), nSize);
	if (!m_nFile)
		return false;
	m_nOpenImage = nImage;
	m_nImageSize = nSize;
	m_Images[nImage].nSize = nSize;
	return true;
}

void CSamplerLibrary::CloseImage()
{
	if (m_nFile && m_pStorage)
		m_pStorage->Close(m_nFile);
	m_nFile = 0;
	m_nOpenImage = -1;
	m_nImageSize = 0;
}

bool CSamplerLibrary::ReadAt(uint64_t nOffset, void* pBuffer, size_t nSize)
{
	if (!m_nFile || nOffset + nSize > m_nImageSize)
		return false;
	return m_pStorage->Read(m_nFile, nOffset, pBuffer, nSize);
}

bool CSamplerLibrary::SelectVariant(size_t nIndex)
{
	if (nIndex >= m_Variants.size())
		return false;
	const TVariant& Variant = m_Variants[nIndex];
	if (!OpenImage(Variant.nImage))
		return false;

	std::vector<TPreset> Old;
	Old.swap(m_Presets);
	const bool bOk = Variant.Format == TSamplerFormat::Akai ? ListAkai(Variant) : ListEmu(Variant);
	if (!bOk || m_Presets.empty())
	{
		m_Presets.swap(Old);
		return false;
	}
	m_nSelected = nIndex;
	return true;
}

TSamplerProgram* CSamplerLibrary::LoadPreset(size_t nIndex, size_t nMaxBytes, const char*& pError)
{
	pError = nullptr;
	m_nLastRequired = 0;
	if (m_nSelected >= m_Variants.size() || nIndex >= m_Presets.size())
	{
		pError = "No such program";
		return nullptr;
	}
	const TVariant& Variant = m_Variants[m_nSelected];
	if (!OpenImage(Variant.nImage))
	{
		pError = "Cannot open image";
		return nullptr;
	}
	TSamplerProgram* pProgram = Variant.Format == TSamplerFormat::Akai ? LoadAkai(Variant, m_Presets[nIndex], nMaxBytes, pError)
	                                                                   : LoadEmu(Variant, m_Presets[nIndex], nMaxBytes, pError);
	if (!pProgram && !pError)
		pError = "Cannot read program";
	return pProgram;
}
