//
// samplerlibrary.h
//
// ACRSynth: engine Sampler – katalog obrazů CD / disků samplerů na SD kartě.
//  - Akai S1000 / S3000: obraz CD nebo disku (.iso, .img, .hda, .bin): oddíly,
//    svazky, programy, vzorky
//  - E-mu Emulator III (EIII / EIIIX / ESI): obrazy disků, banky
//  - E-mu Emulator IV / EOS: obrazy CD / disků, samostatné banky .e4b
// Varianta = svazek Akai / banka E-mu, preset = program Akai / preset E-mu.
// Načítá se líně: při startu jen seznam variant, při výběru varianty seznam
// presetů, vzorky až při výběru presetu (s limitem paměti).
// Formáty podle ConvertWithMoss (J. Moßgraber, LGPL-3.0), viz
// archive/src/sampler/README.md. Bez Circle (soubory přes CSamplerStorage).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _samplerlibrary_h
#define _samplerlibrary_h

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "synth/sampler/samplerprogram.h"

// Přístup k souborům (FatFs na Pi a ve Windows, stdio v host testu)
class CSamplerStorage
{
public:
	virtual ~CSamplerStorage() = default;
	// Vrací kladný identifikátor otevřeného souboru, 0 = chyba
	virtual int Open(const char* pPath, uint64_t& nSize) = 0;
	virtual bool Read(int nFile, uint64_t nOffset, void* pBuffer, size_t nSize) = 0;
	virtual void Close(int nFile) = 0;
	// Názvy souborů ve složce (bez podsložek)
	virtual bool List(const char* pDirectory, std::vector<std::string>& Names) = 0;
};

enum class TSamplerFormat : uint8_t
{
	Akai,     // S1000 / S3000 (formát programu podle typu souboru)
	Emu3,     // Emulator III / IIIX / ESI
	Emu4,     // Emulator IV / EOS (E4B)
};

class CSamplerLibrary
{
public:
	CSamplerLibrary();
	~CSamplerLibrary();

	// Projde složku s obrazy; vrací počet variant
	size_t Scan(CSamplerStorage* pStorage, const char* pDirectory);

	size_t GetVariantCount() const { return m_Variants.size(); }
	const char* GetVariantName(size_t nIndex) const;
	TSamplerFormat GetVariantFormat(size_t nIndex) const;

	// Načte seznam presetů varianty (názvy z obrazu)
	bool SelectVariant(size_t nIndex);
	size_t GetSelectedVariant() const { return m_nSelected; }
	size_t GetPresetCount() const { return m_Presets.size(); }
	const char* GetPresetName(size_t nIndex) const;

	// Načte preset vybrané varianty včetně vzorků. nMaxBytes = limit dat vzorků.
	// Při chybě nullptr a krátký důvod (anglicky, pro OLED) v pError.
	TSamplerProgram* LoadPreset(size_t nIndex, size_t nMaxBytes, const char*& pError);

	// Velikost dat vzorků presetu (bez načtení dat), 0 = neznámá
	size_t GetLastRequiredBytes() const { return m_nLastRequired; }

	// Pomocné čtení (formátové moduly)
	bool ReadAt(uint64_t nOffset, void* pBuffer, size_t nSize);
	uint64_t GetImageSize() const { return m_nImageSize; }

	struct TVariant
	{
		uint16_t nImage;
		TSamplerFormat Format;
		uint8_t nFlags;
		uint64_t nBase;     // Akai: offset oddílu; E-mu: offset banky v obrazu
		uint32_t nLocation; // Akai: blok adresáře svazku; E-mu: velikost / číslo banky
		uint32_t nExtra;    // E-mu: počet clusterů
		uint64_t nSize;     // E-mu: velikost banky
		char Name[24];
	};

	struct TPreset
	{
		uint64_t nOffset;
		uint32_t nSize;
		uint32_t nExtra;
		char Name[20];
	};

	struct TImage
	{
		std::string Path;
		std::string Stem;
		uint64_t nSize;
	};

private:
	bool OpenImage(uint16_t nImage);
	void CloseImage();

	// Akai (samplerakai.cpp)
	void ScanAkai(uint16_t nImage);
	bool ListAkai(const TVariant& Variant);
	TSamplerProgram* LoadAkai(const TVariant& Variant, const TPreset& Preset, size_t nMaxBytes, const char*& pError);

	// E-mu (sampleremu.cpp)
	void ScanEmu(uint16_t nImage);
	bool ListEmu(const TVariant& Variant);
	TSamplerProgram* LoadEmu(const TVariant& Variant, const TPreset& Preset, size_t nMaxBytes, const char*& pError);

	void AddVariant(const TVariant& Variant);

	// Banka E-mu jako souvislý soubor (úseky obrazu podle FAT disku EMU3)
	bool OpenBank(const TVariant& Variant);
	bool ReadBank(uint64_t nOffset, void* pBuffer, size_t nSize);
	struct TExtent
	{
		uint64_t nImageOffset;
		uint64_t nLength;
	};
	std::vector<TExtent> m_Bank;
	uint64_t m_nBankSize = 0;

	CSamplerStorage* m_pStorage;
	std::string m_Directory;
	std::vector<TImage> m_Images;
	std::vector<TVariant> m_Variants;
	std::vector<TPreset> m_Presets;
	size_t m_nSelected;
	int m_nFile;
	int m_nOpenImage;
	uint64_t m_nImageSize;
	size_t m_nLastRequired;
};

#endif
