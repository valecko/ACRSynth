"""Syntetická sada ROM MKS-20 / MK-80 a referenční výstupy převodu PicoFaceRD.

  C:\\ProgramData\\anaconda3\\python.exe -I tests\\pico\\make_rd_fake_roms.py <výstup>

Uživatel ROM nemá v repozitáři ani v archivu (jsou Rolandu), proto host test RD
(tests/pico/pico_rd_test.cpp) ověřuje převod v C++ (src/synth/rdpicodata.cpp) na
syntetické sadě: náhodné vlny a IC18 se strukturou, kterou čte rd_parse.py
(mapa velocity, zóny, bloky částí, řetězce rohů končící nulou, ukazatele křivek
v programové ROM). Data se zapíšou rozházená (inverze rd_descramble.py), jak je
čte skutečný přístroj.

<výstup>/roms/  – 12 souborů s názvy jako v enginu MKS-20 (sdcard/mks20/README.txt)
<výstup>/ref/   – originální skripty tools/rd_extract (PicoVintageSynthCollection):
                  rd_make_rom.py -> rd_rom.blob (banky a, b, m + tabulky čipu),
                  rd_make_packs.py -> pack_p0.rdp … pack_p15.rdp
Výstup je deterministický (pevné semínko). Trvá asi minutu (banky v Pythonu).
"""
import os
import random
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
TOOLS = os.path.join(ROOT, 'tools', 'rd_extract')
sys.path.insert(0, TOOLS)
import rd_descramble  # noqa: E402
import rd_make_packs  # noqa: E402
import rd_parse  # noqa: E402

PROG = 'RD200_B.bin'
WAVES = ['mks20_15179738.BIN', 'mks20_15179737.BIN', 'mks20_15179736.BIN',
         'mks20_15179741.BIN', 'mks20_15179740.BIN', 'mks20_15179739.BIN',
         'MK80_IC5.bin', 'MK80_IC6.bin', 'MK80_IC7.bin']
PARAMS = ['mks20_15179757.BIN', 'MK80_IC18.bin']
OFFSETS = [(0, 0x000000), (1, 0x008000), (2, 0x010000), (3, 0x018000),
           (4, 0x003c20), (5, 0x00ab50), (6, 0x014260), (7, 0x01bef0),
           (8, 0x000020), (9, 0x008000), (10, 0x010000), (11, 0x018000),
           (12, 0x002c00), (13, 0x00b1f0), (14, 0x012910), (15, 0x0199f0)]


def scramble(plain, addr_order, data_order):
    """Inverze rd_descramble._permute: plain[i] = bitswap(raw[bitswap(i)], data)."""
    n = len(plain)
    inv = {}
    for v in range(256):
        inv[rd_descramble.bitswap(v, data_order)] = v
    raw = bytearray(n)
    for i in range(n):
        raw[rd_descramble.bitswap(i, addr_order)] = inv[plain[i]]
    return bytes(raw)


def make_program(rng):
    prog = bytearray(rng.randrange(256) for _ in range(0x2000))
    # 128 ukazatelů křivek od $ed9d (selektory částí jsou bajt >> 1, max. 127)
    at = rd_parse.CURVE_TABLE - rd_parse.PROG_BASE
    for k in range(128):
        ptr = rd_parse.PROG_BASE + rng.randrange(0x2000 - 64)
        prog[at + 2 * k] = ptr >> 8
        prog[at + 2 * k + 1] = ptr & 0xFF
    return prog


def make_params(rng, patches):
    """Nejdřív řetězce rohů (náhodně v bance patche), potom tabulky patchů –
    řetězce tak nepřepíšou zóny a záznamy částí (opačně ano, to jen prodlouží
    řetězec až na 64 položek, což skripty i C++ zvládnou stejně)."""
    prm = bytearray(rng.randrange(256) for _ in range(0x20000))
    tables = []
    for off in patches:
        a7 = off + 0x100
        a9 = a7 + 0x81F
        bank = off >> 15
        zones = [rng.randrange(4) for _ in range(99)]   # blok částí zóny
        recs = []
        for blk in range(4):
            for p in range(10):
                rec = a9 + blk * 70 + p * 7
                ptr = 0
                if rng.random() >= 0.25:                 # 1/4 částí nepoužitých
                    target = rng.randrange(0x7000)
                    ptr = 0x4000 + target
                    base = target | (bank << 15)
                    n = rng.randrange(1, 9)
                    for k in range(n):                   # rohy: obě vrstvy nenulové
                        prm[base + k * 6:base + k * 6 + 6] = bytes(rng.randrange(1, 256) for _ in range(6))
                    prm[base + n * 6:base + n * 6 + 8] = bytes(8)   # konec řetězce
                recs.append((rec, ptr, rng.randrange(32), rng.randrange(32)))
        tables.append((a7, zones, recs))
    for a7, zones, recs in tables:
        for z, blk in enumerate(zones):
            prm[a7 + z * 21] = blk
        for rec, ptr, sel_hard, sel_soft in recs:
            prm[rec + 2], prm[rec + 3] = ptr >> 8, ptr & 0xFF
            prm[rec + 4], prm[rec + 5] = sel_hard, sel_soft   # křivky vrstev (bajt >> 1 <= 15)
    return prm


def main():
    if len(sys.argv) != 2:
        sys.stderr.write(__doc__ + '\n')
        sys.exit(1)
    out = sys.argv[1]
    roms, ref = os.path.join(out, 'roms'), os.path.join(out, 'ref')
    os.makedirs(roms, exist_ok=True)
    os.makedirs(ref, exist_ok=True)
    rng = random.Random(20261223)

    prog = make_program(rng)
    open(os.path.join(roms, PROG), 'wb').write(
        scramble(prog, rd_descramble.ADDR_CPUB, rd_descramble.DATA_CPUB))
    for name in WAVES:
        open(os.path.join(roms, name), 'wb').write(bytes(rng.randrange(256) for _ in range(0x20000)))
    for model, name in enumerate(PARAMS):
        prm = make_params(rng, [o for p, o in OFFSETS if p // 8 == model])
        open(os.path.join(roms, name), 'wb').write(
            scramble(prm, rd_descramble.ADDR_PARAMS, rd_descramble.DATA_CPUB))
    print('make_rd_fake_roms: %d ROM files -> %s' % (1 + len(WAVES) + len(PARAMS), roms))

    # Reference: originální skripty beze změny (rd_parse čte tabulku obálek z enginu)
    rd_parse.ENGINE = os.path.join(ROOT, 'src', 'synth', 'rd', 'picofacerd', 'src', 'rd_new_engine.cpp')
    raw_prog = open(os.path.join(roms, PROG), 'rb').read()
    p_prog = rd_descramble.program_rom(raw_prog)
    for model, name in enumerate(PARAMS):
        p_prm = rd_descramble.params_rom(open(os.path.join(roms, name), 'rb').read())
        for patch, off in OFFSETS:
            if patch // 8 != model:
                continue
            rom = rd_parse.Rom(p_prog, p_prm, off)
            n, size = rd_make_packs.build(rom, patch, os.path.join(ref, 'pack_p%d.rdp' % patch))
            print('  pack_p%d.rdp: %d notes, %d bytes' % (patch, n, size))
    subprocess.check_call([sys.executable, '-I', os.path.join(TOOLS, 'rd_make_rom.py'), roms,
                           os.path.join(ref, 'rd_rom.blob')])


if __name__ == '__main__':
    main()
