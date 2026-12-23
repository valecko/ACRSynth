reface CP instrument of the Pico engine - sample sets
=====================================================

The Pico instrument "reface CP" (PicoFaceCP by Michi71, PicoVintageSynthCollection,
https://github.com/Michi71/PicoVintageSynthCollection) has six piano types.
Rd I plays the mda-EPiano samples, which are built in. The other five types
read their sample sets from this folder ([pico] refacecp_path):

  Rd_II.bin   Rd II  (Rhodes suitcase)
  Wr.bin      Wr     (Wurlitzer 200A)
  Clv.bin     Clv    (Clavinet)
  Pno.bin     Piano  (acoustic piano; the reface CP has a Toy piano here)
  CP.bin      CP     (Yamaha CP80)

A missing set plays Rd I. In total about 3 MB on the card and in RAM.

The files are not part of the source repository or its releases:
tools/install_banks.py writes them to out/sdcard/refacecp/ and
out/win/refacecp/ from the archived PicoVintageSynthCollection snapshot
(commit 523cf0d, instruments/PicoFaceCP/include/*Data.h and *Keygroups.h,
unchanged sample by sample) with tests/pico/make_refacecp_sets.py.

The headers carry SPDX GPL-3.0-or-later, but according to
tools/cp_sampleprep/README.md of that repository the recordings they were
made from were collected from freely available internet sources, some
recorded from an emulator, and their exact origin is unknown; the author
does not redistribute them. Use the sets for your own instrument only.
