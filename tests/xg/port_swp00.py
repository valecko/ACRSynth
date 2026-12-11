# Prevod MAME swp00.cpp na samostatnou verzi pro ACRSynth (engine XG).
# Pouziti: python -I port_swp00.py <mame swp00.cpp> <vystup src/synth/xg/swp00.cpp>
# Mechanicke upravy (vse ostatni zustava beze zmeny):
#  - include a namespace XGEmu, bez save_item / stream_alloc / DEFINE_DEVICE_TYPE
#  - m_stream->update() -> sync() (host dozene vystup pred zapisem registru)
#  - structured bindings a CTAD delay_block -> C++14
#  - util::make_bitmask, describe(), logerror -> nahrady
#  - sound_stream_update(stream) -> generate(out, samples)
#  - address map -> rucni dekoder read()/write() (rchan/rctrl jako v MAME)
#  - oprava zavodu obalky: zmena cile decay rozbehne hotovou obalku znovu
#    (release = zapis decay speed s bitem 7 a pak decay level ff; krok vzorku
#    mezi nimi ukoncil obalku na starem cili a hlas zustal znit, MU50 10 MHz)
import re, sys

src, dst = sys.argv[1], sys.argv[2]
s = open(src, encoding='utf-8').read()

def rep(old, new, count=1):
    global s
    n = s.count(old)
    if n != count:
        raise SystemExit('expected %d x %r, found %d' % (count, old, n))
    s = s.replace(old, new)

rep('#include "emu.h"\n#include "swp00.h"\n\n#include <sstream>\n',
    '// ACRSynth: standalone port, see include/synth/xg/swp00.h\n\n'
    '#include "synth/xg/swp00.h"\n\n#include <algorithm>\n\n'
    'namespace XGEmu {\n\n'
    'static inline unsigned BIT(unsigned x, unsigned n) { return (x >> n) & 1; }\n'
    '#define logerror(...) do { } while(0)\n')

rep('util::make_bitmask<u32>(k0)', '((u32(1) << k0) - 1)')

# describe() (debug text only)
a = s.index('std::string swp00_device::streaming_block::describe() const')
b = s.index('return std::move(desc).str();\n}\n', a) + len('return std::move(desc).str();\n}\n')
s = s[:a] + s[b:]

# device framework
a = s.index('DEFINE_DEVICE_TYPE(SWP00')
b = s.index('bool swp00_device::istep')
s = s[:a] + ('swp00_device::swp00_device()\n{\n\tdevice_reset();\n}\n\n'
             'unsigned swp00_device::active_voices() const\n{\n\tunsigned n = 0;\n'
             '\tfor(const auto &e : m_envelope)\n\t\tif(e.active())\n\t\t\tn++;\n\treturn n;\n}\n\n') + s[b:]

a = s.index('void swp00_device::device_start()')
b = s.index('void swp00_device::device_reset()')
s = s[:a] + s[b:]

a = s.index('void swp00_device::rom_bank_pre_change()')
b = s.index('void swp00_device::map(address_map &map)')
s = s[:a] + s[b:]

# address map -> decoder
a = s.index('void swp00_device::map(address_map &map)')
b = s.index('// Voice control', a)
decoder = r'''// ACRSynth: decoder of swp00_device::map. Control registers at 00-0e,
// MEG offsets 180-1ff, MEG constants 200-37f, everything else is a channel
// register: rchan(idx) = slot ((idx & 0x3e) << 5) | (idx & 1), select 0x3e.
u8 swp00_device::read(offs_t offset)
{
	offset &= 0x7ff;
	if(offset >= 0x180 && offset < 0x200)
		return offset_r(offset - 0x180);
	if(offset >= 0x200 && offset < 0x380)
		return const_r(offset - 0x200);
	if(offset < 0x40) {
		switch(offset) {
		case 0x01: return state_r();
		case 0x02: return waverom_access_r();
		case 0x03: return waverom_val_r();
		case 0x04: return meg_control_r();
		}
		return snd_r(offset);
	}
	const int idx = ((offset >> 5) & 0x3e) | (offset & 1);
	const offs_t o = offset & 0x3e;
	switch(idx) {
	case 0x08: return phase_r<1>(o);
	case 0x09: return phase_r<0>(o);
	case 0x0a: return start_r<1>(o);
	case 0x0b: return start_r<0>(o);
	case 0x20: return lpf_info_r<1>(o);
	case 0x21: return lpf_info_r<0>(o);
	case 0x22: return lpf_speed_r(o);
	case 0x23: return lfo_lamod_r(o);
	case 0x24: return lfo_speed_r(o);
	case 0x25: return lfo_fmod_r(o);
	case 0x26: return attack_speed_r(o);
	case 0x27: return attack_level_r(o);
	case 0x28: return decay_speed_r(o);
	case 0x29: return decay_level_r(o);
	case 0x2a: return rev_r(o);
	case 0x2b: return dry_r(o);
	case 0x2c: return cho_r(o);
	case 0x2d: return var_r(o);
	case 0x2e: return glo_r(o);
	case 0x2f: return pan_r(o);
	case 0x30: return format_r(o);
	case 0x31: return address_r<2>(o);
	case 0x32: return address_r<1>(o);
	case 0x33: return address_r<0>(o);
	case 0x34: return pitch_r<1>(o);
	case 0x35: return pitch_r<0>(o);
	case 0x36: return loop_r<1>(o);
	case 0x37: return loop_r<0>(o);
	}
	return snd_r(offset);
}

void swp00_device::write(offs_t offset, u8 data)
{
	offset &= 0x7ff;
	if(offset >= 0x180 && offset < 0x200) {
		offset_w(offset - 0x180, data);
		return;
	}
	if(offset >= 0x200 && offset < 0x380) {
		const_w(offset - 0x200, data);
		return;
	}
	if(offset < 0x40) {
		switch(offset) {
		case 0x00: case 0x0c: case 0x0d: case 0x0e: return; // unmapped in MAME
		case 0x01: state_adr_w(data); return;
		case 0x02: waverom_access_w(data); return;
		case 0x04: meg_control_w(data); return;
		case 0x08: keyon_w<3>(data); return;
		case 0x09: keyon_w<2>(data); return;
		case 0x0a: keyon_w<1>(data); return;
		case 0x0b: keyon_w<0>(data); return;
		}
		snd_w(offset, data);
		return;
	}
	const int idx = ((offset >> 5) & 0x3e) | (offset & 1);
	const offs_t o = offset & 0x3e;
	switch(idx) {
	case 0x08: phase_w<1>(o, data); return;
	case 0x09: phase_w<0>(o, data); return;
	case 0x0a: start_w<1>(o, data); return;
	case 0x0b: start_w<0>(o, data); return;
	case 0x20: lpf_info_w<1>(o, data); return;
	case 0x21: lpf_info_w<0>(o, data); return;
	case 0x22: lpf_speed_w(o, data); return;
	case 0x23: lfo_lamod_w(o, data); return;
	case 0x24: lfo_speed_w(o, data); return;
	case 0x25: lfo_fmod_w(o, data); return;
	case 0x26: attack_speed_w(o, data); return;
	case 0x27: attack_level_w(o, data); return;
	case 0x28: decay_speed_w(o, data); return;
	case 0x29: decay_level_w(o, data); return;
	case 0x2a: rev_w(o, data); return;
	case 0x2b: dry_w(o, data); return;
	case 0x2c: cho_w(o, data); return;
	case 0x2d: var_w(o, data); return;
	case 0x2e: glo_w(o, data); return;
	case 0x2f: pan_w(o, data); return;
	case 0x30: format_w(o, data); return;
	case 0x31: address_w<2>(o, data); return;
	case 0x32: address_w<1>(o, data); return;
	case 0x33: address_w<0>(o, data); return;
	case 0x34: pitch_w<1>(o, data); return;
	case 0x35: pitch_w<0>(o, data); return;
	case 0x36: loop_w<1>(o, data); return;
	case 0x37: loop_w<0>(o, data); return;
	}
	snd_w(offset, data);
}


'''
s = s[:a] + decoder + s[b:]

n = s.count('m_stream->update();')
s = s.replace('m_stream->update();', 'sync();')
print('sync points:', n)

rep('return read_byte(m_streaming[0x1f].sample_address_get());',
    'return m_rom_cache.read_byte(m_streaming[0x1f].sample_address_get());')

rep('void swp00_device::sound_stream_update(sound_stream &stream)',
    'void swp00_device::generate(s32 *out, int samples)')
rep('const delay_block brev(this, m_rev_buffer);', 'const delay_block<0x20000> brev(this, m_rev_buffer);')
rep('const delay_block bcho(this, m_cho_buffer);', 'const delay_block<0x8000> bcho(this, m_cho_buffer);')
rep('const delay_block bvar(this, m_var_buffer);', 'const delay_block<0x20000> bvar(this, m_var_buffer);')
rep('for(int i=0; i != stream.samples(); i++) {', 'for(int i=0; i != samples; i++) {')
rep('auto [amod, fmod, lmod] = m_lfo[chan].step();',
    'u32 amod; s32 fmod, lmod;\n\t\t\tstd::tie(amod, fmod, lmod) = m_lfo[chan].step();')
rep('auto [sample1, trigger_release] = m_streaming[chan].step(m_rom_cache, fmod);',
    's16 sample1; bool trigger_release;\n\t\t\tstd::tie(sample1, trigger_release) = m_streaming[chan].step(m_rom_cache, fmod);')
rep('stream.put_int_clamp(0, i, dry_l >> 6, 0x20000);',
    'out[2*i]   = std::min(std::max(dry_l >> 6, -0x20000), 0x1ffff);')
rep('stream.put_int_clamp(1, i, dry_r >> 6, 0x20000);',
    'out[2*i+1] = std::min(std::max(dry_r >> 6, -0x20000), 0x1ffff);')

rep('''void swp00_device::envelope_block::decay_level_w(u8 data)
{
	m_decay_level = data;
}''', '''void swp00_device::envelope_block::decay_level_w(u8 data)
{
	m_decay_level = data;
	// ACRSynth: the decay target is taken into account live, also when the
	// envelope already reached the previous one.  The firmware releases a
	// voice by writing decay speed (bit 7) and then the decay target ff; a
	// sample step between the two writes used to end the decay at the old
	// target and the voice kept sounding forever.
	if(m_envelope_mode == DECAY_DONE && (data << 4) != m_envelope_level)
		m_envelope_mode = DECAY;
}''')

if 'auto [' in s or 'save_item' in s or 'm_stream->' in s or 'util::' in s:
    raise SystemExit('leftover MAME construct')

s = s.rstrip('\n') + '\n\n} // namespace XGEmu\n'
open(dst, 'w', encoding='utf-8', newline='\n').write(s)
print('written', dst)
