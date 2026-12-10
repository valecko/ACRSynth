Granular engine (Mutable Instruments Beads) - source sounds for the grains
==========================================================================

Copy your own WAV files here. Each file becomes one variant (button 1, select
mode "variant"), after the built-in sources "Saw chord", "Vowels",
"Noise wind" and "Beads waves" (the engine plays without any file).

  Formats      PCM 8 / 16 / 24 / 32 bit or 32-bit float, mono or stereo
               (more channels: the first two), any sample rate
               (resampled to 48 kHz)
  Length       up to 10 s are loaded (longer files: the beginning)
  Root note    from the "smpl" chunk of the file (unity note), otherwise
               C4 (60); playing the root note keeps the original pitch
  Level        normalized to -1 dB when loaded

Files are listed in alphabetical order; upper or lower case ".wav" both work.
The folder is set by [granular] path in mt32-pi.cfg, the start-up source by
[granular] source (file name or built-in source name).
