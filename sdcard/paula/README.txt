Paula engine (Amiga sound chip) - MOD folders
=============================================

The engine plays the samples of MOD modules (ProTracker, NoiseTracker,
Soundtracker) on an emulated Amiga Paula chip. No modules are distributed
with ACRSynth (they are copyrighted works); copy your own here, e.g. from
The Mod Archive (modarchive.org):

  paula/<folder>/*.mod     one subfolder = one variant (button 1, select
                           mode "variant"), sorted by name; the first one
                           with samples is used at start-up.
                           Files *.mod or Amiga style mod.<name>.

All samples of all modules in the folder are loaded (up to 16 MB, 256
modules); empty and silent samples are skipped, identical samples are
merged. Formats: 31 samples with the tags M.K. M!K! FLT4 4CHN xCHN xxCH
OKTA CD81, and the old 15 sample Soundtracker modules.

Presets = samples, named "<module>: <sample name>" (module name shortened
to 8 characters). MIDI channel n plays the sample bank select (CC 0) x 128
+ program; channel 10 is a drum kit: key 36 = the sample of its
bank/program, every next key the next sample, all at their own pitch.

Settings in mt32-pi.cfg, section [paula]: path (this folder), voices (4 = one
Paula, 8/12/16 = more chips), base_note (60 = the sample's own rate on
middle C), gain. CC 80 >= 64 switches the LED filter on.
