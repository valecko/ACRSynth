# port_firmware.py
#
# NÁSTROJ (jednorázový): první krok portu firmwaru IBM Music Feature Card z DOSBox
# Staging (src/hardware/audio/imfc.cpp, GPL-2.0-or-later) do ACRSynth.
#
# Vyřízne z originálu typy firmwaru a třídu MusicFeatureCard, vynechá emulaci
# hardwaru karty (hradla, PIU PD71055, časovač 8253, UART PD71051, jádro YM2151 z
# MAME) a mechanicky odstraní zámky SDL. Výsledek se pak upravil ručně (viz
# komentář "ACRSynth port" v src/synth/imfc/imfcfirmware.cpp) – skript slouží jen
# k dohledání, z čeho port vznikl; znovu ho spouštět jen do prázdného souboru.
#
# Použití: python port_firmware.py <dosbox-staging>/src/hardware/audio/imfc.cpp out.cpp

import re
import sys

src = open(sys.argv[1], encoding='utf-8').read().split('\n')


def lines(first, last):
    # 1-based, inclusive (čísla řádků z dosbox-staging ff10a114)
    return src[first - 1:last]


out = []
out += lines(1, 38)                 # licence a historie
out += ['', '// @@ACRSYNTH_INCLUDES@@', '']
out += lines(67, 1589)              # konstanty, typy firmwaru, CyclicBufferState
out += ['', '#include "imfc_rom.c"', '']
out += lines(5188, 12854)           # class MusicFeatureCard bez konstruktoru a I/O
out += ['', '// @@ACRSYNTH_PUBLIC@@', '};']

text = '\n'.join(out)
# zámky hardwaru (karta běží v ACRSynth v jednom vlákně)
text = re.sub(r'\n[ \t]*SDL_(Lock|Unlock)Mutex\(m_hardwareMutex\);', '', text)
text = text.replace('keepRunning.load()', 'true')

open(sys.argv[2], 'w', encoding='utf-8', newline='\n').write(text + '\n')
print('lines:', text.count('\n') + 1)
