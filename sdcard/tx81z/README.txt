Voice banks for the "tx81z" engine (Yamaha 4-operator FM)
==========================================================

Copy SysEx voice banks (*.syx) into this folder:
  - TX81Z / DX11 / DX21 / DX27 / DX100 32-voice bulk dump (VMEM, 4104 bytes);
    the TX81Z extended parameters (8 waveforms, fixed frequency, fine ratio,
    EG shift, reverb) are part of the bank, DX21/27/100 banks use defaults
  - FB-01 48-voice bank (6363 bytes, or 6360 bytes without the 0x75 byte)

Banks are sorted by file name and follow the built-in banks "TX81Z built-in"
and "FB-01 built-in" in the variant list (button 1); program change selects
the voice in the current bank. TX81Z/DX banks play on the YM2414 (OPZ), FB-01
banks on the YM2164 (OPP).

Yamaha factory banks are not included (copyright). Check the licence of each
bank before distributing it.
