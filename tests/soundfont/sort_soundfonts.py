# Rozdělí SoundFonty ze sbírky archive.org free-soundfonts-sf2-2019-04 do podsložek
# (skupin = enginů „SF <skupina>“) podle návrhu v docs\SOUNDFONTY.md.
# Použití: python -I sort_soundfonts.py <složka soundfonts> [--do]
# Bez --do jen vypíše, co by přesunul. Neznámé soubory nechá na místě.
import os, sys

GROUPS = {
    'GM': ['GeneralUser GS v1.471.sf2', 'GeneralUser_GS_SoftSynth_v1.44.sf2', 'FluidR3_GM2-2.SF2',
           'MuseScore_General(v0.1.3).sf2', 'Arachno_SoundFont_Version_1.0.sf2', 'ChoriumRevA.SF2',
           'Unison.SF2', 'UHD3.sf2', '32MbGMStereo[ntonyx.com].sf2', 'PC51d.sf2', 'WeedsGM3.sf2',
           'TimGM6mb.sf2', 'Florestan_Basic_GM_GS.sf2'],
    'Classic': ['Jnsgm.sf2', 'Musica_Theoria_v2_(GM).sf2', 'MagicSFver2.sf2', 'Ultimate.SF2',
                'The_Xioad_Bank.sf2', 'RealFont_2_1.SF2', 'Reality_gm_gs.SF2', 'Jurgen_GM_GS_Bank.sf2',
                'GMExtBank.SF2', 'bennetng_AnotherGS_v2-1.sf2', 'JClive21.sf2', 'Aspirin_160_GMGS_2015.sf2',
                '16.5mg_gm_gs_mt32_v2.51_bank.sf2', '24.1mg_mega_sound_v2.0_bank.SF2',
                '27.3mg_symphony_hall_bank.SF2', '41.8mg_saphyr_two_thousand_gm_gs_bank.sf2',
                'cadenza-lp.sf2', 'ph-gm2.SF2', 'tgk3.SF2'],
    'Roland': ['Microsoft_gm.sf2', 'Roland_SCC-1_scc1t2.sf2.sf2', 'Roland_SC-55.sf2',
               'Roland_SC-55_by_StrikingUAC.sf2', 'Roland_SC-55_v1.1 full pack.sf2',
               'Roland_SC-55_v2.2_by_Patch93_and_xan1242.sf2', 'SC-55.sf2', 'Roland SOUNDCanvas SC-55 Up.sf2',
               'Roland_SC-88.sf2', 'MT32.sf2'],
    'Cards': ['Creative_1mgm.sf2', 'CT2MGM.SF2', 'Creative Labs 2M GM_2gmgsmt.sf2',
              'Creative Labs 4M GM_4gmgsmt.sf2', 'CREATIVE_8MBGM.SF2', 'CT8MGM.SF2',
              'Creative (emu10k1)8MBGMSFX.SF2', 'CREATIVE_28MBGM.sf2', 'Gus1live_v12.sf2',
              'OPL-3_FM_128M(Sound_Blaster_16).sf2', 'FMSynthesis1.40.sf2', 'Yamaha_XG_Sound_Set.sf2',
              'synergi-8mb.sf2'],
    'Merlin': ['merlin_audigy(v1.14).sf2', 'merlin_creative(v4.15).sf2', 'merlin_GMpro(v3.15).sf2',
               'merlin_gmv32(v3.2).sf2', 'merlin_gold(v4.10).sf2', 'merlin_grand(v5.37).sf2',
               'merlin_orchestra(v1.40).sf2', 'merlin_silver(v4.10).sf2', 'merlin_special(v2.05).sf2',
               'merlin_symphony(v1.21).sf2', 'merlin_vienna(v3.20).sf2'],
    'Retro': ['8bitsf.SF2', 'GXSCC_gm_033.sf2', 'Nintendo_64_ver_2.0.sf2', 'Super_Nintendo_Unofficial_update.sf2',
              'The_Ultimate Megadrive_Soundfont[v1.5].sf2', 'The_Ultimate_Wii_Soundfont_V1-1.sf2',
              'Nokia_30.sf2', 'Nokia_S30.sf2', 'Nokia_3220__RH-37.sf2', 'Nokia_6230i_RM-72_.sf2',
              'Nokia_Series_40_5th_edition_FP1__GM_.sf2', 'Acapella GM.sf2'],
    'Large': ['airfont_320_neo.sf2', 'airfont_340.sf2', 'airfont_380_final.sf2',
              'yamaha tyros 4_just_t4_fixed.sf2', 'SGM-V2.01.sf2', 'SGM-v2.01-NicePianosGuitarsBass-V1.2.sf2',
              'Timbres Of Heaven GM_GS_XG_SFX V 3.4 Final.sf2', 'FatBoy-v0.786.sf2', 'The_Fairy_Tale_Bank.sf2',
              'SONiVOX_GS250.sf2', 'Soundfont_SOMSAK_2016-V2.8.SF2', 'DSoundFontV4.sf2'],
}


def main():
    root, do = sys.argv[1], '--do' in sys.argv
    present = {n.lower(): n for n in os.listdir(root) if os.path.isfile(os.path.join(root, n))}
    missing = []
    for group, names in GROUPS.items():
        for name in names:
            real = present.pop(name.lower(), None)
            if real is None:
                if not os.path.exists(os.path.join(root, group, name)):
                    missing.append(name)
                continue
            print('%-8s <- %s' % (group, real))
            if do:
                os.makedirs(os.path.join(root, group), exist_ok=True)
                os.rename(os.path.join(root, real), os.path.join(root, group, real))
    print('missing:', missing)
    print('left in root:', sorted(present.values()))


if __name__ == '__main__':
    main()
