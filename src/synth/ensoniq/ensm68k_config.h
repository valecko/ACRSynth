//
// ensm68k_config.h
//
// ACRSynth: engine Ensoniq – druhá, přejmenovaná instance Musashi (68000) z 86Boxu
// (MIT, external/86Box/src/sound/musashi, stejný zdroj jako SoundScape). Musashi má
// globální stav, proto se pro Ensoniq překládá znovu se všemi globálními symboly
// přejmenovanými na ens_*; SoundScape a Ensoniq se tak v jednom kernelu nepletou.
// Softfloat (m68kfpu) se nepřejmenovává, sdílí se objekt sscapeemu_softfloat.o.
//
// Tento hlavičkový soubor se vkládá před m68kcpu.c / m68kops.c (ensemu_*.c) i před
// m68k.h v ensoniqcore.cpp. Seznam symbolů je z nm (tests/ensoniq/gen_m68k_rename.sh).
//
// This file is part of ACRSynth (mt32-pi fork), GPLv3+.
//

#ifndef _ensm68k_config_h
#define _ensm68k_config_h

// Kódy funkcí (FC): VFX čte v dolních 32 kB v režimu supervisor program ROM, jinak RAM
#define M68K_EMULATE_FC             M68K_OPT_SPECIFY_HANDLER
#define M68K_SET_FC_CALLBACK(A)     ens_m68k_set_fc(A)
// Potvrzení přerušení: úroveň 3 = DUART (vektor IVR), ostatní autovektor
#define M68K_EMULATE_INT_ACK        M68K_OPT_SPECIFY_HANDLER
#define M68K_INT_ACK_CALLBACK(A)    ens_m68k_int_ack(A)

#ifdef __cplusplus
extern "C" {
#endif
void ens_m68k_set_fc(unsigned int fc);
int ens_m68k_int_ack(int level);
#ifdef __cplusplus
}
#endif

// Přístup k paměti (volá emulátor)
#define m68k_read_memory_8              ens_m68k_read_memory_8
#define m68k_read_memory_16             ens_m68k_read_memory_16
#define m68k_read_memory_32             ens_m68k_read_memory_32
#define m68k_write_memory_8             ens_m68k_write_memory_8
#define m68k_write_memory_16            ens_m68k_write_memory_16
#define m68k_write_memory_32            ens_m68k_write_memory_32
#define m68k_read_disassembler_8        ens_m68k_read_disassembler_8
#define m68k_read_disassembler_16       ens_m68k_read_disassembler_16
#define m68k_read_disassembler_32       ens_m68k_read_disassembler_32

// Globální symboly Musashi (nm m68kcpu.o m68kops.o)
#define m68040_fpu_op0                  ens_m68040_fpu_op0
#define m68040_fpu_op1                  ens_m68040_fpu_op1
#define m68881_mmu_ops                  ens_m68881_mmu_ops
#define m68k_context_size               ens_m68k_context_size
#define m68k_cycles_remaining           ens_m68k_cycles_remaining
#define m68k_cycles_run                 ens_m68k_cycles_run
#define m68k_end_timeslice              ens_m68k_end_timeslice
#define m68k_execute                    ens_m68k_execute
#define m68k_get_context                ens_m68k_get_context
#define m68k_get_reg                    ens_m68k_get_reg
#define m68k_get_virq                   ens_m68k_get_virq
#define m68k_init                       ens_m68k_init
#define m68k_modify_timeslice           ens_m68k_modify_timeslice
#define m68k_pulse_bus_error            ens_m68k_pulse_bus_error
#define m68k_pulse_halt                 ens_m68k_pulse_halt
#define m68k_pulse_reset                ens_m68k_pulse_reset
#define m68k_set_bkpt_ack_callback      ens_m68k_set_bkpt_ack_callback
#define m68k_set_cmpild_instr_callback  ens_m68k_set_cmpild_instr_callback
#define m68k_set_context                ens_m68k_set_context
#define m68k_set_cpu_type               ens_m68k_set_cpu_type
#define m68k_set_fc_callback            ens_m68k_set_fc_callback
#define m68k_set_illg_instr_callback    ens_m68k_set_illg_instr_callback
#define m68k_set_instr_hook_callback    ens_m68k_set_instr_hook_callback
#define m68k_set_int_ack_callback       ens_m68k_set_int_ack_callback
#define m68k_set_irq                    ens_m68k_set_irq
#define m68k_set_pc_changed_callback    ens_m68k_set_pc_changed_callback
#define m68k_set_reg                    ens_m68k_set_reg
#define m68k_set_reset_instr_callback   ens_m68k_set_reset_instr_callback
#define m68k_set_rte_instr_callback     ens_m68k_set_rte_instr_callback
#define m68k_set_tas_instr_callback     ens_m68k_set_tas_instr_callback
#define m68k_set_trap_instr_callback    ens_m68k_set_trap_instr_callback
#define m68k_set_virq                   ens_m68k_set_virq
#define m68ki_address_space             ens_m68ki_address_space
#define m68ki_aerr_address              ens_m68ki_aerr_address
#define m68ki_aerr_fc                   ens_m68ki_aerr_fc
#define m68ki_aerr_write_mode           ens_m68ki_aerr_write_mode
#define m68ki_build_opcode_table        ens_m68ki_build_opcode_table
#define m68ki_bus_error_jmp_buf         ens_m68ki_bus_error_jmp_buf
#define m68ki_cpu                       ens_m68ki_cpu
#define m68ki_cpu_names                 ens_m68ki_cpu_names
#define m68ki_cycles                    ens_m68ki_cycles
#define m68ki_ea_idx_cycle_table        ens_m68ki_ea_idx_cycle_table
#define m68ki_exception_cycle_table     ens_m68ki_exception_cycle_table
#define m68ki_initial_cycles            ens_m68ki_initial_cycles
#define m68ki_instruction_jump_table    ens_m68ki_instruction_jump_table
#define m68ki_remaining_cycles          ens_m68ki_remaining_cycles
#define m68ki_shift_16_table            ens_m68ki_shift_16_table
#define m68ki_shift_32_table            ens_m68ki_shift_32_table
#define m68ki_shift_8_table             ens_m68ki_shift_8_table
#define m68ki_tracing                   ens_m68ki_tracing
#define pmmu_translate_addr             ens_pmmu_translate_addr

#endif
