// soundfontmanager_test.cpp – host test skupin SoundFontů (CSoundFontManager):
// podsložky soundfonts/<skupina>/, pořadí skupin a SoundFontů, prázdné a skryté
// složky, soubory, které nejsou SF2. Nativní g++ v kontejneru mt32pi-build,
// viz build_soundfont_test.sh.
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

#include "fatfs/ff.h"
#include "soundfontmanager.h"

namespace fs = std::filesystem;
static int Failures = 0;

#define CHECK(cond)                                                          \
	do                                                                       \
	{                                                                        \
		if (!(cond))                                                         \
		{                                                                    \
			printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
			++Failures;                                                      \
		}                                                                    \
	} while (0)

static void Put32(std::string& s, uint32_t v) { s.append(reinterpret_cast<const char*>(&v), 4); }

// Nejmenší SF2, který CSoundFontManager přijme: RIFF sfbk, LIST INFO, INAM
static void WriteSF2(const fs::path& Path, const char* pName)
{
	std::string Name(pName);
	Name.push_back('\0');
	if (Name.size() & 1)
		Name.push_back('\0');
	std::string Info = "INFO";
	Info += "INAM";
	Put32(Info, static_cast<uint32_t>(Name.size()));
	Info += Name;
	std::string Body = "sfbk";
	Body += "LIST";
	Put32(Body, static_cast<uint32_t>(Info.size()));
	Body += Info;
	std::string File = "RIFF";
	Put32(File, static_cast<uint32_t>(Body.size()));
	File += Body;
	fs::create_directories(Path.parent_path());
	std::ofstream(Path, std::ios::binary) << File;
}

static bool Is(const char* a, const char* b) { return a && b && !strcmp(a, b); }

int main()
{
	const fs::path Root = fs::temp_directory_path() / "sf_group_test";
	fs::remove_all(Root);
	const fs::path SF = Root / "soundfonts";

	// 1) Kořen + skupiny, prázdná a skrytá složka, soubor, který není SF2
	WriteSF2(SF / "Root.sf2", "Root Bank");
	WriteSF2(SF / "retro" / "Zeta.sf2", "Zeta");
	WriteSF2(SF / "GM" / "b.sf2", "B Bank");
	WriteSF2(SF / "GM" / "A.SF2", "A Bank");
	WriteSF2(SF / ".hidden" / "x.sf2", "Hidden");
	fs::create_directories(SF / "Empty");
	std::ofstream(SF / "GM" / "notes.txt") << "not a soundfont";
	std::ofstream(SF / "readme.cfg") << "gain = 1";
	// Stejná složka na USB je stejná skupina
	WriteSF2(Root / "usb" / "soundfonts" / "gm" / "C.sf2", "C Bank");
	HostFS_SetRoot(Root.c_str());

	CSoundFontManager Manager;
	CHECK(Manager.ScanSoundFonts());
	CHECK(Manager.GetSoundFontCount() == 5);
	CHECK(Manager.GetGroupCount() == 3);
	CHECK(Is(Manager.GetGroupName(0), "SoundFont"));
	CHECK(Is(Manager.GetGroupName(1), "SF GM"));
	CHECK(Is(Manager.GetGroupName(2), "SF retro"));
	CHECK(Manager.GetGroupName(3) == nullptr);

	CHECK(Manager.GetGroupFirstSoundFont(0) == 0 && Manager.GetGroupSoundFontCount(0) == 1);
	CHECK(Manager.GetGroupFirstSoundFont(1) == 1 && Manager.GetGroupSoundFontCount(1) == 3);
	CHECK(Manager.GetGroupFirstSoundFont(2) == 4 && Manager.GetGroupSoundFontCount(2) == 1);
	CHECK(Manager.GetGroupSoundFontCount(7) == 0);

	CHECK(Is(Manager.GetSoundFontName(0), "Root Bank"));
	CHECK(Is(Manager.GetSoundFontName(1), "A Bank")); // A-Z bez ohledu na velikost písmen
	CHECK(Is(Manager.GetSoundFontName(2), "B Bank"));
	CHECK(Is(Manager.GetSoundFontName(3), "C Bank")); // USB:soundfonts/gm
	CHECK(Is(Manager.GetSoundFontName(4), "Zeta"));
	for (size_t i = 0; i < Manager.GetSoundFontCount(); ++i)
		CHECK(Manager.GetSoundFontGroup(i) == (i == 0 ? 0u : i < 4 ? 1u : 2u));

	// Ukazatele na názvy skupin platí i po novém prohledání (drží je menu)
	const char* pName = Manager.GetGroupName(1);
	CHECK(Manager.ScanSoundFonts());
	CHECK(pName == Manager.GetGroupName(1) && Is(pName, "SF GM"));

	// 2) Bez souborů v kořeni: skupina „SoundFont“ není
	fs::remove(SF / "Root.sf2");
	CHECK(Manager.ScanSoundFonts());
	CHECK(Manager.GetGroupCount() == 2);
	CHECK(Is(Manager.GetGroupName(0), "SF GM"));
	CHECK(Manager.GetGroupFirstSoundFont(1) == 3);

	// 3) Jen kořen (dnešní karty): jedna skupina „SoundFont“, indexy jako dřív
	fs::remove_all(Root);
	WriteSF2(SF / "b.sf2", "B");
	WriteSF2(SF / "a.sf2", "A");
	CHECK(Manager.ScanSoundFonts());
	CHECK(Manager.GetGroupCount() == 1 && Is(Manager.GetGroupName(0), "SoundFont"));
	CHECK(Is(Manager.GetSoundFontName(0), "A") && Is(Manager.GetSoundFontName(1), "B"));

	// 4) Nic: žádná skupina
	fs::remove_all(Root);
	CHECK(!Manager.ScanSoundFonts());
	CHECK(Manager.GetGroupCount() == 0);

	fs::remove_all(Root);
	if (Failures)
		printf("soundfontmanager_test: %d FAILED\n", Failures);
	else
		printf("soundfontmanager_test: OK\n");
	return Failures ? 1 : 0;
}
