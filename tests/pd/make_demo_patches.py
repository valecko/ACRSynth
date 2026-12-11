#!/usr/bin/env python
"""
make_demo_patches.py – vygeneruje demo patche enginu Pd do sdcard/pd/ (vlastní dílo,
volně šiřitelné pod licencí ACRSynth). Pd patch je text, indexy objektů ve spojích se
počítají v pořadí řádků, proto je generátor bezpečnější než ruční psaní.

  C:\\ProgramData\\anaconda3\\python.exe tests\\pd\\make_demo_patches.py [sdcard dir]

Banky (podsložky sdcard/pd):
  synth/  poly_saw.pd (subtraktivní, 8 hlasů), fm_bell.pd (2-op FM), pad_reverb.pd
          (pomalý pad + rev3~), abstrakce hlasů _subvoice.pd a _fmvoice.pd
  drums/  drums.pd (kick 36/35, snare 38/40, hihat 42/44 a 46)
  lib/    rev3~.pd (z pure-data/extra, beze změny, kopíruje se z archivu)
Knoby klávesnice (CC 20-27) čte patch přes [ctlin]; výchozí hodnoty nastaví loadbang.
"""
import os
import shutil
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
REV3 = os.path.join(ROOT, "archive", "src", "libpd", "extracted", "libpd-0.16.1", "pure-data", "extra", "rev3~.pd")
PD_LICENSE = os.path.join(ROOT, "archive", "src", "libpd", "extracted", "libpd-0.16.1", "pure-data", "LICENSE.txt")


def esc(text):
    # Pd escapuje $, čárku a středník (oddělovače zpráv) v textu objektu / zprávy
    return text.replace("$", "\\$").replace(",", " \\,").replace(";", " \\;")


class Patch:
    def __init__(self, width=900, height=640):
        self.lines = ["#N canvas 40 40 %d %d 12;" % (width, height)]
        self.count = 0
        self.links = []

    def _add(self, kind, text):
        col, row = divmod(self.count, 24)
        self.lines.append("#X %s %d %d %s;" % (kind, 20 + col * 220, 20 + row * 26, text))
        self.count += 1
        return self.count - 1

    def obj(self, text):
        return self._add("obj", esc(text))

    def msg(self, text):
        return self._add("msg", esc(text))

    def text(self, text):
        return self._add("text", esc(text))

    def connect(self, a, outlet, b, inlet):
        self.links.append("#X connect %d %d %d %d;" % (a, outlet, b, inlet))

    def chain(self, *objs):
        for a, b in zip(objs, objs[1:]):
            self.connect(a, 0, b, 0)

    def knob(self, cc, expr, name, default):
        """[ctlin cc] -> [expr] -> [s name], loadbang -> výchozí hodnota CC."""
        ctl = self.obj("ctlin %d" % cc)
        ex = self.obj("expr " + expr)
        snd = self.obj("s " + name)
        lb = self.obj("loadbang")
        dv = self.msg(str(default))
        self.chain(ctl, ex, snd)
        self.chain(lb, dv, ex)

    def save(self, path):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", newline="\n") as f:
            f.write("\n".join(self.lines + self.links) + "\n")


def bend(p):
    """[bendin] 0..16383 -> násobek kmitočtu, +-2 půltóny -> [s bendf]."""
    b = p.obj("bendin")
    ex = p.obj("expr pow(2, ($f1-8192)/49152)")
    s = p.obj("s bendf")
    lb = p.obj("loadbang")
    m = p.msg("8192")
    p.chain(b, ex, s)
    p.chain(lb, m, ex)


def poly_front(p, voice, voices=8):
    """[notein] -> [poly] -> [clone voice]; vrací clone (výstup signálu 0)."""
    n = p.obj("notein")
    pl = p.obj("poly %d 1" % voices)
    pk = p.obj("pack 0 0 0")
    cl = p.obj("clone -s 1 %s %d" % (voice, voices))
    p.connect(n, 0, pl, 0)
    p.connect(n, 1, pl, 1)
    for i in range(3):
        p.connect(pl, i, pk, i)
    p.connect(pk, 0, cl, 0)
    return cl


def envelope(p, on_inlet_obj, on_outlet, attack, release):
    """vel z [unpack] -> [sel 0]: 0 = uvolnění (release ms), jinak náběh na vel/127."""
    sel = p.obj("sel 0")
    p.connect(on_inlet_obj, on_outlet, sel, 0)
    rel = p.obj("f")
    rr = p.obj("r " + release)
    p.connect(rr, 0, rel, 1)
    off = p.msg("0 $1")
    vl = p.obj("vline~")
    p.connect(sel, 0, rel, 0)
    p.chain(rel, off, vl)
    nv = p.obj("/ 127")
    pk = p.obj("pack f f")
    ra = p.obj("r " + attack)
    p.connect(ra, 0, pk, 1)
    on = p.msg("$1 $2")
    p.connect(sel, 1, nv, 0)
    p.chain(nv, pk, on, vl)
    return vl


def subvoice():
    """Hlas: dvě rozladěné pily -> vcf~ (dolní propust, obálka řídí i cutoff)."""
    p = Patch()
    p.text("ACRSynth Pd demo voice: 2 detuned saws + vcf~ lowpass")
    i = p.obj("inlet")
    u = p.obj("unpack f f")
    p.connect(i, 0, u, 0)
    m = p.obj("mtof")
    s = p.obj("sig~")
    p.connect(u, 0, m, 0)
    p.chain(m, s)
    bf = p.obj("r bendf")
    bs = p.obj("sig~ 1")
    p.chain(bf, bs)
    f = p.obj("*~")
    p.connect(s, 0, f, 0)
    p.connect(bs, 0, f, 1)
    o1 = p.obj("phasor~")
    p.chain(f, o1)
    d = p.obj("*~ 1")
    rd = p.obj("r detune")
    p.connect(f, 0, d, 0)
    p.connect(rd, 0, d, 1)
    o2 = p.obj("phasor~")
    p.chain(d, o2)
    mix = p.obj("+~")
    p.connect(o1, 0, mix, 0)
    p.connect(o2, 0, mix, 1)
    ctr = p.obj("-~ 1")
    p.chain(mix, ctr)
    env = envelope(p, u, 1, "attack", "release")
    # cutoff = cutoff * (0.2 + 0.8 * obálka)
    ce = p.obj("*~ 0.8")
    p.connect(env, 0, ce, 0)
    cb = p.obj("+~ 0.2")
    p.chain(ce, cb)
    cf = p.obj("*~ 1000")
    rc = p.obj("r cutoff")
    p.connect(cb, 0, cf, 0)
    p.connect(rc, 0, cf, 1)
    vcf = p.obj("vcf~ 1")
    rq = p.obj("r reso")
    p.connect(ctr, 0, vcf, 0)
    p.connect(cf, 0, vcf, 1)
    p.connect(rq, 0, vcf, 2)
    amp = p.obj("*~")
    p.connect(vcf, 1, amp, 0)
    p.connect(env, 0, amp, 1)
    out = p.obj("outlet~")
    p.chain(amp, out)
    return p


def fmvoice():
    """Hlas 2-op FM: modulátor (poměr, index s vlastní doznívající obálkou) -> nosná."""
    p = Patch()
    p.text("ACRSynth Pd demo voice: 2-operator FM")
    i = p.obj("inlet")
    u = p.obj("unpack f f")
    p.connect(i, 0, u, 0)
    m = p.obj("mtof")
    s = p.obj("sig~")
    p.connect(u, 0, m, 0)
    p.chain(m, s)
    bf = p.obj("r bendf")
    bs = p.obj("sig~ 1")
    p.chain(bf, bs)
    f = p.obj("*~")
    p.connect(s, 0, f, 0)
    p.connect(bs, 0, f, 1)
    # modulátor: osc~(f * ratio) * f * index(t)
    mr = p.obj("*~ 1")
    rr = p.obj("r ratio")
    p.connect(f, 0, mr, 0)
    p.connect(rr, 0, mr, 1)
    mo = p.obj("osc~")
    p.chain(mr, mo)
    mf = p.obj("*~")
    p.connect(mo, 0, mf, 0)
    p.connect(f, 0, mf, 1)
    # obálka indexu: při noteon skok na index, pak pokles k 15 % za idecay ms
    sel = p.obj("sel 0")
    p.connect(u, 1, sel, 0)
    ix = p.obj("f")
    ri = p.obj("r index")
    p.connect(ri, 0, ix, 1)
    tb = p.obj("t b")
    p.connect(sel, 1, tb, 0)
    p.chain(tb, ix)
    pk = p.obj("pack f f")
    rdc = p.obj("r idecay")
    p.connect(rdc, 0, pk, 1)
    p.connect(ix, 0, pk, 0)
    # zpráva neumí počítat ($1*0.15): hodnoty připraví expr
    ex = p.obj("expr $f1; $f1*0.15; $f2")
    p.connect(pk, 0, ex, 0)
    pk3 = p.obj("pack f f f")
    p.connect(ex, 0, pk3, 0)
    p.connect(ex, 1, pk3, 1)
    p.connect(ex, 2, pk3, 2)
    # expr výstupy jdou zprava doleva, levý (horký) poslední
    im = p.msg("$1, $2 $3")
    iv = p.obj("vline~")
    p.chain(pk3, im, iv)
    mi = p.obj("*~")
    p.connect(mf, 0, mi, 0)
    p.connect(iv, 0, mi, 1)
    car = p.obj("+~")
    p.connect(f, 0, car, 0)
    p.connect(mi, 0, car, 1)
    co = p.obj("osc~")
    p.chain(car, co)
    env = envelope(p, u, 1, "fattack", "release")
    amp = p.obj("*~")
    p.connect(co, 0, amp, 0)
    p.connect(env, 0, amp, 1)
    out = p.obj("outlet~")
    p.chain(amp, out)
    return p


def output(p, src, gain):
    g = p.obj("*~ %g" % gain)
    dac = p.obj("dac~ 1 2")
    p.connect(src, 0, g, 0)
    p.connect(g, 0, dac, 0)
    p.connect(g, 0, dac, 1)


def poly_saw():
    p = Patch()
    p.text("ACRSynth Pd demo: polyphonic subtractive synth (8 voices)")
    p.text("knobs: CC20 cutoff, CC21 resonance, CC22 attack, CC23 release, CC24 detune")
    cl = poly_front(p, "_subvoice")
    bend(p)
    p.knob(20, "100*pow(80, $f1/127)", "cutoff", 70)
    p.knob(21, "0.7+$f1/127*12", "reso", 25)
    p.knob(22, "2+pow($f1/127, 2)*2000", "attack", 4)
    p.knob(23, "10+pow($f1/127, 2)*3000", "release", 35)
    p.knob(24, "1+$f1/127*0.02", "detune", 20)
    output(p, cl, 0.3)
    return p


def fm_bell():
    p = Patch()
    p.text("ACRSynth Pd demo: 2-operator FM (8 voices)")
    p.text("knobs: CC20 ratio, CC21 index, CC22 index decay, CC23 release, CC24 attack")
    cl = poly_front(p, "_fmvoice")
    bend(p)
    p.knob(20, "int($f1/127*16+0.5)/2", "ratio", 28)
    p.knob(21, "$f1/127*10", "index", 50)
    p.knob(22, "20+pow($f1/127, 2)*4000", "idecay", 40)
    p.knob(23, "10+pow($f1/127, 2)*4000", "release", 60)
    p.knob(24, "1+pow($f1/127, 2)*2000", "fattack", 0)
    output(p, cl, 0.12)
    return p


def pad_reverb():
    p = Patch()
    p.text("ACRSynth Pd demo: slow pad with rev3~ reverb (lib/rev3~.pd)")
    p.text("knobs: CC20 cutoff, CC21 resonance, CC22 attack, CC23 release, CC24 detune, CC25 reverb, CC26 liveness")
    cl = poly_front(p, "_subvoice")
    bend(p)
    p.knob(20, "100*pow(80, $f1/127)", "cutoff", 55)
    p.knob(21, "0.7+$f1/127*12", "reso", 10)
    p.knob(22, "2+pow($f1/127, 2)*2000", "attack", 90)
    p.knob(23, "10+pow($f1/127, 2)*3000", "release", 100)
    p.knob(24, "1+$f1/127*0.02", "detune", 40)
    p.knob(25, "$f1/127", "wet", 70)
    p.knob(26, "80+$f1/127*19", "live", 90)
    dry = p.obj("*~ 0.25")
    p.connect(cl, 0, dry, 0)
    rev = p.obj("rev3~ 100 90 3000 20")
    p.connect(dry, 0, rev, 0)
    p.connect(dry, 0, rev, 1)
    rl = p.obj("r live")
    p.connect(rl, 0, rev, 3)
    wl = p.obj("+~")
    wr = p.obj("+~")
    p.connect(rev, 0, wl, 0)
    p.connect(rev, 2, wl, 1)
    p.connect(rev, 1, wr, 0)
    p.connect(rev, 3, wr, 1)
    dac = p.obj("dac~ 1 2")
    for side, ch in ((wl, 0), (wr, 1)):
        w = p.obj("*~ 0")
        rw = p.obj("r wet")
        p.connect(side, 0, w, 0)
        p.connect(rw, 0, w, 1)
        sm = p.obj("+~")
        p.connect(dry, 0, sm, 0)
        p.connect(w, 0, sm, 1)
        p.connect(sm, 0, dac, ch)
    return p


def drums():
    p = Patch()
    p.text("ACRSynth Pd demo: drums - kick 35/36, snare 38/40, closed hihat 42/44, open hihat 46")
    p.text("knobs: CC20 kick decay, CC21 kick pitch, CC22 snare decay, CC23 hihat decay")
    n = p.obj("notein")
    sn = p.obj("stripnote")
    p.connect(n, 0, sn, 0)
    p.connect(n, 1, sn, 1)
    pk = p.obj("pack f f")
    p.connect(sn, 0, pk, 0)
    p.connect(sn, 1, pk, 1)
    rt = p.obj("route 35 36 38 40 42 44 46")
    p.chain(pk, rt)
    p.knob(20, "50+pow($f1/127, 2)*1500", "kdecay", 50)
    p.knob(21, "30+$f1/127*90", "kpitch", 30)
    p.knob(22, "40+pow($f1/127, 2)*600", "sdecay", 50)
    p.knob(23, "10+pow($f1/127, 2)*300", "hdecay", 40)

    def decay_env(trigger_outlets, decay, scale=1.0):
        """vel -> obálka 'vel/127, 0 decay', umocněná na druhou."""
        nv = p.obj("expr $f1/127*%g" % scale)
        for o in trigger_outlets:
            p.connect(rt, o, nv, 0)
        pk2 = p.obj("pack f f")
        rd = p.obj("r " + decay)
        p.connect(rd, 0, pk2, 1)
        m = p.msg("$1, 0 $2")
        vl = p.obj("vline~")
        p.chain(nv, pk2, m, vl)
        sq = p.obj("*~")
        p.connect(vl, 0, sq, 0)
        p.connect(vl, 0, sq, 1)
        return vl, sq

    mix = p.obj("+~")
    mix2 = p.obj("+~")
    mix3 = p.obj("+~")
    p.connect(mix2, 0, mix, 1)
    p.connect(mix3, 0, mix2, 1)

    # kick: sinus s klesající výškou (kpitch*4 -> kpitch za 60 ms)
    _, kenv = decay_env((0, 1), "kdecay")
    kt = p.obj("t b")
    p.connect(rt, 0, kt, 0)
    p.connect(rt, 1, kt, 0)
    kp = p.obj("f")
    rkp = p.obj("r kpitch")
    p.connect(rkp, 0, kp, 1)
    p.chain(kt, kp)
    kx = p.obj("expr $f1*4; $f1")
    p.chain(kp, kx)
    kpk = p.obj("pack f f")
    p.connect(kx, 0, kpk, 0)
    p.connect(kx, 1, kpk, 1)
    km = p.msg("$1, $2 60")
    kv = p.obj("vline~")
    ko = p.obj("osc~")
    p.chain(kpk, km, kv, ko)
    ka = p.obj("*~")
    p.connect(ko, 0, ka, 0)
    p.connect(kenv, 0, ka, 1)
    p.connect(ka, 0, mix, 0)

    # snare: šum přes horní propust + tělo 185 Hz
    _, senv = decay_env((2, 3), "sdecay", 0.8)
    nz = p.obj("noise~")
    hp = p.obj("hip~ 1200")
    p.chain(nz, hp)
    body = p.obj("osc~ 185")
    bg = p.obj("*~ 0.6")
    p.chain(body, bg)
    ssum = p.obj("+~")
    p.connect(hp, 0, ssum, 0)
    p.connect(bg, 0, ssum, 1)
    sa = p.obj("*~")
    p.connect(ssum, 0, sa, 0)
    p.connect(senv, 0, sa, 1)
    p.connect(sa, 0, mix2, 0)

    # hihat: šum přes dvě horní propusti, zavřený (hdecay) a otevřený (6x delší)
    hz = p.obj("noise~")
    h1 = p.obj("hip~ 7000")
    h2 = p.obj("hip~ 7000")
    p.chain(hz, h1, h2)
    _, cenv = decay_env((4, 5), "hdecay", 1.0)
    oex = p.obj("expr $f1/127; $f2*6")
    rh = p.obj("r hdecay")
    p.connect(rt, 6, oex, 0)
    p.connect(rh, 0, oex, 1)
    opk = p.obj("pack f f")
    p.connect(oex, 0, opk, 0)
    p.connect(oex, 1, opk, 1)
    om = p.msg("$1, 0 $2")
    ov = p.obj("vline~")
    p.chain(opk, om, ov)
    # zavřený hihat dusí otevřený
    choke = p.msg("0 5")
    p.connect(rt, 4, choke, 0)
    p.connect(rt, 5, choke, 0)
    p.connect(choke, 0, ov, 0)
    hs = p.obj("+~")
    p.connect(cenv, 0, hs, 0)
    p.connect(ov, 0, hs, 1)
    ha = p.obj("*~")
    p.connect(h2, 0, ha, 0)
    p.connect(hs, 0, ha, 1)
    p.connect(ha, 0, mix3, 0)

    output(p, mix, 0.5)
    return p


def main():
    sd = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "sdcard")
    pd = os.path.join(sd, "pd")
    subvoice().save(os.path.join(pd, "synth", "_subvoice.pd"))
    fmvoice().save(os.path.join(pd, "synth", "_fmvoice.pd"))
    poly_saw().save(os.path.join(pd, "synth", "poly_saw.pd"))
    fm_bell().save(os.path.join(pd, "synth", "fm_bell.pd"))
    pad_reverb().save(os.path.join(pd, "synth", "pad_reverb.pd"))
    drums().save(os.path.join(pd, "drums", "drums.pd"))
    os.makedirs(os.path.join(pd, "lib"), exist_ok=True)
    shutil.copyfile(REV3, os.path.join(pd, "lib", "rev3~.pd"))
    shutil.copyfile(PD_LICENSE, os.path.join(pd, "lib", "LICENSE.txt"))
    print("patches written to", pd)


if __name__ == "__main__":
    main()
