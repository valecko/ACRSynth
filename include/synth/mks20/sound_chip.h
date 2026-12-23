#ifndef SOUND_CHIP_H
#define SOUND_CHIP_H

#include <stdio.h>
#include "mame_utils.h"

class SoundChip {
public:
  SoundChip(const u8 *temp_ic5, const u8 *temp_ic6, const u8 *temp_ic7);

  u8 read(size_t offset);
  void write(size_t offset, u8 data);

  s32 update();

  void load_samples(const u8 *temp_ic5, const u8 *temp_ic6, const u8 *temp_ic7);

  // if there is an IRQ currently waiting
  bool m_irq_triggered = false;

  // ACRSynth: read access to the decoded wave ROM and the chip's two tables
  // for the Pico RD instrument (PicoFaceRD packs its sample banks from these)
  const uint16_t *get_samples_exp() const { return samples_exp; }
  const bool *get_samples_exp_sign() const { return samples_exp_sign; }
  const uint16_t *get_samples_delta() const { return samples_delta; }
  const bool *get_samples_delta_sign() const { return samples_delta_sign; }
  const uint32_t *get_phase_exp_table() const { return phase_exp_table; }
  const uint16_t *get_samples_exp_table() const { return samples_exp_table; }

private:
  static constexpr unsigned NUM_VOICES = 16;
  static constexpr unsigned PARTS_PER_VOICE = 10;
  static constexpr unsigned PARTS_PER_VOICE_MEM = 16;

  uint16_t samples_exp[0x20000];
  bool samples_exp_sign[0x20000];
  uint16_t samples_delta[0x20000];
  bool samples_delta_sign[0x20000];

  uint32_t phase_exp_table[0x10000];
  uint16_t samples_exp_table[0x8000];

  struct SA_Part {
    uint32_t sub_phase = 0;
    uint32_t env_value = 0;

    // ACRSynth: all registers start at 0 (the chip is allocated with new, garbage could address past the wave ROM)
    uint16_t pitch_lut_i = 0;
    uint8_t wave_addr_loop = 0;
    uint8_t wave_addr_high = 0;
    uint8_t env_dest = 0;
    uint8_t env_speed = 0;
    bool flags_0 = false;
    bool flags_1 = false;
    uint8_t env_offset = 0;
  };

  SA_Part m_parts[NUM_VOICES][PARTS_PER_VOICE_MEM];    // channel memory
  uint8_t m_irq_id = 0;						                     // voice/part that triggered the IRQ
};

#endif
