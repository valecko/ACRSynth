Sampler engine (Akai S1000/S3000, E-mu EIII / EIV) - sample CD and disk images
==============================================================================

Copy your own image files here (they are not distributed):

  Akai S1000 / S3000      CD-ROM or hard disk images: .iso, .img, .hda, .bin
                          (a raw copy of the whole CD / disk, all partitions)
  E-mu Emulator IV / EOS  CD-ROM or hard disk images (.iso, .img, .hda) and
                          single banks (.e4b)
  E-mu Emulator III       disk images (.iso, .img, .hda) and single banks
                          (.e3b, .e3x, .esi)

How to make an image of a sample CD on Windows: any CD ripper that writes a
raw data image (ISO / BIN, 2048 bytes per sector), e.g. ImgBurn "Create image
file from disc" or "dd" on Linux. The CD is not readable by Windows itself
(Akai and E-mu use their own file systems) - that is expected, copy the whole
disc. A .bin + .cue pair with 2352-byte sectors does NOT work: write a 2048-byte
ISO instead.

Each Akai volume and each E-mu bank becomes one variant (button 1, select
mode "variant"); its programs / presets are the presets. Selecting a preset
loads its samples into memory, limited by [sampler] max_memory in
mt32-pi.cfg (default 192 MB). Upper or lower case file names both work. The
folder is set by [sampler] path.

Without any image the engine stays in the menu as "No sampler images"; the
other engines are not affected.
