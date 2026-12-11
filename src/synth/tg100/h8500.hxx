void h8500_device::nop_full()
{
	internal(1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::nop_partial()
{
switch(m_inst_substate) {
case 0:
	internal(1);
	m_npc = pc24();
	[[fallthrough]];
case 1:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::scb_f_full()
{
	m_tmp1 = m_ir[1] & 7;
	m_tmp2 = (r16_r(m_tmp1) - 1) & 0xffff;
	r16_w(m_tmp1, m_tmp2);
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if((m_tmp2 != 0xffff)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::scb_f_partial()
{
switch(m_inst_substate) {
case 0:
	m_tmp1 = m_ir[1] & 7;
	m_tmp2 = (r16_r(m_tmp1) - 1) & 0xffff;
	r16_w(m_tmp1, m_tmp2);
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if((m_tmp2 != 0xffff)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::ldm_full()
{
	m_tmp1 = read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	for (m_tmp2 = 0; m_tmp2 < 8; m_tmp2++) {
		if (BIT(m_tmp1, m_tmp2)) {
			internal(3);
	m_tmp4 = r16_r(7);
	m_tmp3 = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, (m_tmp4 + 2) & 0xffff);
			if (m_tmp2 != 7) {
				r16_w(m_tmp2, m_tmp3);
			}
		}
	}
	internal(4);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::ldm_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	for (m_tmp2 = 0; m_tmp2 < 8; m_tmp2++) {
		if (BIT(m_tmp1, m_tmp2)) {
			internal(3);
	m_tmp4 = r16_r(7);
	[[fallthrough]];
case 3:;
	m_tmp3 = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, (m_tmp4 + 2) & 0xffff);
			if (m_tmp2 != 7) {
				r16_w(m_tmp2, m_tmp3);
			}
		}
	}
	internal(4);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::pjsr_full()
{
	if (h8_maximum_mode()) {
		m_tmp1 = read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp2 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	r16_w(7, m_tmp4);
		m_cp = m_tmp1;
		m_pc = m_tmp2;
		internal(9);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	} else {
	internal(2);
	m_taken_irq_vector = 2;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 21;
		} else
			m_inst_substate = 22;
		return;
	}
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 23;
		} else
			m_inst_substate = 24;
		return;
	}
	} else {
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 25;
		} else
			m_inst_substate = 26;
		return;
	}
	}
	internal(2);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 27;
		} else
			m_inst_substate = 28;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	}
}

void h8500_device::pjsr_partial()
{
switch(m_inst_substate) {
case 0:
	if (h8_maximum_mode()) {
	[[fallthrough]];
case 1:;
		m_tmp1 = read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	[[fallthrough]];
case 3:;
		m_tmp2 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 5:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 7:;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	r16_w(7, m_tmp4);
		m_cp = m_tmp1;
		m_pc = m_tmp2;
		internal(9);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	} else {
	internal(2);
	m_taken_irq_vector = 2;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 11:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	[[fallthrough]];
case 12:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 13:;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	[[fallthrough]];
case 14:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 15:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	[[fallthrough]];
case 16:;
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 17:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	[[fallthrough]];
case 18:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 19:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
	[[fallthrough]];
case 20:;
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
	[[fallthrough]];
case 21:;
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 21;
		} else
			m_inst_substate = 22;
		return;
	}
	[[fallthrough]];
case 22:;
	[[fallthrough]];
case 23:;
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 23;
		} else
			m_inst_substate = 24;
		return;
	}
	[[fallthrough]];
case 24:;
	} else {
	[[fallthrough]];
case 25:;
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 25;
		} else
			m_inst_substate = 26;
		return;
	}
	[[fallthrough]];
case 26:;
	}
	internal(2);
	m_npc = pc24();
	[[fallthrough]];
case 27:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 27;
		} else
			m_inst_substate = 28;
		return;
	}
	[[fallthrough]];
case 28:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	}
	break;
}
	m_inst_substate = 0;
}

void h8500_device::scb_ne_full()
{
	if (m_sr & SR_Z) {
		m_tmp1 = m_ir[1] & 7;
		m_tmp2 = (r16_r(m_tmp1) - 1) & 0xffff;
		r16_w(m_tmp1, m_tmp2);
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if((m_tmp2 != 0xffff)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	} else {
		read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	}
}

void h8500_device::scb_ne_partial()
{
switch(m_inst_substate) {
case 0:
	if (m_sr & SR_Z) {
		m_tmp1 = m_ir[1] & 7;
		m_tmp2 = (r16_r(m_tmp1) - 1) & 0xffff;
		r16_w(m_tmp1, m_tmp2);
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if((m_tmp2 != 0xffff)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	} else {
	[[fallthrough]];
case 7:;
		read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	}
	break;
}
	m_inst_substate = 0;
}

void h8500_device::scb_eq_full()
{
	if (!(m_sr & SR_Z)) {
		m_tmp1 = m_ir[1] & 7;
		m_tmp2 = (r16_r(m_tmp1) - 1) & 0xffff;
		r16_w(m_tmp1, m_tmp2);
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if((m_tmp2 != 0xffff)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	} else {
		read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	}
}

void h8500_device::scb_eq_partial()
{
switch(m_inst_substate) {
case 0:
	if (!(m_sr & SR_Z)) {
		m_tmp1 = m_ir[1] & 7;
		m_tmp2 = (r16_r(m_tmp1) - 1) & 0xffff;
		r16_w(m_tmp1, m_tmp2);
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if((m_tmp2 != 0xffff)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	} else {
	[[fallthrough]];
case 7:;
		read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	}
	break;
}
	m_inst_substate = 0;
}

void h8500_device::trapa_full()
{
	internal(2);
	m_taken_irq_vector = 16 + (m_ir[1] & 0xf);
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	} else {
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	}
	internal(h8_maximum_mode() ? 13 : 10);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
}

void h8500_device::trapa_partial()
{
switch(m_inst_substate) {
case 0:
	internal(2);
	m_taken_irq_vector = 16 + (m_ir[1] & 0xf);
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 1:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 3:;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 5:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 7:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 9:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
	[[fallthrough]];
case 11:;
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	[[fallthrough]];
case 12:;
	[[fallthrough]];
case 13:;
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	[[fallthrough]];
case 14:;
	} else {
	[[fallthrough]];
case 15:;
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	[[fallthrough]];
case 16:;
	}
	internal(h8_maximum_mode() ? 13 : 10);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 17:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	[[fallthrough]];
case 18:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::trap_vs_full()
{
	if (m_sr & SR_V) {
	internal(2);
		m_taken_irq_vector = 4;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	r16_w(7, m_tmp4);
	}
		m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	} else {
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	}
		internal(h8_maximum_mode() ? 15 : 12);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	} else {
	internal(2);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	}
}

void h8500_device::trap_vs_partial()
{
switch(m_inst_substate) {
case 0:
	if (m_sr & SR_V) {
	internal(2);
		m_taken_irq_vector = 4;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 1:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 3:;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 5:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 7:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 9:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	r16_w(7, m_tmp4);
	}
		m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
	[[fallthrough]];
case 11:;
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	[[fallthrough]];
case 12:;
	[[fallthrough]];
case 13:;
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	[[fallthrough]];
case 14:;
	} else {
	[[fallthrough]];
case 15:;
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	[[fallthrough]];
case 16:;
	}
		internal(h8_maximum_mode() ? 15 : 12);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 17:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	[[fallthrough]];
case 18:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	} else {
	internal(2);
	m_npc = pc24();
	[[fallthrough]];
case 19:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
	[[fallthrough]];
case 20:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	}
	break;
}
	m_inst_substate = 0;
}

void h8500_device::rte_full()
{
	m_tmp4 = r16_r(7);
	m_sr = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	m_sr &= SR_MASK;
	update_irq_filter();
	if (h8_maximum_mode()) {
	m_tmp4 = r16_r(7);
	m_cp = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	internal(1);
	}
	m_tmp4 = r16_r(7);
	m_pc = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	internal(10);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
}

void h8500_device::rte_partial()
{
switch(m_inst_substate) {
case 0:
	m_tmp4 = r16_r(7);
	[[fallthrough]];
case 1:;
	m_sr = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	m_sr &= SR_MASK;
	update_irq_filter();
	if (h8_maximum_mode()) {
	m_tmp4 = r16_r(7);
	[[fallthrough]];
case 3:;
	m_cp = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	internal(1);
	}
	m_tmp4 = r16_r(7);
	[[fallthrough]];
case 5:;
	m_pc = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	internal(10);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 7:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bsr_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	internal(2);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, m_tmp4);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	if(true) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bsr_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	internal(2);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 3:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, m_tmp4);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 7:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	if(true) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::unlk_full()
{
	r16_w(7, r16_r(6));
	m_tmp4 = r16_r(7);
	m_tmp1 = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	r16_w(6, m_tmp1);
	internal(3);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::unlk_partial()
{
switch(m_inst_substate) {
case 0:
	r16_w(7, r16_r(6));
	m_tmp4 = r16_r(7);
	[[fallthrough]];
case 1:;
	m_tmp1 = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	r16_w(6, m_tmp1);
	internal(3);
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::jmp_full()
{
	m_tmp1 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = m_tmp1;
	internal(4);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::jmp_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = m_tmp1;
	internal(4);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::prtd_full()
{
	if (h8_maximum_mode()) {
		m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp4 = r16_r(7);
	m_cp = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	m_tmp4 = r16_r(7);
	m_pc = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	r16_w(7, (m_tmp4 + 2) & 0xffff);
		r16_w(7, (r16_r(7) + m_tmp1) & 0xffff);
	internal(8);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	} else {
	internal(2);
	m_taken_irq_vector = 2;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 21;
		} else
			m_inst_substate = 22;
		return;
	}
	} else {
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 23;
		} else
			m_inst_substate = 24;
		return;
	}
	}
	internal(2);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 25;
		} else
			m_inst_substate = 26;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	}
}

void h8500_device::prtd_partial()
{
switch(m_inst_substate) {
case 0:
	if (h8_maximum_mode()) {
	[[fallthrough]];
case 1:;
		m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp4 = r16_r(7);
	[[fallthrough]];
case 3:;
	m_cp = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	m_tmp4 = r16_r(7);
	[[fallthrough]];
case 5:;
	m_pc = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	r16_w(7, (m_tmp4 + 2) & 0xffff);
		r16_w(7, (r16_r(7) + m_tmp1) & 0xffff);
	internal(8);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 7:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	} else {
	internal(2);
	m_taken_irq_vector = 2;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 9:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 11:;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	[[fallthrough]];
case 12:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 13:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	[[fallthrough]];
case 14:;
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 15:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	[[fallthrough]];
case 16:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 17:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	[[fallthrough]];
case 18:;
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
	[[fallthrough]];
case 19:;
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
	[[fallthrough]];
case 20:;
	[[fallthrough]];
case 21:;
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 21;
		} else
			m_inst_substate = 22;
		return;
	}
	[[fallthrough]];
case 22:;
	} else {
	[[fallthrough]];
case 23:;
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 23;
		} else
			m_inst_substate = 24;
		return;
	}
	[[fallthrough]];
case 24:;
	}
	internal(2);
	m_npc = pc24();
	[[fallthrough]];
case 25:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 25;
		} else
			m_inst_substate = 26;
		return;
	}
	[[fallthrough]];
case 26:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	}
	break;
}
	m_inst_substate = 0;
}

void h8500_device::prts_full()
{
	if (h8_maximum_mode()) {
	m_tmp4 = r16_r(7);
	m_cp = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	m_tmp4 = r16_r(7);
	m_pc = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	internal(8);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	} else {
	internal(2);
	m_taken_irq_vector = 2;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
	} else {
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 21;
		} else
			m_inst_substate = 22;
		return;
	}
	}
	internal(2);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 23;
		} else
			m_inst_substate = 24;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	}
}

void h8500_device::prts_partial()
{
switch(m_inst_substate) {
case 0:
	if (h8_maximum_mode()) {
	m_tmp4 = r16_r(7);
	[[fallthrough]];
case 1:;
	m_cp = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	m_tmp4 = r16_r(7);
	[[fallthrough]];
case 3:;
	m_pc = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	internal(8);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	} else {
	internal(2);
	m_taken_irq_vector = 2;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 7:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 9:;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 11:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	[[fallthrough]];
case 12:;
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 13:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	[[fallthrough]];
case 14:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 15:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	[[fallthrough]];
case 16:;
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
	[[fallthrough]];
case 17:;
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	[[fallthrough]];
case 18:;
	[[fallthrough]];
case 19:;
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
	[[fallthrough]];
case 20:;
	} else {
	[[fallthrough]];
case 21:;
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 21;
		} else
			m_inst_substate = 22;
		return;
	}
	[[fallthrough]];
case 22:;
	}
	internal(2);
	m_npc = pc24();
	[[fallthrough]];
case 23:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 23;
		} else
			m_inst_substate = 24;
		return;
	}
	[[fallthrough]];
case 24:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	}
	break;
}
	m_inst_substate = 0;
}

void h8500_device::prtd_16_full()
{
	if (h8_maximum_mode()) {
		m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp4 = r16_r(7);
	m_cp = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	m_tmp4 = r16_r(7);
	m_pc = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	r16_w(7, (m_tmp4 + 2) & 0xffff);
		r16_w(7, (r16_r(7) + m_tmp1) & 0xffff);
	internal(7);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	} else {
	internal(2);
	m_taken_irq_vector = 2;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 21;
		} else
			m_inst_substate = 22;
		return;
	}
	} else {
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 23;
		} else
			m_inst_substate = 24;
		return;
	}
	}
	internal(2);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 25;
		} else
			m_inst_substate = 26;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	}
}

void h8500_device::prtd_16_partial()
{
switch(m_inst_substate) {
case 0:
	if (h8_maximum_mode()) {
	[[fallthrough]];
case 1:;
		m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp4 = r16_r(7);
	[[fallthrough]];
case 3:;
	m_cp = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	m_tmp4 = r16_r(7);
	[[fallthrough]];
case 5:;
	m_pc = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	r16_w(7, (m_tmp4 + 2) & 0xffff);
		r16_w(7, (r16_r(7) + m_tmp1) & 0xffff);
	internal(7);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 7:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	} else {
	internal(2);
	m_taken_irq_vector = 2;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 9:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 11:;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	[[fallthrough]];
case 12:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 13:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	[[fallthrough]];
case 14:;
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 15:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	[[fallthrough]];
case 16:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 17:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	[[fallthrough]];
case 18:;
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
	[[fallthrough]];
case 19:;
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
	[[fallthrough]];
case 20:;
	[[fallthrough]];
case 21:;
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 21;
		} else
			m_inst_substate = 22;
		return;
	}
	[[fallthrough]];
case 22:;
	} else {
	[[fallthrough]];
case 23:;
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 23;
		} else
			m_inst_substate = 24;
		return;
	}
	[[fallthrough]];
case 24:;
	}
	internal(2);
	m_npc = pc24();
	[[fallthrough]];
case 25:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 25;
		} else
			m_inst_substate = 26;
		return;
	}
	[[fallthrough]];
case 26:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	}
	break;
}
	m_inst_substate = 0;
}

void h8500_device::pjmp_rn_full()
{
	if (h8_maximum_mode()) {
		m_cp = r16_r(m_ir[1]) & 0xff;
		m_pc = r16_r(m_ir[1] + 1);
	internal(6);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	} else {
	internal(2);
	m_taken_irq_vector = 2;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	} else {
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	}
	internal(2);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	}
}

void h8500_device::pjmp_rn_partial()
{
switch(m_inst_substate) {
case 0:
	if (h8_maximum_mode()) {
		m_cp = r16_r(m_ir[1]) & 0xff;
		m_pc = r16_r(m_ir[1] + 1);
	internal(6);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 1:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	} else {
	internal(2);
	m_taken_irq_vector = 2;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 3:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 5:;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 7:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 9:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 11:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	[[fallthrough]];
case 12:;
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
	[[fallthrough]];
case 13:;
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	[[fallthrough]];
case 14:;
	[[fallthrough]];
case 15:;
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	[[fallthrough]];
case 16:;
	} else {
	[[fallthrough]];
case 17:;
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	[[fallthrough]];
case 18:;
	}
	internal(2);
	m_npc = pc24();
	[[fallthrough]];
case 19:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
	[[fallthrough]];
case 20:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	}
	break;
}
	m_inst_substate = 0;
}

void h8500_device::pjsr_rn_full()
{
	if (h8_maximum_mode()) {
		m_tmp1 = r16_r(m_ir[1]) & 0xff;
		m_tmp2 = r16_r(m_ir[1] + 1);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, m_tmp4);
		m_cp = m_tmp1;
		m_pc = m_tmp2;
		internal(9);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	} else {
	internal(2);
	m_taken_irq_vector = 2;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
	} else {
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 21;
		} else
			m_inst_substate = 22;
		return;
	}
	}
	internal(2);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 23;
		} else
			m_inst_substate = 24;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	}
}

void h8500_device::pjsr_rn_partial()
{
switch(m_inst_substate) {
case 0:
	if (h8_maximum_mode()) {
		m_tmp1 = r16_r(m_ir[1]) & 0xff;
		m_tmp2 = r16_r(m_ir[1] + 1);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 1:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 3:;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, m_tmp4);
		m_cp = m_tmp1;
		m_pc = m_tmp2;
		internal(9);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	} else {
	internal(2);
	m_taken_irq_vector = 2;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 7:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 9:;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 11:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	[[fallthrough]];
case 12:;
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 13:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	[[fallthrough]];
case 14:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 15:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	[[fallthrough]];
case 16:;
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
	[[fallthrough]];
case 17:;
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	[[fallthrough]];
case 18:;
	[[fallthrough]];
case 19:;
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
	[[fallthrough]];
case 20:;
	} else {
	[[fallthrough]];
case 21:;
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 21;
		} else
			m_inst_substate = 22;
		return;
	}
	[[fallthrough]];
case 22:;
	}
	internal(2);
	m_npc = pc24();
	[[fallthrough]];
case 23:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 23;
		} else
			m_inst_substate = 24;
		return;
	}
	[[fallthrough]];
case 24:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	}
	break;
}
	m_inst_substate = 0;
}

void h8500_device::jsr_rn_full()
{
	m_tmp1 = r16_r(m_ir[1]);
	internal(2);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	r16_w(7, m_tmp4);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(true) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::jsr_rn_partial()
{
switch(m_inst_substate) {
case 0:
	m_tmp1 = r16_r(m_ir[1]);
	internal(2);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 1:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	r16_w(7, m_tmp4);
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(true) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::jmp_rn_full()
{
	m_pc = r16_r(m_ir[1]);
	internal(4);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::jmp_rn_partial()
{
switch(m_inst_substate) {
case 0:
	m_pc = r16_r(m_ir[1]);
	internal(4);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 1:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::jmp_d8r_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (r16_r(m_ir[1]) + m_tmp1) & 0xffff;
	internal(4);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::jmp_d8r_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (r16_r(m_ir[1]) + m_tmp1) & 0xffff;
	internal(4);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::jsr_d8r_full()
{
	m_tmp2 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (r16_r(m_ir[1]) + m_tmp2) & 0xffff;
	internal(1);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, m_tmp4);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	if(true) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::jsr_d8r_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp2 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (r16_r(m_ir[1]) + m_tmp2) & 0xffff;
	internal(1);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 3:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, m_tmp4);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 7:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	if(true) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::jmp_d16r_full()
{
	m_tmp1 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (r16_r(m_ir[1]) + m_tmp1) & 0xffff;
	internal(4);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::jmp_d16r_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (r16_r(m_ir[1]) + m_tmp1) & 0xffff;
	internal(4);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::jsr_d16r_full()
{
	m_tmp2 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (r16_r(m_ir[1]) + m_tmp2) & 0xffff;
	internal(1);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, m_tmp4);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	if(true) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::jsr_d16r_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp2 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (r16_r(m_ir[1]) + m_tmp2) & 0xffff;
	internal(1);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 3:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, m_tmp4);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 7:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	if(true) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::stm_full()
{
	internal(4);
	m_tmp1 = read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	for (m_tmp2 = 7; m_tmp2 != -1; m_tmp2--) {
		if (BIT(m_tmp1, m_tmp2)) {
			m_tmp3 = r16_r(m_tmp2);
			if (m_tmp2 == 7) {
				// the value of R7 that's stored is the pre-instruction SP minus 2
				m_tmp3 = (m_tmp3 - 2) & 0xffff;
			}
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_tmp3);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, m_tmp4);
	internal(2);
		}
	}
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::stm_partial()
{
switch(m_inst_substate) {
case 0:
	internal(4);
	[[fallthrough]];
case 1:;
	m_tmp1 = read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	for (m_tmp2 = 7; m_tmp2 != -1; m_tmp2--) {
		if (BIT(m_tmp1, m_tmp2)) {
			m_tmp3 = r16_r(m_tmp2);
			if (m_tmp2 == 7) {
				// the value of R7 that's stored is the pre-instruction SP minus 2
				m_tmp3 = (m_tmp3 - 2) & 0xffff;
			}
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 3:;
	write16(m_tmp4 | (m_tp << 16), m_tmp3);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, m_tmp4);
	internal(2);
		}
	}
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::pjmp_full()
{
	if (h8_maximum_mode()) {
		m_tmp1 = read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp2 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		m_cp = m_tmp1;
		m_pc = m_tmp2;
	internal(5);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	} else {
	internal(2);
	m_taken_irq_vector = 2;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
	} else {
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 21;
		} else
			m_inst_substate = 22;
		return;
	}
	}
	internal(2);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 23;
		} else
			m_inst_substate = 24;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	}
}

void h8500_device::pjmp_partial()
{
switch(m_inst_substate) {
case 0:
	if (h8_maximum_mode()) {
	[[fallthrough]];
case 1:;
		m_tmp1 = read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	[[fallthrough]];
case 3:;
		m_tmp2 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		m_cp = m_tmp1;
		m_pc = m_tmp2;
	internal(5);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	} else {
	internal(2);
	m_taken_irq_vector = 2;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 7:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 9:;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 11:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	[[fallthrough]];
case 12:;
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 13:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	[[fallthrough]];
case 14:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 15:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	[[fallthrough]];
case 16:;
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
	[[fallthrough]];
case 17:;
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	[[fallthrough]];
case 18:;
	[[fallthrough]];
case 19:;
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
	[[fallthrough]];
case 20:;
	} else {
	[[fallthrough]];
case 21:;
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 21;
		} else
			m_inst_substate = 22;
		return;
	}
	[[fallthrough]];
case 22:;
	}
	internal(2);
	m_npc = pc24();
	[[fallthrough]];
case 23:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 23;
		} else
			m_inst_substate = 24;
		return;
	}
	[[fallthrough]];
case 24:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	}
	break;
}
	m_inst_substate = 0;
}

void h8500_device::rtd_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp4 = r16_r(7);
	m_pc = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	r16_w(7, (r16_r(7) + m_tmp1) & 0xffff);
	internal(6);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::rtd_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp4 = r16_r(7);
	[[fallthrough]];
case 3:;
	m_pc = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	r16_w(7, (r16_r(7) + m_tmp1) & 0xffff);
	internal(6);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::link_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), r16_r(6));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, m_tmp4);
	r16_w(6, r16_r(7));
	r16_w(7, (r16_r(7) + m_tmp1) & 0xffff);
	internal(3);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::link_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 3:;
	write16(m_tmp4 | (m_tp << 16), r16_r(6));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, m_tmp4);
	r16_w(6, r16_r(7));
	r16_w(7, (r16_r(7) + m_tmp1) & 0xffff);
	internal(3);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::jsr_full()
{
	m_tmp1 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, m_tmp4);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	if(true) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::jsr_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 3:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, m_tmp4);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 7:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	if(true) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::rts_full()
{
	m_tmp4 = r16_r(7);
	m_pc = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	internal(6);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::rts_partial()
{
switch(m_inst_substate) {
case 0:
	m_tmp4 = r16_r(7);
	[[fallthrough]];
case 1:;
	m_pc = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	internal(6);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::sleep_full()
{
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	if(m_standby_pending) {
		m_standby_time = total_cycles();
		notify_standby(1);
		suspend(SUSPEND_REASON_CLOCK, true);
		m_standby_cb(1);
	} else {
		while(!m_irq_vector) {
	if(m_icount) { m_icount = m_bcount; } m_inst_substate = 3; return;
		}
		prefetch_done();
	}
}

void h8500_device::sleep_partial()
{
switch(m_inst_substate) {
case 0:
	m_npc = pc24();
	[[fallthrough]];
case 1:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	if(m_standby_pending) {
		m_standby_time = total_cycles();
		notify_standby(1);
		suspend(SUSPEND_REASON_CLOCK, true);
		m_standby_cb(1);
	} else {
		while(!m_irq_vector) {
	if(m_icount) { m_icount = m_bcount; } m_inst_substate = 3; return;
case 3:;
		}
		prefetch_done();
	}
	break;
}
	m_inst_substate = 0;
}

void h8500_device::rtd_16_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp4 = r16_r(7);
	m_pc = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	r16_w(7, (r16_r(7) + m_tmp1) & 0xffff);
	internal(5);
	internal(m_pc & 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::rtd_16_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp4 = r16_r(7);
	[[fallthrough]];
case 3:;
	m_pc = read16(m_tmp4 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, (m_tmp4 + 2) & 0xffff);
	r16_w(7, (r16_r(7) + m_tmp1) & 0xffff);
	internal(5);
	internal(m_pc & 1);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bsr_rel16_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, m_tmp4);
	internal(1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	if(true) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bsr_rel16_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 3:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, m_tmp4);
	internal(1);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 7:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	if(true) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::link_16_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), r16_r(6));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, m_tmp4);
	r16_w(6, r16_r(7));
	r16_w(7, (r16_r(7) + m_tmp1) & 0xffff);
	internal(3);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::link_16_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 3:;
	write16(m_tmp4 | (m_tp << 16), r16_r(6));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, m_tmp4);
	r16_w(6, r16_r(7));
	r16_w(7, (r16_r(7) + m_tmp1) & 0xffff);
	internal(3);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bt_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(true) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bt_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(true) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bf_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(false) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bf_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(false) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bhi_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(!(m_sr & (SR_C|SR_Z))) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bhi_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(!(m_sr & (SR_C|SR_Z))) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bls_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(m_sr & (SR_C|SR_Z)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bls_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(m_sr & (SR_C|SR_Z)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bcc_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(!(m_sr & SR_C)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bcc_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(!(m_sr & SR_C)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bcs_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(m_sr & SR_C) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bcs_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(m_sr & SR_C) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bne_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(!(m_sr & SR_Z)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bne_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(!(m_sr & SR_Z)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::beq_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(m_sr & SR_Z) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::beq_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(m_sr & SR_Z) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bvc_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(!(m_sr & SR_V)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bvc_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(!(m_sr & SR_V)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bvs_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(m_sr & SR_V) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bvs_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(m_sr & SR_V) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bpl_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(!(m_sr & SR_N)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bpl_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(!(m_sr & SR_N)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bmi_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(m_sr & SR_N) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bmi_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(m_sr & SR_N) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bge_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(!((m_sr & (SR_N|SR_V)) == SR_N || (m_sr & (SR_N|SR_V)) == SR_V)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bge_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(!((m_sr & (SR_N|SR_V)) == SR_N || (m_sr & (SR_N|SR_V)) == SR_V)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::blt_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if((m_sr & (SR_N|SR_V)) == SR_N || (m_sr & (SR_N|SR_V)) == SR_V) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::blt_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if((m_sr & (SR_N|SR_V)) == SR_N || (m_sr & (SR_N|SR_V)) == SR_V) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bgt_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(!((m_sr & SR_Z) || (m_sr & (SR_N|SR_V)) == SR_N || (m_sr & (SR_N|SR_V)) == SR_V)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bgt_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(!((m_sr & SR_Z) || (m_sr & (SR_N|SR_V)) == SR_N || (m_sr & (SR_N|SR_V)) == SR_V)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::ble_full()
{
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if((m_sr & SR_Z) || (m_sr & (SR_N|SR_V)) == SR_N || (m_sr & (SR_N|SR_V)) == SR_V) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::ble_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s8(read_imm8());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	internal(1);
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if((m_sr & SR_Z) || (m_sr & (SR_N|SR_V)) == SR_N || (m_sr & (SR_N|SR_V)) == SR_V) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bt_w_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(true) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bt_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(true) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bf_w_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(false) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bf_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(false) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bhi_w_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(!(m_sr & (SR_C|SR_Z))) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bhi_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(!(m_sr & (SR_C|SR_Z))) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bls_w_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(m_sr & (SR_C|SR_Z)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bls_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(m_sr & (SR_C|SR_Z)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bcc_w_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(!(m_sr & SR_C)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bcc_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(!(m_sr & SR_C)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bcs_w_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(m_sr & SR_C) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bcs_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(m_sr & SR_C) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bne_w_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(!(m_sr & SR_Z)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bne_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(!(m_sr & SR_Z)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::beq_w_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(m_sr & SR_Z) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::beq_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(m_sr & SR_Z) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bvc_w_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(!(m_sr & SR_V)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bvc_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(!(m_sr & SR_V)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bvs_w_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(m_sr & SR_V) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bvs_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(m_sr & SR_V) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bpl_w_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(!(m_sr & SR_N)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bpl_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(!(m_sr & SR_N)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bmi_w_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(m_sr & SR_N) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bmi_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(m_sr & SR_N) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bge_w_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(!((m_sr & (SR_N|SR_V)) == SR_N || (m_sr & (SR_N|SR_V)) == SR_V)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bge_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(!((m_sr & (SR_N|SR_V)) == SR_N || (m_sr & (SR_N|SR_V)) == SR_V)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::blt_w_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if((m_sr & (SR_N|SR_V)) == SR_N || (m_sr & (SR_N|SR_V)) == SR_V) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::blt_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if((m_sr & (SR_N|SR_V)) == SR_N || (m_sr & (SR_N|SR_V)) == SR_V) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bgt_w_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if(!((m_sr & SR_Z) || (m_sr & (SR_N|SR_V)) == SR_N || (m_sr & (SR_N|SR_V)) == SR_V)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::bgt_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if(!((m_sr & SR_Z) || (m_sr & (SR_N|SR_V)) == SR_N || (m_sr & (SR_N|SR_V)) == SR_V)) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::ble_w_full()
{
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if((m_sr & SR_Z) || (m_sr & (SR_N|SR_V)) == SR_N || (m_sr & (SR_N|SR_V)) == SR_V) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
}

void h8500_device::ble_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = s16(read_imm16());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp1 = (m_pc + m_tmp1) & 0xffff;
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_tmp3 = m_program->read_byte((m_tmp1 & 0xffff) | (m_cp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if((m_sr & SR_Z) || (m_sr & (SR_N|SR_V)) == SR_N || (m_sr & (SR_N|SR_V)) == SR_V) {
		internal(4 + (m_tmp1 & 1));
		prefetch_switch((m_tmp1 & 0xffff) | (m_cp << 16), m_tmp3);
	}
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::cmp_b_full()
{
	m_tmp1 = read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp2 = r16_r(m_ir[0] & 0x7);
	do_sub8(m_tmp2, m_tmp1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::cmp_b_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp2 = r16_r(m_ir[0] & 0x7);
	do_sub8(m_tmp2, m_tmp1);
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::cmp_w_full()
{
	m_tmp1 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp2 = r16_r(m_ir[0] & 0x7);
	do_sub16(m_tmp2, m_tmp1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::cmp_w_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp2 = r16_r(m_ir[0] & 0x7);
	do_sub16(m_tmp2, m_tmp1);
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::mov_b_imm_full()
{
	m_tmp1 = read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	r8_w(m_ir[0] & 7, m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::mov_b_imm_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	r8_w(m_ir[0] & 7, m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::mov_w_imm_full()
{
	m_tmp1 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	r16_w(m_ir[0] & 7, m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::mov_w_imm_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	r16_w(m_ir[0] & 7, m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	m_npc = pc24();
	[[fallthrough]];
case 3:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::mov_aa8_rn_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
		m_tmp2 = read_imm8() | (m_br << 8);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp1 = read16(m_tmp2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		r16_w(m_ir[0] & 7, m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
		m_tmp2 = read_imm8() | (m_br << 8);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		m_tmp1 = read8(m_tmp2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
		r8_w(m_ir[0] & 7, m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	internal(2 + (m_ppc & 1));
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::mov_aa8_rn_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
		m_tmp2 = read_imm8() | (m_br << 8);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	[[fallthrough]];
case 3:;
		m_tmp1 = read16(m_tmp2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		r16_w(m_ir[0] & 7, m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
	[[fallthrough]];
case 5:;
		m_tmp2 = read_imm8() | (m_br << 8);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	[[fallthrough]];
case 7:;
		m_tmp1 = read8(m_tmp2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
		r8_w(m_ir[0] & 7, m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	internal(2 + (m_ppc & 1));
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::mov_rn_aa8_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
		m_tmp2 = read_imm8() | (m_br << 8);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp1 = r16_r(m_ir[0] & 7);
		write16(m_tmp2, m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
		m_tmp2 = read_imm8() | (m_br << 8);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		m_tmp1 = r8_r(m_ir[0] & 7);
		write8(m_tmp2, m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	internal(2 + (m_ppc & 1));
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::mov_rn_aa8_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
		m_tmp2 = read_imm8() | (m_br << 8);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		m_tmp1 = r16_r(m_ir[0] & 7);
	[[fallthrough]];
case 3:;
		write16(m_tmp2, m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
	[[fallthrough]];
case 5:;
		m_tmp2 = read_imm8() | (m_br << 8);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
		m_tmp1 = r8_r(m_ir[0] & 7);
	[[fallthrough]];
case 7:;
		write8(m_tmp2, m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	internal(2 + (m_ppc & 1));
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::movf_load_full()
{
	m_tmp1 = (r16_r(6) + s8(read_imm8())) & 0xffff;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	if (BIT(m_ir[0], OP_WIDTH)) {
		m_tmp2 = read16(m_tmp1 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		r16_w(m_ir[0] & 7, m_tmp2);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp2);
	} else {
		m_tmp2 = read8(m_tmp1 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		r8_w(m_ir[0] & 7, m_tmp2);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp2);
	}
	internal(2 + (m_ppc & 1));
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::movf_load_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = (r16_r(6) + s8(read_imm8())) & 0xffff;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 3:;
		m_tmp2 = read16(m_tmp1 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		r16_w(m_ir[0] & 7, m_tmp2);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp2);
	} else {
	[[fallthrough]];
case 5:;
		m_tmp2 = read8(m_tmp1 | (m_tp << 16));
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
		r8_w(m_ir[0] & 7, m_tmp2);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp2);
	}
	internal(2 + (m_ppc & 1));
	m_npc = pc24();
	[[fallthrough]];
case 7:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::movf_store_full()
{
	m_tmp1 = (r16_r(6) + s8(read_imm8())) & 0xffff;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	if (BIT(m_ir[0], OP_WIDTH)) {
		m_tmp2 = r16_r(m_ir[0] & 7);
		write16(m_tmp1 | (m_tp << 16), m_tmp2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp2);
	} else {
		m_tmp2 = r8_r(m_ir[0] & 7);
		write8(m_tmp1 | (m_tp << 16), m_tmp2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp2);
	}
	internal(2 + (m_ppc & 1));
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::movf_store_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = (r16_r(6) + s8(read_imm8())) & 0xffff;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	if (BIT(m_ir[0], OP_WIDTH)) {
		m_tmp2 = r16_r(m_ir[0] & 7);
	[[fallthrough]];
case 3:;
		write16(m_tmp1 | (m_tp << 16), m_tmp2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp2);
	} else {
		m_tmp2 = r8_r(m_ir[0] & 7);
	[[fallthrough]];
case 5:;
		write8(m_tmp1 | (m_tp << 16), m_tmp2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp2);
	}
	internal(2 + (m_ppc & 1));
	m_npc = pc24();
	[[fallthrough]];
case 7:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::dadd_full()
{
	m_tmp1 = r8_r(m_ir[0] & 7);
	m_tmp2 = r8_r(op_byte());
	r8_w(op_byte(), do_dadd8(m_tmp2, m_tmp1));
	internal(1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::dadd_partial()
{
switch(m_inst_substate) {
case 0:
	m_tmp1 = r8_r(m_ir[0] & 7);
	m_tmp2 = r8_r(op_byte());
	r8_w(op_byte(), do_dadd8(m_tmp2, m_tmp1));
	internal(1);
	m_npc = pc24();
	[[fallthrough]];
case 1:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::cmp_ea_8_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
		m_tmp1 = s8(read_imm8()) & 0xffff;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp2 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		do_sub16(m_tmp2, m_tmp1);
	} else {
		m_tmp1 = read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		m_tmp2 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
		do_sub8(m_tmp2, m_tmp1);
	}
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::cmp_ea_8_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
		m_tmp1 = s8(read_imm8()) & 0xffff;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	[[fallthrough]];
case 3:;
		m_tmp2 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		do_sub16(m_tmp2, m_tmp1);
	} else {
	[[fallthrough]];
case 5:;
		m_tmp1 = read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	[[fallthrough]];
case 7:;
		m_tmp2 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
		do_sub8(m_tmp2, m_tmp1);
	}
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::cmp_ea_16_full()
{
	m_tmp1 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	if (BIT(m_ir[0], OP_WIDTH)) {
		m_tmp2 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		do_sub16(m_tmp2, m_tmp1);
	} else {
		m_tmp1 &= 0xff;
		m_tmp2 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		do_sub8(m_tmp2, m_tmp1);
	}
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::cmp_ea_16_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 3:;
		m_tmp2 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		do_sub16(m_tmp2, m_tmp1);
	} else {
		m_tmp1 &= 0xff;
	[[fallthrough]];
case 5:;
		m_tmp2 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
		do_sub8(m_tmp2, m_tmp1);
	}
	m_npc = pc24();
	[[fallthrough]];
case 7:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::mov_b_imm_ea_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
		m_tmp1 = s8(read_imm8()) & 0xffff;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
		m_tmp1 = read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	internal(2 - ea_align());
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::mov_b_imm_ea_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
		m_tmp1 = s8(read_imm8()) & 0xffff;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	[[fallthrough]];
case 3:;
		write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
	[[fallthrough]];
case 5:;
		m_tmp1 = read_imm8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	[[fallthrough]];
case 7:;
		write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	internal(2 - ea_align());
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::mov_w_imm_ea_full()
{
	m_tmp1 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	if (BIT(m_ir[0], OP_WIDTH)) {
		write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
		m_tmp1 &= 0xff;
		write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	internal(1 + ea_align());
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::mov_w_imm_ea_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = read_imm16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 3:;
		write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
		m_tmp1 &= 0xff;
	[[fallthrough]];
case 5:;
		write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	internal(1 + ea_align());
	m_npc = pc24();
	[[fallthrough]];
case 7:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::add_q_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
		m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		if (!(op_byte() & 0x4)) {
			m_tmp2 = do_add16(m_tmp1, (op_byte() & 1) + 1);
		} else {
			if (op_byte() & 1) {
				m_tmp2 = do_add16(m_tmp1, -2);
			} else {
				m_tmp2 = do_add16(m_tmp1, -1);
			}
		}
		write_ea_16(m_tmp2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
		m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		if (!(op_byte() & 0x4)) {
			m_tmp2 = do_add8(m_tmp1, (op_byte() & 1) + 1);
		} else {
			if (op_byte() & 1) {
				m_tmp2 = do_add8(m_tmp1, -2);
			} else {
				m_tmp2 = do_add8(m_tmp1, -1);
			}
		}
		write_ea_8(m_tmp2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::add_q_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
		m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		if (!(op_byte() & 0x4)) {
			m_tmp2 = do_add16(m_tmp1, (op_byte() & 1) + 1);
		} else {
			if (op_byte() & 1) {
				m_tmp2 = do_add16(m_tmp1, -2);
			} else {
				m_tmp2 = do_add16(m_tmp1, -1);
			}
		}
	[[fallthrough]];
case 3:;
		write_ea_16(m_tmp2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
		m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
		if (!(op_byte() & 0x4)) {
			m_tmp2 = do_add8(m_tmp1, (op_byte() & 1) + 1);
		} else {
			if (op_byte() & 1) {
				m_tmp2 = do_add8(m_tmp1, -2);
			} else {
				m_tmp2 = do_add8(m_tmp1, -1);
			}
		}
	[[fallthrough]];
case 7:;
		write_ea_8(m_tmp2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::swap_full()
{
	m_tmp1 = r16_r(m_ir[0] & 7);
	m_tmp2 = ((m_tmp1 & 0xff) << 8) | ((m_tmp1 >> 8) & 0xff);
	r16_w(m_ir[0] & 7, m_tmp2);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp2);
	internal(1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::swap_partial()
{
switch(m_inst_substate) {
case 0:
	m_tmp1 = r16_r(m_ir[0] & 7);
	m_tmp2 = ((m_tmp1 & 0xff) << 8) | ((m_tmp1 >> 8) & 0xff);
	r16_w(m_ir[0] & 7, m_tmp2);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp2);
	internal(1);
	m_npc = pc24();
	[[fallthrough]];
case 1:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::exts_full()
{
	m_tmp1 = s8(r8_r(m_ir[0]));
	r16_w(m_ir[0], m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	m_sr &= ~SR_C;
	internal(1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::exts_partial()
{
switch(m_inst_substate) {
case 0:
	m_tmp1 = s8(r8_r(m_ir[0]));
	r16_w(m_ir[0], m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	m_sr &= ~SR_C;
	internal(1);
	m_npc = pc24();
	[[fallthrough]];
case 1:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::extu_full()
{
	m_tmp1 = u8(r8_r(m_ir[0]));
	r16_w(m_ir[0], m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	m_sr &= ~SR_C;
	internal(1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::extu_partial()
{
switch(m_inst_substate) {
case 0:
	m_tmp1 = u8(r8_r(m_ir[0]));
	r16_w(m_ir[0], m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	m_sr &= ~SR_C;
	internal(1);
	m_npc = pc24();
	[[fallthrough]];
case 1:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::clr_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	write_ea_16(0);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	} else {
	write_ea_8(0);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	}
	m_sr = (m_sr & ~(SR_N | SR_V | SR_C)) | SR_Z;
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::clr_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	write_ea_16(0);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	} else {
	[[fallthrough]];
case 3:;
	write_ea_8(0);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	}
	m_sr = (m_sr & ~(SR_N | SR_V | SR_C)) | SR_Z;
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::neg_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp1 = do_sub16(0, m_tmp1);
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		m_tmp1 = do_sub8(0, m_tmp1);
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::neg_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		m_tmp1 = do_sub16(0, m_tmp1);
	[[fallthrough]];
case 3:;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
		m_tmp1 = do_sub8(0, m_tmp1);
	[[fallthrough]];
case 7:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::not_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp1 ^= 0xffff;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		m_tmp1 ^= 0xff;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::not_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		m_tmp1 ^= 0xffff;
	[[fallthrough]];
case 3:;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
	[[fallthrough]];
case 5:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
		m_tmp1 ^= 0xff;
	[[fallthrough]];
case 7:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::tst_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		do_sub16(m_tmp1, 0);
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		do_sub8(m_tmp1, 0);
	}
	m_sr &= ~(SR_V | SR_C);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::tst_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		do_sub16(m_tmp1, 0);
	} else {
	[[fallthrough]];
case 3:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		do_sub8(m_tmp1, 0);
	}
	m_sr &= ~(SR_V | SR_C);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::tas_full()
{
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	do_sub8(m_tmp1, 0);
	m_sr &= ~(SR_V | SR_C);
	m_tmp1 |= 0x80;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	ea_time(2, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::tas_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	do_sub8(m_tmp1, 0);
	m_sr &= ~(SR_V | SR_C);
	m_tmp1 |= 0x80;
	[[fallthrough]];
case 3:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	ea_time(2, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::shal_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp1 = do_shal16(m_tmp1);
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		m_tmp1 = do_shal8(m_tmp1);
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::shal_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		m_tmp1 = do_shal16(m_tmp1);
	[[fallthrough]];
case 3:;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
		m_tmp1 = do_shal8(m_tmp1);
	[[fallthrough]];
case 7:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::shar_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp1 = do_shar16(m_tmp1);
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		m_tmp1 = do_shar8(m_tmp1);
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::shar_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		m_tmp1 = do_shar16(m_tmp1);
	[[fallthrough]];
case 3:;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
		m_tmp1 = do_shar8(m_tmp1);
	[[fallthrough]];
case 7:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::shll_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp1 = do_shll16(m_tmp1);
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		m_tmp1 = do_shll8(m_tmp1);
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::shll_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		m_tmp1 = do_shll16(m_tmp1);
	[[fallthrough]];
case 3:;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
		m_tmp1 = do_shll8(m_tmp1);
	[[fallthrough]];
case 7:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::shlr_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp1 = do_shlr16(m_tmp1);
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		m_tmp1 = do_shlr8(m_tmp1);
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::shlr_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		m_tmp1 = do_shlr16(m_tmp1);
	[[fallthrough]];
case 3:;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
		m_tmp1 = do_shlr8(m_tmp1);
	[[fallthrough]];
case 7:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::rotl_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp1 = do_rotl16(m_tmp1);
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		m_tmp1 = do_rotl8(m_tmp1);
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::rotl_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		m_tmp1 = do_rotl16(m_tmp1);
	[[fallthrough]];
case 3:;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
		m_tmp1 = do_rotl8(m_tmp1);
	[[fallthrough]];
case 7:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::rotr_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp1 = do_rotr16(m_tmp1);
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		m_tmp1 = do_rotr8(m_tmp1);
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::rotr_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		m_tmp1 = do_rotr16(m_tmp1);
	[[fallthrough]];
case 3:;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
		m_tmp1 = do_rotr8(m_tmp1);
	[[fallthrough]];
case 7:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::rotxl_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp1 = do_rotxl16(m_tmp1);
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		m_tmp1 = do_rotxl8(m_tmp1);
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::rotxl_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		m_tmp1 = do_rotxl16(m_tmp1);
	[[fallthrough]];
case 3:;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
		m_tmp1 = do_rotxl8(m_tmp1);
	[[fallthrough]];
case 7:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::rotxr_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp1 = do_rotxr16(m_tmp1);
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		m_tmp1 = do_rotxr8(m_tmp1);
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::rotxr_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		m_tmp1 = do_rotxr16(m_tmp1);
	[[fallthrough]];
case 3:;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
		m_tmp1 = do_rotxr8(m_tmp1);
	[[fallthrough]];
case 7:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	}
	ea_time(0, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::add_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp2 = r16_r(op_byte());
		r16_w(op_byte(), do_add16(m_tmp2, m_tmp1));
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_tmp2 = r8_r(op_byte());
		r8_w(op_byte(), do_add8(m_tmp2, m_tmp1));
	}
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::add_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp2 = r16_r(op_byte());
		r16_w(op_byte(), do_add16(m_tmp2, m_tmp1));
	} else {
	[[fallthrough]];
case 3:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_tmp2 = r8_r(op_byte());
		r8_w(op_byte(), do_add8(m_tmp2, m_tmp1));
	}
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::adds_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp2 = r16_r(op_byte());
		r16_w(op_byte(), do_adds16(m_tmp2, m_tmp1));
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		r16_w(op_byte(), do_adds16(r16_r(op_byte()), s8(m_tmp1) & 0xffff));
	}
	ea_time(1, 0, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::adds_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp2 = r16_r(op_byte());
		r16_w(op_byte(), do_adds16(m_tmp2, m_tmp1));
	} else {
	[[fallthrough]];
case 3:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		r16_w(op_byte(), do_adds16(r16_r(op_byte()), s8(m_tmp1) & 0xffff));
	}
	ea_time(1, 0, 0);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::sub_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp2 = r16_r(op_byte());
		r16_w(op_byte(), do_sub16(m_tmp2, m_tmp1));
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_tmp2 = r8_r(op_byte());
		r8_w(op_byte(), do_sub8(m_tmp2, m_tmp1));
	}
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::sub_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp2 = r16_r(op_byte());
		r16_w(op_byte(), do_sub16(m_tmp2, m_tmp1));
	} else {
	[[fallthrough]];
case 3:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_tmp2 = r8_r(op_byte());
		r8_w(op_byte(), do_sub8(m_tmp2, m_tmp1));
	}
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::subs_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp2 = r16_r(op_byte());
		r16_w(op_byte(), do_subs16(m_tmp2, m_tmp1));
	} else {
		// a byte source is sign-extended and Rd is always accessed as a
		// word (Programming Manual section 2.2.53)
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		r16_w(op_byte(), do_subs16(r16_r(op_byte()), s8(m_tmp1) & 0xffff));
	}
	ea_time(1, 0, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::subs_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp2 = r16_r(op_byte());
		r16_w(op_byte(), do_subs16(m_tmp2, m_tmp1));
	} else {
		// a byte source is sign-extended and Rd is always accessed as a
		// word (Programming Manual section 2.2.53)
	[[fallthrough]];
case 3:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		r16_w(op_byte(), do_subs16(r16_r(op_byte()), s8(m_tmp1) & 0xffff));
	}
	ea_time(1, 0, 0);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::or_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp2 = r16_r(op_byte());
		m_tmp1 |= m_tmp2;
		r16_w(op_byte(), m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_tmp2 = r8_r(op_byte());
		m_tmp1 |= m_tmp2;
		r8_w(op_byte(), m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::or_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp2 = r16_r(op_byte());
		m_tmp1 |= m_tmp2;
		r16_w(op_byte(), m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
	[[fallthrough]];
case 3:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_tmp2 = r8_r(op_byte());
		m_tmp1 |= m_tmp2;
		r8_w(op_byte(), m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bset_full()
{
	m_tmp2 = r16_r(op_byte());
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 |= 1 << ((m_tmp2) & 0xf);
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 |= 1 << ((m_tmp2) & 0xf);
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	}
	ea_time(2, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::bset_partial()
{
switch(m_inst_substate) {
case 0:
	m_tmp2 = r16_r(op_byte());
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 |= 1 << ((m_tmp2) & 0xf);
	[[fallthrough]];
case 3:;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 |= 1 << ((m_tmp2) & 0xf);
	[[fallthrough]];
case 7:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	}
	ea_time(2, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::orc_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
		if (!(op_byte() & 0x7)) {		// only control register 0 (SR) is valid for 16-bit ORC
			m_sr = (m_sr | read_ea_16()) & SR_MASK;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
			update_irq_filter();
		}
	} else {
		m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		switch (op_byte() & 7) {
			case 1:	// CCR (low byte of SR; bits 7-4 are reserved)
				m_sr |= m_tmp1 & 0x0f;
				break;
			case 3: // BR
				m_br |= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_br);
				break;
			case 4: // EP
				m_ep |= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_ep);
				break;
			case 5: // DP
				m_dp |= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_dp);
				break;
			case 7: // TP
				m_tp |= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tp);
				break;
			default:
				logerror("H8/500: invalid ORC destination %d\n", op_byte() & 7);
				break;
		}
	}
	internal(BIT(m_ir[0], OP_WIDTH) ? 5 : 2);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
}

void h8500_device::orc_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
		if (!(op_byte() & 0x7)) {		// only control register 0 (SR) is valid for 16-bit ORC
	[[fallthrough]];
case 1:;
			m_sr = (m_sr | read_ea_16()) & SR_MASK;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
			update_irq_filter();
		}
	} else {
	[[fallthrough]];
case 3:;
		m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		switch (op_byte() & 7) {
			case 1:	// CCR (low byte of SR; bits 7-4 are reserved)
				m_sr |= m_tmp1 & 0x0f;
				break;
			case 3: // BR
				m_br |= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_br);
				break;
			case 4: // EP
				m_ep |= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_ep);
				break;
			case 5: // DP
				m_dp |= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_dp);
				break;
			case 7: // TP
				m_tp |= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tp);
				break;
			default:
				logerror("H8/500: invalid ORC destination %d\n", op_byte() & 7);
				break;
		}
	}
	internal(BIT(m_ir[0], OP_WIDTH) ? 5 : 2);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::and_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp1 &= r16_r(op_byte());
		r16_w(op_byte(), m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		m_tmp1 &= r8_r(op_byte());
		r8_w(op_byte(), m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::and_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		m_tmp1 &= r16_r(op_byte());
		r16_w(op_byte(), m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
	[[fallthrough]];
case 3:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		m_tmp1 &= r8_r(op_byte());
		r8_w(op_byte(), m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bclr_full()
{
	m_tmp2 = r16_r(op_byte());
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 &= ~(1 << ((m_tmp2) & 0xf));
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 &= ~(1 << ((m_tmp2) & 0xf));
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	}
	ea_time(2, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::bclr_partial()
{
switch(m_inst_substate) {
case 0:
	m_tmp2 = r16_r(op_byte());
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 &= ~(1 << ((m_tmp2) & 0xf));
	[[fallthrough]];
case 3:;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 &= ~(1 << ((m_tmp2) & 0xf));
	[[fallthrough]];
case 7:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	}
	ea_time(2, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::andc_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
		if (!(op_byte() & 0x7)) {		// only control register 0 (SR) is valid for 16-bit ANDC
			m_sr &= read_ea_16() & SR_MASK;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
			update_irq_filter();
		}
	} else {
		m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		switch (op_byte() & 7) {
			case 1:	// CCR (low byte of SR; bits 7-4 are reserved)
				m_sr &= 0xff00 | (m_tmp1 & 0x0f);
				break;
			case 3: // BR
				m_br &= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_br);
				break;
			case 4: // EP
				m_ep &= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_ep);
				break;
			case 5: // DP
				m_dp &= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_dp);
				break;
			case 7: // TP
				m_tp &= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tp);
				break;
			default:
				logerror("H8/500: invalid ANDC destination %d\n", op_byte() & 7);
				break;
		}
	}
	internal(BIT(m_ir[0], OP_WIDTH) ? 5 : 2);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
}

void h8500_device::andc_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
		if (!(op_byte() & 0x7)) {		// only control register 0 (SR) is valid for 16-bit ANDC
	[[fallthrough]];
case 1:;
			m_sr &= read_ea_16() & SR_MASK;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
			update_irq_filter();
		}
	} else {
	[[fallthrough]];
case 3:;
		m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		switch (op_byte() & 7) {
			case 1:	// CCR (low byte of SR; bits 7-4 are reserved)
				m_sr &= 0xff00 | (m_tmp1 & 0x0f);
				break;
			case 3: // BR
				m_br &= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_br);
				break;
			case 4: // EP
				m_ep &= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_ep);
				break;
			case 5: // DP
				m_dp &= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_dp);
				break;
			case 7: // TP
				m_tp &= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tp);
				break;
			default:
				logerror("H8/500: invalid ANDC destination %d\n", op_byte() & 7);
				break;
		}
	}
	internal(BIT(m_ir[0], OP_WIDTH) ? 5 : 2);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::xor_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp2 = r16_r(op_byte());
		m_tmp1 ^= m_tmp2;
		r16_w(op_byte(), m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_tmp2 = r8_r(op_byte());
		m_tmp1 ^= m_tmp2;
		r8_w(op_byte(), m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::xor_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp2 = r16_r(op_byte());
		m_tmp1 ^= m_tmp2;
		r16_w(op_byte(), m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
	[[fallthrough]];
case 3:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_tmp2 = r8_r(op_byte());
		m_tmp1 ^= m_tmp2;
		r8_w(op_byte(), m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bnot_full()
{
	m_tmp2 = r16_r(op_byte());
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 ^= 1 << ((m_tmp2) & 0xf);
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 ^= 1 << ((m_tmp2) & 0xf);
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	}
	ea_time(2, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::bnot_partial()
{
switch(m_inst_substate) {
case 0:
	m_tmp2 = r16_r(op_byte());
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 ^= 1 << ((m_tmp2) & 0xf);
	[[fallthrough]];
case 3:;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 ^= 1 << ((m_tmp2) & 0xf);
	[[fallthrough]];
case 7:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	}
	ea_time(2, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::xorc_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
		if (!(op_byte() & 0x7)) {		// only control register 0 (SR) is valid for 16-bit XORC
			m_sr = (m_sr ^ read_ea_16()) & SR_MASK;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
			update_irq_filter();
		}
	} else {
		m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		switch (op_byte() & 7) {
			case 1:	// CCR (low byte of SR; bits 7-4 are reserved)
				m_sr ^= m_tmp1 & 0x0f;
				break;
			case 3: // BR
				m_br ^= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_br);
				break;
			case 4: // EP
				m_ep ^= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_ep);
				break;
			case 5: // DP
				m_dp ^= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_dp);
				break;
			case 7: // TP
				m_tp ^= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tp);
				break;
			default:
				logerror("H8/500: invalid XORC destination %d\n", op_byte() & 7);
				break;
		}
	}
	internal(BIT(m_ir[0], OP_WIDTH) ? 5 : 2);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
}

void h8500_device::xorc_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
		if (!(op_byte() & 0x7)) {		// only control register 0 (SR) is valid for 16-bit XORC
	[[fallthrough]];
case 1:;
			m_sr = (m_sr ^ read_ea_16()) & SR_MASK;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
			update_irq_filter();
		}
	} else {
	[[fallthrough]];
case 3:;
		m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		switch (op_byte() & 7) {
			case 1:	// CCR (low byte of SR; bits 7-4 are reserved)
				m_sr ^= m_tmp1 & 0x0f;
				break;
			case 3: // BR
				m_br ^= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_br);
				break;
			case 4: // EP
				m_ep ^= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_ep);
				break;
			case 5: // DP
				m_dp ^= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_dp);
				break;
			case 7: // TP
				m_tp ^= m_tmp1 & 0xff;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tp);
				break;
			default:
				logerror("H8/500: invalid XORC destination %d\n", op_byte() & 7);
				break;
		}
	}
	internal(BIT(m_ir[0], OP_WIDTH) ? 5 : 2);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::cmp_ea_rd_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = r16_r(op_byte());
	m_tmp2 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		do_sub16(m_tmp1, m_tmp2);
	} else {
	m_tmp1 = r8_r(op_byte());
	m_tmp2 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		do_sub8(m_tmp1, m_tmp2);
	}
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::cmp_ea_rd_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = r16_r(op_byte());
	[[fallthrough]];
case 1:;
	m_tmp2 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		do_sub16(m_tmp1, m_tmp2);
	} else {
	m_tmp1 = r8_r(op_byte());
	[[fallthrough]];
case 3:;
	m_tmp2 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		do_sub8(m_tmp1, m_tmp2);
	}
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::btst_rn_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp2 = r16_r(op_byte());
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_tmp2 = r8_r(op_byte());
	}
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	ea_time(1, 0, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::btst_rn_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp2 = r16_r(op_byte());
	} else {
	[[fallthrough]];
case 3:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_tmp2 = r8_r(op_byte());
	}
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	ea_time(1, 0, 0);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::movg_r_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		r16_w(op_byte(), m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		r8_w(op_byte(), m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::movg_r_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		r16_w(op_byte(), m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
	[[fallthrough]];
case 3:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		r8_w(op_byte(), m_tmp1);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::ldc_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
		// word-size LDC is documented for SR only; the 8-bit page registers take the
		// low byte of the word (undocumented, used by Roland SC-55 firmware)
		m_tmp1 = op_byte() & 7;
		if (m_tmp1 == 0) {
			m_sr = read_ea_16() & SR_MASK;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
			update_irq_filter();
		} else if (m_tmp1 == 3) {
			m_br = read_ea_16() & 0xff;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		} else if (m_tmp1 == 4) {
			// Alesis QS IRQ handlers do STC.W EP,@-SP / LDC.W @SP+, EP and expect DP
			// to also be restored.
			m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
			m_ep = (m_tmp1 >> 8) & 0xff;
			m_dp = m_tmp1 & 0xff;
		} else if (m_tmp1 == 5) {
			m_dp = read_ea_16() & 0xff;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
		} else {
			logerror("H8/500: invalid word LDC destination %d\n", m_tmp1);
		}
	} else if ((op_byte() & 7) == 4 && (m_ir[0] == 0xb7 || m_ir[0] == 0xc7)) {
		// Byte-size LDC/STC of EP via @-SP/@SP+ is promoted to a word
		// transfer like all stack accesses, and the other half of the word is the
		// adjacent page register.
		// Roland RD-500 depends heavily on this being true.
		m_ir[0] |= 1 << OP_WIDTH;
		m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
		m_ir[0] &= ~(1 << OP_WIDTH);
		m_ep = (m_tmp1 >> 8) & 0xff;
		m_dp = m_tmp1 & 0xff;
	} else {
		m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
		switch (op_byte() & 7) {
			case 1:	// CCR (low byte of SR; bits 7-4 are reserved)
				m_sr = (m_sr & 0xff00) | (m_tmp1 & 0x0f);
				break;
			case 3: // BR
				m_br = m_tmp1 & 0xff;
				break;
			case 4: // EP
				m_ep = m_tmp1 & 0xff;
				break;
			case 5: // DP
				m_dp = m_tmp1 & 0xff;
				break;
			case 7: // TP
				m_tp = m_tmp1 & 0xff;
				break;
			default:
				logerror("H8/500: invalid LDC destination %d\n", op_byte() & 7);
				break;
		}
	}
	internal(BIT(m_ir[0], OP_WIDTH) ? 2 : 1);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
}

void h8500_device::ldc_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
		// word-size LDC is documented for SR only; the 8-bit page registers take the
		// low byte of the word (undocumented, used by Roland SC-55 firmware)
		m_tmp1 = op_byte() & 7;
		if (m_tmp1 == 0) {
	[[fallthrough]];
case 1:;
			m_sr = read_ea_16() & SR_MASK;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
			update_irq_filter();
		} else if (m_tmp1 == 3) {
	[[fallthrough]];
case 3:;
			m_br = read_ea_16() & 0xff;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		} else if (m_tmp1 == 4) {
			// Alesis QS IRQ handlers do STC.W EP,@-SP / LDC.W @SP+, EP and expect DP
			// to also be restored.
	[[fallthrough]];
case 5:;
			m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
			m_ep = (m_tmp1 >> 8) & 0xff;
			m_dp = m_tmp1 & 0xff;
		} else if (m_tmp1 == 5) {
	[[fallthrough]];
case 7:;
			m_dp = read_ea_16() & 0xff;
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
		} else {
			logerror("H8/500: invalid word LDC destination %d\n", m_tmp1);
		}
	} else if ((op_byte() & 7) == 4 && (m_ir[0] == 0xb7 || m_ir[0] == 0xc7)) {
		// Byte-size LDC/STC of EP via @-SP/@SP+ is promoted to a word
		// transfer like all stack accesses, and the other half of the word is the
		// adjacent page register.
		// Roland RD-500 depends heavily on this being true.
		m_ir[0] |= 1 << OP_WIDTH;
	[[fallthrough]];
case 9:;
		m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
		m_ir[0] &= ~(1 << OP_WIDTH);
		m_ep = (m_tmp1 >> 8) & 0xff;
		m_dp = m_tmp1 & 0xff;
	} else {
	[[fallthrough]];
case 11:;
		m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	[[fallthrough]];
case 12:;
		switch (op_byte() & 7) {
			case 1:	// CCR (low byte of SR; bits 7-4 are reserved)
				m_sr = (m_sr & 0xff00) | (m_tmp1 & 0x0f);
				break;
			case 3: // BR
				m_br = m_tmp1 & 0xff;
				break;
			case 4: // EP
				m_ep = m_tmp1 & 0xff;
				break;
			case 5: // DP
				m_dp = m_tmp1 & 0xff;
				break;
			case 7: // TP
				m_tp = m_tmp1 & 0xff;
				break;
			default:
				logerror("H8/500: invalid LDC destination %d\n", op_byte() & 7);
				break;
		}
	}
	internal(BIT(m_ir[0], OP_WIDTH) ? 2 : 1);
	m_npc = pc24();
	[[fallthrough]];
case 13:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	[[fallthrough]];
case 14:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::movg_w_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
		m_tmp1 = r16_r(op_byte());
		if ((m_ir[0] & 0xf0) == 0xb0 && !((m_ir[0] ^ op_byte()) & 7))
			m_tmp1 = (m_tmp1 - 2) & 0xffff;
		write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
		m_tmp1 = r8_r(op_byte());
		write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::movg_w_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
		m_tmp1 = r16_r(op_byte());
		if ((m_ir[0] & 0xf0) == 0xb0 && !((m_ir[0] ^ op_byte()) & 7))
			m_tmp1 = (m_tmp1 - 2) & 0xffff;
	[[fallthrough]];
case 1:;
		write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp1);
	} else {
		m_tmp1 = r8_r(op_byte());
	[[fallthrough]];
case 3:;
		write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp1);
	}
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::xch_full()
{
	m_tmp1 = r16_r(m_ir[0] & 7);
	m_tmp2 = r16_r(m_ir[1] & 7);
	r16_w(m_ir[0] & 7, m_tmp2);
	r16_w(m_ir[1] & 7, m_tmp1);
	internal(2);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::xch_partial()
{
switch(m_inst_substate) {
case 0:
	m_tmp1 = r16_r(m_ir[0] & 7);
	m_tmp2 = r16_r(m_ir[1] & 7);
	r16_w(m_ir[0] & 7, m_tmp2);
	r16_w(m_ir[1] & 7, m_tmp1);
	internal(2);
	m_npc = pc24();
	[[fallthrough]];
case 1:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::stc_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
		// word-size STC is documented for SR only; the 8-bit page registers are
		// stored duplicated in both bytes (undocumented, used by Roland SC-55 firmware)
		m_tmp1 = op_byte() & 7;
		if (m_tmp1 == 0) {
			write_ea_16(m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		} else if (m_tmp1 == 3) {
			write_ea_16((u32(m_br) << 8) | m_br);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		} else if (m_tmp1 == 4) {
			// EP:DP pair, see LDC
			write_ea_16((u32(m_ep) << 8) | m_dp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
		} else if (m_tmp1 == 5) {
			write_ea_16((u32(m_dp) << 8) | m_dp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
		} else {
			logerror("H8/500: invalid word STC source %d\n", m_tmp1);
		}
	} else if ((op_byte() & 7) == 4 && (m_ir[0] == 0xb7 || m_ir[0] == 0xc7)) {
		// see LDC: stack-promoted byte STC of EP pushes the EP:DP pair,
		// EP in the even (first) byte and DP in the odd one
		m_tmp2 = (u32(m_ep) << 8) | m_dp;
		m_ir[0] |= 1 << OP_WIDTH;
		write_ea_16(m_tmp2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
		m_ir[0] &= ~(1 << OP_WIDTH);
	} else {
		m_tmp2 = 0;
		switch (op_byte() & 7) {
			case 1:	// CCR (low byte of SR)
				m_tmp2 = m_sr & 0xff;
				break;
			case 3: // BR
				m_tmp2 = m_br;
				break;
			case 4: // EP
				m_tmp2 = m_ep;
				break;
			case 5: // DP
				m_tmp2 = m_dp;
				break;
			case 7: // TP
				m_tmp2 = m_tp;
				break;
			default:
				fatalerror("H8/500: invalid STC source %d\n", op_byte() & 7);
				break;
		}
		write_ea_8(m_tmp2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	}
	internal(2);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::stc_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
		// word-size STC is documented for SR only; the 8-bit page registers are
		// stored duplicated in both bytes (undocumented, used by Roland SC-55 firmware)
		m_tmp1 = op_byte() & 7;
		if (m_tmp1 == 0) {
	[[fallthrough]];
case 1:;
			write_ea_16(m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		} else if (m_tmp1 == 3) {
	[[fallthrough]];
case 3:;
			write_ea_16((u32(m_br) << 8) | m_br);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		} else if (m_tmp1 == 4) {
			// EP:DP pair, see LDC
	[[fallthrough]];
case 5:;
			write_ea_16((u32(m_ep) << 8) | m_dp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
		} else if (m_tmp1 == 5) {
	[[fallthrough]];
case 7:;
			write_ea_16((u32(m_dp) << 8) | m_dp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
		} else {
			logerror("H8/500: invalid word STC source %d\n", m_tmp1);
		}
	} else if ((op_byte() & 7) == 4 && (m_ir[0] == 0xb7 || m_ir[0] == 0xc7)) {
		// see LDC: stack-promoted byte STC of EP pushes the EP:DP pair,
		// EP in the even (first) byte and DP in the odd one
		m_tmp2 = (u32(m_ep) << 8) | m_dp;
		m_ir[0] |= 1 << OP_WIDTH;
	[[fallthrough]];
case 9:;
		write_ea_16(m_tmp2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
		m_ir[0] &= ~(1 << OP_WIDTH);
	} else {
		m_tmp2 = 0;
		switch (op_byte() & 7) {
			case 1:	// CCR (low byte of SR)
				m_tmp2 = m_sr & 0xff;
				break;
			case 3: // BR
				m_tmp2 = m_br;
				break;
			case 4: // EP
				m_tmp2 = m_ep;
				break;
			case 5: // DP
				m_tmp2 = m_dp;
				break;
			case 7: // TP
				m_tmp2 = m_tp;
				break;
			default:
				fatalerror("H8/500: invalid STC source %d\n", op_byte() & 7);
				break;
		}
	[[fallthrough]];
case 11:;
		write_ea_8(m_tmp2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	[[fallthrough]];
case 12:;
	}
	internal(2);
	m_npc = pc24();
	[[fallthrough]];
case 13:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	[[fallthrough]];
case 14:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::addx_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_tmp2 = r16_r(op_byte());
		r16_w(op_byte(), do_addx16(m_tmp2, m_tmp1));
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_tmp2 = r8_r(op_byte());
		r8_w(op_byte(), do_addx8(m_tmp2, m_tmp1));
	}
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::addx_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_tmp2 = r16_r(op_byte());
		r16_w(op_byte(), do_addx16(m_tmp2, m_tmp1));
	} else {
	[[fallthrough]];
case 3:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_tmp2 = r8_r(op_byte());
		r8_w(op_byte(), do_addx8(m_tmp2, m_tmp1));
	}
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::mulxu_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
		m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp2 = r16_r(op_byte());
		m_tmp2 *= m_tmp1;
		r16_w(op_byte(), m_tmp2 >> 16);
		r16_w(op_byte() + 1, m_tmp2 & 0xffff);
		m_sr &= ~(SR_C | SR_N | SR_V | SR_Z);
		m_sr |= nz32(m_tmp2);
		ea_time(21, 20, 21);
	} else {
		m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		m_tmp2 = r8_r(op_byte());
		m_tmp2 *= m_tmp1;
		r16_w(op_byte(), m_tmp2 & 0xffff);
		m_sr &= ~(SR_C | SR_N | SR_V | SR_Z);
		m_sr |= nz16(m_tmp2);
		ea_time(14, 14, 15);
	}
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::mulxu_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
		m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		m_tmp2 = r16_r(op_byte());
		m_tmp2 *= m_tmp1;
		r16_w(op_byte(), m_tmp2 >> 16);
		r16_w(op_byte() + 1, m_tmp2 & 0xffff);
		m_sr &= ~(SR_C | SR_N | SR_V | SR_Z);
		m_sr |= nz32(m_tmp2);
		ea_time(21, 20, 21);
	} else {
	[[fallthrough]];
case 3:;
		m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		m_tmp2 = r8_r(op_byte());
		m_tmp2 *= m_tmp1;
		r16_w(op_byte(), m_tmp2 & 0xffff);
		m_sr &= ~(SR_C | SR_N | SR_V | SR_Z);
		m_sr |= nz16(m_tmp2);
		ea_time(14, 14, 15);
	}
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::subx_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
		m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_tmp2 = op_byte() & 0x07;
		r16_w(m_tmp2, do_subx16(r16_r(m_tmp2), m_tmp1));
	} else {
		m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
		m_tmp2 = op_byte() & 0x07;
		r8_w(m_tmp2, do_subx8(r8_r(m_tmp2), m_tmp1));
	}
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::subx_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
		m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		m_tmp2 = op_byte() & 0x07;
		r16_w(m_tmp2, do_subx16(r16_r(m_tmp2), m_tmp1));
	} else {
	[[fallthrough]];
case 3:;
		m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
		m_tmp2 = op_byte() & 0x07;
		r8_w(m_tmp2, do_subx8(r8_r(m_tmp2), m_tmp1));
	}
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::divxu_full()
{
	if (BIT(m_ir[0], OP_WIDTH)) {
		m_tmp1 = r16_r(op_byte()) << 16;
		m_tmp1 |= r16_r(op_byte() + 1);
	m_tmp2 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		if (m_tmp2 == 0) {
			m_sr = (m_sr & ~(SR_N | SR_V | SR_C)) | SR_Z;
			internal(h8_maximum_mode() ? 13 : 10);
	internal(2);
	m_taken_irq_vector = 3;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	} else {
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	}
	internal(2);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
		} else if ((m_tmp1 >> 16) >= m_tmp2) {
			m_sr = (m_sr & ~(SR_N | SR_Z | SR_C)) | SR_V;
			internal(6);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 21;
		} else
			m_inst_substate = 22;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
		} else {
			m_tmp3 = m_tmp1 / m_tmp2;
			m_tmp4 = m_tmp1 % m_tmp2;
			r16_w(op_byte(), m_tmp4);
			r16_w(op_byte() + 1, m_tmp3);
			m_sr &= ~(SR_C | SR_N | SR_V | SR_Z);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp3);
			internal(24);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 23;
		} else
			m_inst_substate = 24;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
		}
	} else {
	m_tmp1 = r16_r(op_byte());
	m_tmp2 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 25;
		} else
			m_inst_substate = 26;
		return;
	}
		if (m_tmp2 == 0) {
			m_sr = (m_sr & ~(SR_N | SR_V | SR_C)) | SR_Z;
			internal(h8_maximum_mode() ? 13 : 10);
	internal(2);
	m_taken_irq_vector = 3;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 27;
		} else
			m_inst_substate = 28;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 29;
		} else
			m_inst_substate = 30;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 31;
		} else
			m_inst_substate = 32;
		return;
	}
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 33;
		} else
			m_inst_substate = 34;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 35;
		} else
			m_inst_substate = 36;
		return;
	}
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 37;
		} else
			m_inst_substate = 38;
		return;
	}
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 39;
		} else
			m_inst_substate = 40;
		return;
	}
	} else {
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 41;
		} else
			m_inst_substate = 42;
		return;
	}
	}
	internal(2);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 43;
		} else
			m_inst_substate = 44;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
		} else if ((m_tmp1 >> 8) >= m_tmp2) {
			m_sr = (m_sr & ~(SR_N | SR_Z | SR_C)) | SR_V;
			internal(6);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 45;
		} else
			m_inst_substate = 46;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
		} else {
			m_tmp3 = m_tmp1 / m_tmp2;
			m_tmp4 = m_tmp1 % m_tmp2;
			r16_w(op_byte(), (m_tmp4 << 8) | (m_tmp3 & 0xff));
			m_sr &= ~(SR_C | SR_N | SR_V | SR_Z);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp3);
			internal(18);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 47;
		} else
			m_inst_substate = 48;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
		}
	}
}

void h8500_device::divxu_partial()
{
switch(m_inst_substate) {
case 0:
	if (BIT(m_ir[0], OP_WIDTH)) {
		m_tmp1 = r16_r(op_byte()) << 16;
		m_tmp1 |= r16_r(op_byte() + 1);
	[[fallthrough]];
case 1:;
	m_tmp2 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
		if (m_tmp2 == 0) {
			m_sr = (m_sr & ~(SR_N | SR_V | SR_C)) | SR_Z;
			internal(h8_maximum_mode() ? 13 : 10);
	internal(2);
	m_taken_irq_vector = 3;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 3:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 5:;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 7:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 9:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 11:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	[[fallthrough]];
case 12:;
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
	[[fallthrough]];
case 13:;
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	[[fallthrough]];
case 14:;
	[[fallthrough]];
case 15:;
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	[[fallthrough]];
case 16:;
	} else {
	[[fallthrough]];
case 17:;
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	[[fallthrough]];
case 18:;
	}
	internal(2);
	m_npc = pc24();
	[[fallthrough]];
case 19:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 19;
		} else
			m_inst_substate = 20;
		return;
	}
	[[fallthrough]];
case 20:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
		} else if ((m_tmp1 >> 16) >= m_tmp2) {
			m_sr = (m_sr & ~(SR_N | SR_Z | SR_C)) | SR_V;
			internal(6);
	m_npc = pc24();
	[[fallthrough]];
case 21:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 21;
		} else
			m_inst_substate = 22;
		return;
	}
	[[fallthrough]];
case 22:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
		} else {
			m_tmp3 = m_tmp1 / m_tmp2;
			m_tmp4 = m_tmp1 % m_tmp2;
			r16_w(op_byte(), m_tmp4);
			r16_w(op_byte() + 1, m_tmp3);
			m_sr &= ~(SR_C | SR_N | SR_V | SR_Z);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz16(m_tmp3);
			internal(24);
	m_npc = pc24();
	[[fallthrough]];
case 23:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 23;
		} else
			m_inst_substate = 24;
		return;
	}
	[[fallthrough]];
case 24:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
		}
	} else {
	m_tmp1 = r16_r(op_byte());
	[[fallthrough]];
case 25:;
	m_tmp2 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 25;
		} else
			m_inst_substate = 26;
		return;
	}
	[[fallthrough]];
case 26:;
		if (m_tmp2 == 0) {
			m_sr = (m_sr & ~(SR_N | SR_V | SR_C)) | SR_Z;
			internal(h8_maximum_mode() ? 13 : 10);
	internal(2);
	m_taken_irq_vector = 3;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 27:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 27;
		} else
			m_inst_substate = 28;
		return;
	}
	[[fallthrough]];
case 28:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 29:;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 29;
		} else
			m_inst_substate = 30;
		return;
	}
	[[fallthrough]];
case 30:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 31:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 31;
		} else
			m_inst_substate = 32;
		return;
	}
	[[fallthrough]];
case 32:;
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 33:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 33;
		} else
			m_inst_substate = 34;
		return;
	}
	[[fallthrough]];
case 34:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 35:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 35;
		} else
			m_inst_substate = 36;
		return;
	}
	[[fallthrough]];
case 36:;
	r16_w(7, m_tmp4);
	}
	m_sr &= ~SR_T;
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
	[[fallthrough]];
case 37:;
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 37;
		} else
			m_inst_substate = 38;
		return;
	}
	[[fallthrough]];
case 38:;
	[[fallthrough]];
case 39:;
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 39;
		} else
			m_inst_substate = 40;
		return;
	}
	[[fallthrough]];
case 40:;
	} else {
	[[fallthrough]];
case 41:;
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 41;
		} else
			m_inst_substate = 42;
		return;
	}
	[[fallthrough]];
case 42:;
	}
	internal(2);
	m_npc = pc24();
	[[fallthrough]];
case 43:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 43;
		} else
			m_inst_substate = 44;
		return;
	}
	[[fallthrough]];
case 44:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
		} else if ((m_tmp1 >> 8) >= m_tmp2) {
			m_sr = (m_sr & ~(SR_N | SR_Z | SR_C)) | SR_V;
			internal(6);
	m_npc = pc24();
	[[fallthrough]];
case 45:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 45;
		} else
			m_inst_substate = 46;
		return;
	}
	[[fallthrough]];
case 46:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
		} else {
			m_tmp3 = m_tmp1 / m_tmp2;
			m_tmp4 = m_tmp1 % m_tmp2;
			r16_w(op_byte(), (m_tmp4 << 8) | (m_tmp3 & 0xff));
			m_sr &= ~(SR_C | SR_N | SR_V | SR_Z);
	m_sr = (m_sr & ~(SR_N | SR_Z | SR_V)) | nz8(m_tmp3);
			internal(18);
	m_npc = pc24();
	[[fallthrough]];
case 47:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 47;
		} else
			m_inst_substate = 48;
		return;
	}
	[[fallthrough]];
case 48:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
		}
	}
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bset_imm_full()
{
	m_tmp2 = op_byte() & 0xf;
	if (BIT(m_ir[0], OP_WIDTH)) {
		m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 |= 1 << ((m_tmp2) & 0xf);
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
		m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 |= 1 << ((m_tmp2) & 0xf);
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	}
	ea_time(2, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::bset_imm_partial()
{
switch(m_inst_substate) {
case 0:
	m_tmp2 = op_byte() & 0xf;
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
		m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 |= 1 << ((m_tmp2) & 0xf);
	[[fallthrough]];
case 3:;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
		m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 |= 1 << ((m_tmp2) & 0xf);
	[[fallthrough]];
case 7:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	}
	ea_time(2, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bclr_imm_full()
{
	m_tmp2 = op_byte() & 0xf;
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 &= ~(1 << ((m_tmp2) & 0xf));
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 &= ~(1 << ((m_tmp2) & 0xf));
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	}
	ea_time(2, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::bclr_imm_partial()
{
switch(m_inst_substate) {
case 0:
	m_tmp2 = op_byte() & 0xf;
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 &= ~(1 << ((m_tmp2) & 0xf));
	[[fallthrough]];
case 3:;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 &= ~(1 << ((m_tmp2) & 0xf));
	[[fallthrough]];
case 7:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	}
	ea_time(2, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::bnot_imm_full()
{
	m_tmp2 = op_byte() & 0xf;
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 ^= 1 << ((m_tmp2) & 0xf);
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 ^= 1 << ((m_tmp2) & 0xf);
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	}
	ea_time(2, 1, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::bnot_imm_partial()
{
switch(m_inst_substate) {
case 0:
	m_tmp2 = op_byte() & 0xf;
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 ^= 1 << ((m_tmp2) & 0xf);
	[[fallthrough]];
case 3:;
	write_ea_16(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	m_tmp1 ^= 1 << ((m_tmp2) & 0xf);
	[[fallthrough]];
case 7:;
	write_ea_8(m_tmp1);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	}
	ea_time(2, 1, 0);
	m_npc = pc24();
	[[fallthrough]];
case 9:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::btst_imm_full()
{
	m_tmp2 = op_byte() & 0xf;
	if (BIT(m_ir[0], OP_WIDTH)) {
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	} else {
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	}
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	ea_time(1, 0, 0);
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
}

void h8500_device::btst_imm_partial()
{
switch(m_inst_substate) {
case 0:
	m_tmp2 = op_byte() & 0xf;
	if (BIT(m_ir[0], OP_WIDTH)) {
	[[fallthrough]];
case 1:;
	m_tmp1 = read_ea_16();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	} else {
	[[fallthrough]];
case 3:;
	m_tmp1 = read_ea_8();
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	}
	if (m_tmp1 & (1 << ((m_tmp2) & 0xf)))
		m_sr &= ~SR_Z;
	else
		m_sr |= SR_Z;
	ea_time(1, 0, 0);
	m_npc = pc24();
	[[fallthrough]];
case 5:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::state_reset_full()
{
	m_cp = 0;
	m_dp = 0;
	m_ep = 0;
	m_tp = 0;
	m_br = 0;
	m_sr = SR_I2 | SR_I1 | SR_I0;
	if(h8_maximum_mode()) {
		m_cp = read16i(0);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
		m_pc = read16i(2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	} else {
		m_pc = read16i(0);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	}
	update_irq_filter();
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
}

void h8500_device::state_reset_partial()
{
switch(m_inst_substate) {
case 0:
	m_cp = 0;
	m_dp = 0;
	m_ep = 0;
	m_tp = 0;
	m_br = 0;
	m_sr = SR_I2 | SR_I1 | SR_I0;
	if(h8_maximum_mode()) {
	[[fallthrough]];
case 1:;
		m_cp = read16i(0);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	[[fallthrough]];
case 3:;
		m_pc = read16i(2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	} else {
	[[fallthrough]];
case 5:;
		m_pc = read16i(0);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	}
	update_irq_filter();
	m_npc = pc24();
	[[fallthrough]];
case 7:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::state_irq_full()
{
	internal(2);
	m_pc = m_npc & 0xffff;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	r16_w(7, m_tmp4);
	}
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	} else {
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	}
	internal(2);
	irq_setup();
	update_irq_filter();
	interrupt_taken();
	m_npc = pc24();
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
}

void h8500_device::state_irq_partial()
{
switch(m_inst_substate) {
case 0:
	internal(2);
	m_pc = m_npc & 0xffff;
	if (h8_maximum_mode()) {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 1:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 3:;
	write16(m_tmp4 | (m_tp << 16), m_cp);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 5:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	r16_w(7, m_tmp4);
	} else {
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 7:;
	write16(m_tmp4 | (m_tp << 16), m_pc);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 7;
		} else
			m_inst_substate = 8;
		return;
	}
	[[fallthrough]];
case 8:;
	r16_w(7, m_tmp4);
	m_tmp4 = (r16_r(7) - 2) & 0xffff;
	[[fallthrough]];
case 9:;
	write16(m_tmp4 | (m_tp << 16), m_sr);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 9;
		} else
			m_inst_substate = 10;
		return;
	}
	[[fallthrough]];
case 10:;
	r16_w(7, m_tmp4);
	}
	debugger_exception_hook(m_taken_irq_vector);
	if (h8_maximum_mode()) {
	[[fallthrough]];
case 11:;
		m_cp = read16i(m_taken_irq_vector * 4);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 11;
		} else
			m_inst_substate = 12;
		return;
	}
	[[fallthrough]];
case 12:;
	[[fallthrough]];
case 13:;
		m_pc = read16i((m_taken_irq_vector * 4) + 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 13;
		} else
			m_inst_substate = 14;
		return;
	}
	[[fallthrough]];
case 14:;
	} else {
	[[fallthrough]];
case 15:;
		m_pc = read16i(m_taken_irq_vector * 2);
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 15;
		} else
			m_inst_substate = 16;
		return;
	}
	[[fallthrough]];
case 16:;
	}
	internal(2);
	irq_setup();
	update_irq_filter();
	interrupt_taken();
	m_npc = pc24();
	[[fallthrough]];
case 17:;
	m_pir = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 17;
		} else
			m_inst_substate = 18;
		return;
	}
	[[fallthrough]];
case 18:;
	m_pc = (m_pc + 1) & 0xffff;
	prefetch_done_noirq();
	break;
}
	m_inst_substate = 0;
}

void h8500_device::ea_04_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ir[2] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 1;
	m_inst_state = 0x20000 | m_ir[2];
}

void h8500_device::ea_04_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 3:;
	m_ir[2] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 1;
	m_inst_state = 0x20000 | m_ir[2];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::ea_0c_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ir[2] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ir[3] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 2;
	m_inst_state = 0x20000 | m_ir[3];
}

void h8500_device::ea_0c_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 3:;
	m_ir[2] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_ir[3] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 2;
	m_inst_state = 0x20000 | m_ir[3];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::ea_05_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ir[2] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 1;
	m_inst_state = 0x20000 | m_ir[2];
}

void h8500_device::ea_05_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 3:;
	m_ir[2] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 1;
	m_inst_state = 0x20000 | m_ir[2];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::ea_0d_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ir[2] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 1;
	m_inst_state = 0x20000 | m_ir[2];
}

void h8500_device::ea_0d_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 3:;
	m_ir[2] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 1;
	m_inst_state = 0x20000 | m_ir[2];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::ea_15_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ir[2] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ir[3] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 2;
	m_inst_state = 0x20000 | m_ir[3];
}

void h8500_device::ea_15_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 3:;
	m_ir[2] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_ir[3] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 2;
	m_inst_state = 0x20000 | m_ir[3];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::ea_1d_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ir[2] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ir[3] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 2;
	m_inst_state = 0x20000 | m_ir[3];
}

void h8500_device::ea_1d_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 3:;
	m_ir[2] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_ir[3] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 2;
	m_inst_state = 0x20000 | m_ir[3];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::ea_a0_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 0;
	m_inst_state = 0x20000 | m_ir[1];
}

void h8500_device::ea_a0_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 0;
	m_inst_state = 0x20000 | m_ir[1];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::ea_b0_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 0;
	m_inst_state = 0x20000 | m_ir[1];
}

void h8500_device::ea_b0_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 0;
	m_inst_state = 0x20000 | m_ir[1];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::ea_c0_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 0;
	m_inst_state = 0x20000 | m_ir[1];
}

void h8500_device::ea_c0_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 0;
	m_inst_state = 0x20000 | m_ir[1];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::ea_d0_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 0;
	m_inst_state = 0x20000 | m_ir[1];
}

void h8500_device::ea_d0_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 0;
	m_inst_state = 0x20000 | m_ir[1];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::ea_e0_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ir[2] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 1;
	m_inst_state = 0x20000 | m_ir[2];
}

void h8500_device::ea_e0_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 3:;
	m_ir[2] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 1;
	m_inst_state = 0x20000 | m_ir[2];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::ea_f0_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ir[2] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ir[3] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 2;
	m_inst_state = 0x20000 | m_ir[3];
}

void h8500_device::ea_f0_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 3:;
	m_ir[2] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 3;
		} else
			m_inst_substate = 4;
		return;
	}
	[[fallthrough]];
case 4:;
	m_pc = (m_pc + 1) & 0xffff;
	[[fallthrough]];
case 5:;
	m_ir[3] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 5;
		} else
			m_inst_substate = 6;
		return;
	}
	[[fallthrough]];
case 6:;
	m_pc = (m_pc + 1) & 0xffff;
	m_ea_op_bytes = 2;
	m_inst_state = 0x20000 | m_ir[3];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::dispatch_01_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_inst_state = 0x30000 | m_ir[1];
}

void h8500_device::dispatch_01_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	m_inst_state = 0x30000 | m_ir[1];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::dispatch_06_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_inst_state = 0x40000 | m_ir[1];
}

void h8500_device::dispatch_06_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	m_inst_state = 0x40000 | m_ir[1];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::dispatch_07_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_inst_state = 0x50000 | m_ir[1];
}

void h8500_device::dispatch_07_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	m_inst_state = 0x50000 | m_ir[1];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::dispatch_08_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_inst_state = 0x60000 | m_ir[1];
}

void h8500_device::dispatch_08_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	m_inst_state = 0x60000 | m_ir[1];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::dispatch_11_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_inst_state = 0x70000 | m_ir[1];
}

void h8500_device::dispatch_11_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	m_inst_state = 0x70000 | m_ir[1];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::dispatch_00_full()
{
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	m_pc = (m_pc + 1) & 0xffff;
	m_inst_state = 0x80000 | m_ir[1];
}

void h8500_device::dispatch_00_partial()
{
switch(m_inst_substate) {
case 0:
	[[fallthrough]];
case 1:;
	m_ir[1] = read8i(pc24());
	if(m_icount <= m_bcount) {
		if(access_to_be_redone()) {
			m_icount++;
			m_inst_substate = 1;
		} else
			m_inst_substate = 2;
		return;
	}
	[[fallthrough]];
case 2:;
	m_pc = (m_pc + 1) & 0xffff;
	m_inst_state = 0x80000 | m_ir[1];
	break;
}
	m_inst_substate = 0;
}

void h8500_device::do_exec_full()
{
	switch(m_inst_state >> 16) {
	case 0x00: {
		switch(m_inst_state & 0xff) {
		case 0x00: { nop_full(); break; }
		case 0x01: { dispatch_01_full(); break; }
		case 0x02: { ldm_full(); break; }
		case 0x03: { pjsr_full(); break; }
		case 0x04: { ea_04_full(); break; }
		case 0x05: { ea_05_full(); break; }
		case 0x06: { dispatch_06_full(); break; }
		case 0x07: { dispatch_07_full(); break; }
		case 0x08: { dispatch_08_full(); break; }
		case 0x09: { trap_vs_full(); break; }
		case 0x0a: { rte_full(); break; }
		case 0x0c: { ea_0c_full(); break; }
		case 0x0d: { ea_0d_full(); break; }
		case 0x0e: { bsr_full(); break; }
		case 0x0f: { unlk_full(); break; }
		case 0x10: { jmp_full(); break; }
		case 0x11: { dispatch_11_full(); break; }
		case 0x12: { stm_full(); break; }
		case 0x13: { pjmp_full(); break; }
		case 0x14: { rtd_full(); break; }
		case 0x15: { ea_15_full(); break; }
		case 0x17: { link_full(); break; }
		case 0x18: { jsr_full(); break; }
		case 0x19: { rts_full(); break; }
		case 0x1a: { sleep_full(); break; }
		case 0x1c: { rtd_16_full(); break; }
		case 0x1d: { ea_1d_full(); break; }
		case 0x1e: { bsr_rel16_full(); break; }
		case 0x1f: { link_16_full(); break; }
		case 0x20: { bt_full(); break; }
		case 0x21: { bf_full(); break; }
		case 0x22: { bhi_full(); break; }
		case 0x23: { bls_full(); break; }
		case 0x24: { bcc_full(); break; }
		case 0x25: { bcs_full(); break; }
		case 0x26: { bne_full(); break; }
		case 0x27: { beq_full(); break; }
		case 0x28: { bvc_full(); break; }
		case 0x29: { bvs_full(); break; }
		case 0x2a: { bpl_full(); break; }
		case 0x2b: { bmi_full(); break; }
		case 0x2c: { bge_full(); break; }
		case 0x2d: { blt_full(); break; }
		case 0x2e: { bgt_full(); break; }
		case 0x2f: { ble_full(); break; }
		case 0x30: { bt_w_full(); break; }
		case 0x31: { bf_w_full(); break; }
		case 0x32: { bhi_w_full(); break; }
		case 0x33: { bls_w_full(); break; }
		case 0x34: { bcc_w_full(); break; }
		case 0x35: { bcs_w_full(); break; }
		case 0x36: { bne_w_full(); break; }
		case 0x37: { beq_w_full(); break; }
		case 0x38: { bvc_w_full(); break; }
		case 0x39: { bvs_w_full(); break; }
		case 0x3a: { bpl_w_full(); break; }
		case 0x3b: { bmi_w_full(); break; }
		case 0x3c: { bge_w_full(); break; }
		case 0x3d: { blt_w_full(); break; }
		case 0x3e: { bgt_w_full(); break; }
		case 0x3f: { ble_w_full(); break; }
		case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47: { cmp_b_full(); break; }
		case 0x48: case 0x49: case 0x4a: case 0x4b: case 0x4c: case 0x4d: case 0x4e: case 0x4f: { cmp_w_full(); break; }
		case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57: { mov_b_imm_full(); break; }
		case 0x58: case 0x59: case 0x5a: case 0x5b: case 0x5c: case 0x5d: case 0x5e: case 0x5f: { mov_w_imm_full(); break; }
		case 0x60: case 0x61: case 0x62: case 0x63: case 0x64: case 0x65: case 0x66: case 0x67: case 0x68: case 0x69: case 0x6a: case 0x6b: case 0x6c: case 0x6d: case 0x6e: case 0x6f: { mov_aa8_rn_full(); break; }
		case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77: case 0x78: case 0x79: case 0x7a: case 0x7b: case 0x7c: case 0x7d: case 0x7e: case 0x7f: { mov_rn_aa8_full(); break; }
		case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: case 0x85: case 0x86: case 0x87: case 0x88: case 0x89: case 0x8a: case 0x8b: case 0x8c: case 0x8d: case 0x8e: case 0x8f: { movf_load_full(); break; }
		case 0x90: case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97: case 0x98: case 0x99: case 0x9a: case 0x9b: case 0x9c: case 0x9d: case 0x9e: case 0x9f: { movf_store_full(); break; }
		case 0xa0: case 0xa1: case 0xa2: case 0xa3: case 0xa4: case 0xa5: case 0xa6: case 0xa7: case 0xa8: case 0xa9: case 0xaa: case 0xab: case 0xac: case 0xad: case 0xae: case 0xaf: { ea_a0_full(); break; }
		case 0xb0: case 0xb1: case 0xb2: case 0xb3: case 0xb4: case 0xb5: case 0xb6: case 0xb7: case 0xb8: case 0xb9: case 0xba: case 0xbb: case 0xbc: case 0xbd: case 0xbe: case 0xbf: { ea_b0_full(); break; }
		case 0xc0: case 0xc1: case 0xc2: case 0xc3: case 0xc4: case 0xc5: case 0xc6: case 0xc7: case 0xc8: case 0xc9: case 0xca: case 0xcb: case 0xcc: case 0xcd: case 0xce: case 0xcf: { ea_c0_full(); break; }
		case 0xd0: case 0xd1: case 0xd2: case 0xd3: case 0xd4: case 0xd5: case 0xd6: case 0xd7: case 0xd8: case 0xd9: case 0xda: case 0xdb: case 0xdc: case 0xdd: case 0xde: case 0xdf: { ea_d0_full(); break; }
		case 0xe0: case 0xe1: case 0xe2: case 0xe3: case 0xe4: case 0xe5: case 0xe6: case 0xe7: case 0xe8: case 0xe9: case 0xea: case 0xeb: case 0xec: case 0xed: case 0xee: case 0xef: { ea_e0_full(); break; }
		case 0xf0: case 0xf1: case 0xf2: case 0xf3: case 0xf4: case 0xf5: case 0xf6: case 0xf7: case 0xf8: case 0xf9: case 0xfa: case 0xfb: case 0xfc: case 0xfd: case 0xfe: case 0xff: { ea_f0_full(); break; }
		default: illegal(); break;
		}
		break;
	}
	case 0x01: {
		switch(m_inst_state & 0xffff) {
		case 0x0000: state_reset_full(); break;
		case 0x0001: state_irq_full(); break;
		}
		break;
	}
	case 0x02: {
		switch(m_inst_state & 0xff) {
		case 0x00: { dispatch_00_full(); break; }
		case 0x04: { cmp_ea_8_full(); break; }
		case 0x05: { cmp_ea_16_full(); break; }
		case 0x06: { mov_b_imm_ea_full(); break; }
		case 0x07: { mov_w_imm_ea_full(); break; }
		case 0x08: case 0x09: case 0x0a: case 0x0b: case 0x0c: case 0x0d: case 0x0e: case 0x0f: { add_q_full(); break; }
		case 0x10: { swap_full(); break; }
		case 0x11: { exts_full(); break; }
		case 0x12: { extu_full(); break; }
		case 0x13: { clr_full(); break; }
		case 0x14: { neg_full(); break; }
		case 0x15: { not_full(); break; }
		case 0x16: { tst_full(); break; }
		case 0x17: { tas_full(); break; }
		case 0x18: { shal_full(); break; }
		case 0x19: { shar_full(); break; }
		case 0x1a: { shll_full(); break; }
		case 0x1b: { shlr_full(); break; }
		case 0x1c: { rotl_full(); break; }
		case 0x1d: { rotr_full(); break; }
		case 0x1e: { rotxl_full(); break; }
		case 0x1f: { rotxr_full(); break; }
		case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x25: case 0x26: case 0x27: { add_full(); break; }
		case 0x28: case 0x29: case 0x2a: case 0x2b: case 0x2c: case 0x2d: case 0x2e: case 0x2f: { adds_full(); break; }
		case 0x30: case 0x31: case 0x32: case 0x33: case 0x34: case 0x35: case 0x36: case 0x37: { sub_full(); break; }
		case 0x38: case 0x39: case 0x3a: case 0x3b: case 0x3c: case 0x3d: case 0x3e: case 0x3f: { subs_full(); break; }
		case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47: { or_full(); break; }
		case 0x48: case 0x49: case 0x4a: case 0x4b: case 0x4c: case 0x4d: case 0x4e: case 0x4f: {
			if (!(m_ir[0] == 0x04 || m_ir[0] == 0x0c)) {
				bset_full();
			}
			else if ((m_ir[0] == 0x04 || m_ir[0] == 0x0c)) {
				orc_full();
			}
			break;
		}
		case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57: { and_full(); break; }
		case 0x58: case 0x59: case 0x5a: case 0x5b: case 0x5c: case 0x5d: case 0x5e: case 0x5f: {
			if (!(m_ir[0] == 0x04 || m_ir[0] == 0x0c)) {
				bclr_full();
			}
			else if ((m_ir[0] == 0x04 || m_ir[0] == 0x0c)) {
				andc_full();
			}
			break;
		}
		case 0x60: case 0x61: case 0x62: case 0x63: case 0x64: case 0x65: case 0x66: case 0x67: { xor_full(); break; }
		case 0x68: case 0x69: case 0x6a: case 0x6b: case 0x6c: case 0x6d: case 0x6e: case 0x6f: {
			if (!(m_ir[0] == 0x04 || m_ir[0] == 0x0c)) {
				bnot_full();
			}
			else if ((m_ir[0] == 0x04 || m_ir[0] == 0x0c)) {
				xorc_full();
			}
			break;
		}
		case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77: { cmp_ea_rd_full(); break; }
		case 0x78: case 0x79: case 0x7a: case 0x7b: case 0x7c: case 0x7d: case 0x7e: case 0x7f: { btst_rn_full(); break; }
		case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: case 0x85: case 0x86: case 0x87: { movg_r_full(); break; }
		case 0x88: case 0x89: case 0x8a: case 0x8b: case 0x8c: case 0x8d: case 0x8e: case 0x8f: { ldc_full(); break; }
		case 0x90: case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97: {
			if (!((m_ir[0] & 0xf8) == 0xa8)) {
				movg_w_full();
			}
			else if (((m_ir[0] & 0xf8) == 0xa8)) {
				xch_full();
			}
			break;
		}
		case 0x98: case 0x99: case 0x9a: case 0x9b: case 0x9c: case 0x9d: case 0x9e: case 0x9f: { stc_full(); break; }
		case 0xa0: case 0xa1: case 0xa2: case 0xa3: case 0xa4: case 0xa5: case 0xa6: case 0xa7: { addx_full(); break; }
		case 0xa8: case 0xa9: case 0xaa: case 0xab: case 0xac: case 0xad: case 0xae: case 0xaf: { mulxu_full(); break; }
		case 0xb0: case 0xb1: case 0xb2: case 0xb3: case 0xb4: case 0xb5: case 0xb6: case 0xb7: { subx_full(); break; }
		case 0xb8: case 0xb9: case 0xba: case 0xbb: case 0xbc: case 0xbd: case 0xbe: case 0xbf: { divxu_full(); break; }
		case 0xc0: case 0xc1: case 0xc2: case 0xc3: case 0xc4: case 0xc5: case 0xc6: case 0xc7: case 0xc8: case 0xc9: case 0xca: case 0xcb: case 0xcc: case 0xcd: case 0xce: case 0xcf: { bset_imm_full(); break; }
		case 0xd0: case 0xd1: case 0xd2: case 0xd3: case 0xd4: case 0xd5: case 0xd6: case 0xd7: case 0xd8: case 0xd9: case 0xda: case 0xdb: case 0xdc: case 0xdd: case 0xde: case 0xdf: { bclr_imm_full(); break; }
		case 0xe0: case 0xe1: case 0xe2: case 0xe3: case 0xe4: case 0xe5: case 0xe6: case 0xe7: case 0xe8: case 0xe9: case 0xea: case 0xeb: case 0xec: case 0xed: case 0xee: case 0xef: { bnot_imm_full(); break; }
		case 0xf0: case 0xf1: case 0xf2: case 0xf3: case 0xf4: case 0xf5: case 0xf6: case 0xf7: case 0xf8: case 0xf9: case 0xfa: case 0xfb: case 0xfc: case 0xfd: case 0xfe: case 0xff: { btst_imm_full(); break; }
		default: illegal(); break;
		}
		break;
	}
	case 0x03: {
		switch(m_inst_state & 0xf8) {
		case 0xb8: { scb_f_full(); break; }
		default: illegal(); break;
		}
		break;
	}
	case 0x04: {
		switch(m_inst_state & 0xf8) {
		case 0xb8: { scb_ne_full(); break; }
		default: illegal(); break;
		}
		break;
	}
	case 0x05: {
		switch(m_inst_state & 0xf8) {
		case 0xb8: { scb_eq_full(); break; }
		default: illegal(); break;
		}
		break;
	}
	case 0x06: {
		switch(m_inst_state & 0xf0) {
		case 0x10: { trapa_full(); break; }
		default: illegal(); break;
		}
		break;
	}
	case 0x07: {
		switch(m_inst_state & 0xff) {
		case 0x14: { prtd_full(); break; }
		case 0x19: { prts_full(); break; }
		case 0x1c: { prtd_16_full(); break; }
		case 0xc0: case 0xc1: case 0xc2: case 0xc3: case 0xc4: case 0xc5: case 0xc6: case 0xc7: { pjmp_rn_full(); break; }
		case 0xc8: case 0xc9: case 0xca: case 0xcb: case 0xcc: case 0xcd: case 0xce: case 0xcf: { pjsr_rn_full(); break; }
		case 0xd0: case 0xd1: case 0xd2: case 0xd3: case 0xd4: case 0xd5: case 0xd6: case 0xd7: { jmp_rn_full(); break; }
		case 0xd8: case 0xd9: case 0xda: case 0xdb: case 0xdc: case 0xdd: case 0xde: case 0xdf: { jsr_rn_full(); break; }
		case 0xe0: case 0xe1: case 0xe2: case 0xe3: case 0xe4: case 0xe5: case 0xe6: case 0xe7: { jmp_d8r_full(); break; }
		case 0xe8: case 0xe9: case 0xea: case 0xeb: case 0xec: case 0xed: case 0xee: case 0xef: { jsr_d8r_full(); break; }
		case 0xf0: case 0xf1: case 0xf2: case 0xf3: case 0xf4: case 0xf5: case 0xf6: case 0xf7: { jmp_d16r_full(); break; }
		case 0xf8: case 0xf9: case 0xfa: case 0xfb: case 0xfc: case 0xfd: case 0xfe: case 0xff: { jsr_d16r_full(); break; }
		default: illegal(); break;
		}
		break;
	}
	case 0x08: {
		switch(m_inst_state & 0xf8) {
		case 0xa0: { dadd_full(); break; }
		default: illegal(); break;
		}
		break;
	}
	default: illegal(); break;
	}
}

void h8500_device::do_exec_partial()
{
	switch(m_inst_state >> 16) {
	case 0x00: {
		switch(m_inst_state & 0xff) {
		case 0x00: { nop_partial(); break; }
		case 0x01: { dispatch_01_partial(); break; }
		case 0x02: { ldm_partial(); break; }
		case 0x03: { pjsr_partial(); break; }
		case 0x04: { ea_04_partial(); break; }
		case 0x05: { ea_05_partial(); break; }
		case 0x06: { dispatch_06_partial(); break; }
		case 0x07: { dispatch_07_partial(); break; }
		case 0x08: { dispatch_08_partial(); break; }
		case 0x09: { trap_vs_partial(); break; }
		case 0x0a: { rte_partial(); break; }
		case 0x0c: { ea_0c_partial(); break; }
		case 0x0d: { ea_0d_partial(); break; }
		case 0x0e: { bsr_partial(); break; }
		case 0x0f: { unlk_partial(); break; }
		case 0x10: { jmp_partial(); break; }
		case 0x11: { dispatch_11_partial(); break; }
		case 0x12: { stm_partial(); break; }
		case 0x13: { pjmp_partial(); break; }
		case 0x14: { rtd_partial(); break; }
		case 0x15: { ea_15_partial(); break; }
		case 0x17: { link_partial(); break; }
		case 0x18: { jsr_partial(); break; }
		case 0x19: { rts_partial(); break; }
		case 0x1a: { sleep_partial(); break; }
		case 0x1c: { rtd_16_partial(); break; }
		case 0x1d: { ea_1d_partial(); break; }
		case 0x1e: { bsr_rel16_partial(); break; }
		case 0x1f: { link_16_partial(); break; }
		case 0x20: { bt_partial(); break; }
		case 0x21: { bf_partial(); break; }
		case 0x22: { bhi_partial(); break; }
		case 0x23: { bls_partial(); break; }
		case 0x24: { bcc_partial(); break; }
		case 0x25: { bcs_partial(); break; }
		case 0x26: { bne_partial(); break; }
		case 0x27: { beq_partial(); break; }
		case 0x28: { bvc_partial(); break; }
		case 0x29: { bvs_partial(); break; }
		case 0x2a: { bpl_partial(); break; }
		case 0x2b: { bmi_partial(); break; }
		case 0x2c: { bge_partial(); break; }
		case 0x2d: { blt_partial(); break; }
		case 0x2e: { bgt_partial(); break; }
		case 0x2f: { ble_partial(); break; }
		case 0x30: { bt_w_partial(); break; }
		case 0x31: { bf_w_partial(); break; }
		case 0x32: { bhi_w_partial(); break; }
		case 0x33: { bls_w_partial(); break; }
		case 0x34: { bcc_w_partial(); break; }
		case 0x35: { bcs_w_partial(); break; }
		case 0x36: { bne_w_partial(); break; }
		case 0x37: { beq_w_partial(); break; }
		case 0x38: { bvc_w_partial(); break; }
		case 0x39: { bvs_w_partial(); break; }
		case 0x3a: { bpl_w_partial(); break; }
		case 0x3b: { bmi_w_partial(); break; }
		case 0x3c: { bge_w_partial(); break; }
		case 0x3d: { blt_w_partial(); break; }
		case 0x3e: { bgt_w_partial(); break; }
		case 0x3f: { ble_w_partial(); break; }
		case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47: { cmp_b_partial(); break; }
		case 0x48: case 0x49: case 0x4a: case 0x4b: case 0x4c: case 0x4d: case 0x4e: case 0x4f: { cmp_w_partial(); break; }
		case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57: { mov_b_imm_partial(); break; }
		case 0x58: case 0x59: case 0x5a: case 0x5b: case 0x5c: case 0x5d: case 0x5e: case 0x5f: { mov_w_imm_partial(); break; }
		case 0x60: case 0x61: case 0x62: case 0x63: case 0x64: case 0x65: case 0x66: case 0x67: case 0x68: case 0x69: case 0x6a: case 0x6b: case 0x6c: case 0x6d: case 0x6e: case 0x6f: { mov_aa8_rn_partial(); break; }
		case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77: case 0x78: case 0x79: case 0x7a: case 0x7b: case 0x7c: case 0x7d: case 0x7e: case 0x7f: { mov_rn_aa8_partial(); break; }
		case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: case 0x85: case 0x86: case 0x87: case 0x88: case 0x89: case 0x8a: case 0x8b: case 0x8c: case 0x8d: case 0x8e: case 0x8f: { movf_load_partial(); break; }
		case 0x90: case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97: case 0x98: case 0x99: case 0x9a: case 0x9b: case 0x9c: case 0x9d: case 0x9e: case 0x9f: { movf_store_partial(); break; }
		case 0xa0: case 0xa1: case 0xa2: case 0xa3: case 0xa4: case 0xa5: case 0xa6: case 0xa7: case 0xa8: case 0xa9: case 0xaa: case 0xab: case 0xac: case 0xad: case 0xae: case 0xaf: { ea_a0_partial(); break; }
		case 0xb0: case 0xb1: case 0xb2: case 0xb3: case 0xb4: case 0xb5: case 0xb6: case 0xb7: case 0xb8: case 0xb9: case 0xba: case 0xbb: case 0xbc: case 0xbd: case 0xbe: case 0xbf: { ea_b0_partial(); break; }
		case 0xc0: case 0xc1: case 0xc2: case 0xc3: case 0xc4: case 0xc5: case 0xc6: case 0xc7: case 0xc8: case 0xc9: case 0xca: case 0xcb: case 0xcc: case 0xcd: case 0xce: case 0xcf: { ea_c0_partial(); break; }
		case 0xd0: case 0xd1: case 0xd2: case 0xd3: case 0xd4: case 0xd5: case 0xd6: case 0xd7: case 0xd8: case 0xd9: case 0xda: case 0xdb: case 0xdc: case 0xdd: case 0xde: case 0xdf: { ea_d0_partial(); break; }
		case 0xe0: case 0xe1: case 0xe2: case 0xe3: case 0xe4: case 0xe5: case 0xe6: case 0xe7: case 0xe8: case 0xe9: case 0xea: case 0xeb: case 0xec: case 0xed: case 0xee: case 0xef: { ea_e0_partial(); break; }
		case 0xf0: case 0xf1: case 0xf2: case 0xf3: case 0xf4: case 0xf5: case 0xf6: case 0xf7: case 0xf8: case 0xf9: case 0xfa: case 0xfb: case 0xfc: case 0xfd: case 0xfe: case 0xff: { ea_f0_partial(); break; }
		default: illegal(); break;
		}
		break;
	}
	case 0x01: {
		switch(m_inst_state & 0xffff) {
		case 0x0000: state_reset_partial(); break;
		case 0x0001: state_irq_partial(); break;
		}
		break;
	}
	case 0x02: {
		switch(m_inst_state & 0xff) {
		case 0x00: { dispatch_00_partial(); break; }
		case 0x04: { cmp_ea_8_partial(); break; }
		case 0x05: { cmp_ea_16_partial(); break; }
		case 0x06: { mov_b_imm_ea_partial(); break; }
		case 0x07: { mov_w_imm_ea_partial(); break; }
		case 0x08: case 0x09: case 0x0a: case 0x0b: case 0x0c: case 0x0d: case 0x0e: case 0x0f: { add_q_partial(); break; }
		case 0x10: { swap_partial(); break; }
		case 0x11: { exts_partial(); break; }
		case 0x12: { extu_partial(); break; }
		case 0x13: { clr_partial(); break; }
		case 0x14: { neg_partial(); break; }
		case 0x15: { not_partial(); break; }
		case 0x16: { tst_partial(); break; }
		case 0x17: { tas_partial(); break; }
		case 0x18: { shal_partial(); break; }
		case 0x19: { shar_partial(); break; }
		case 0x1a: { shll_partial(); break; }
		case 0x1b: { shlr_partial(); break; }
		case 0x1c: { rotl_partial(); break; }
		case 0x1d: { rotr_partial(); break; }
		case 0x1e: { rotxl_partial(); break; }
		case 0x1f: { rotxr_partial(); break; }
		case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x25: case 0x26: case 0x27: { add_partial(); break; }
		case 0x28: case 0x29: case 0x2a: case 0x2b: case 0x2c: case 0x2d: case 0x2e: case 0x2f: { adds_partial(); break; }
		case 0x30: case 0x31: case 0x32: case 0x33: case 0x34: case 0x35: case 0x36: case 0x37: { sub_partial(); break; }
		case 0x38: case 0x39: case 0x3a: case 0x3b: case 0x3c: case 0x3d: case 0x3e: case 0x3f: { subs_partial(); break; }
		case 0x40: case 0x41: case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47: { or_partial(); break; }
		case 0x48: case 0x49: case 0x4a: case 0x4b: case 0x4c: case 0x4d: case 0x4e: case 0x4f: {
			if (!(m_ir[0] == 0x04 || m_ir[0] == 0x0c)) {
				bset_partial();
			}
			else if ((m_ir[0] == 0x04 || m_ir[0] == 0x0c)) {
				orc_partial();
			}
			break;
		}
		case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57: { and_partial(); break; }
		case 0x58: case 0x59: case 0x5a: case 0x5b: case 0x5c: case 0x5d: case 0x5e: case 0x5f: {
			if (!(m_ir[0] == 0x04 || m_ir[0] == 0x0c)) {
				bclr_partial();
			}
			else if ((m_ir[0] == 0x04 || m_ir[0] == 0x0c)) {
				andc_partial();
			}
			break;
		}
		case 0x60: case 0x61: case 0x62: case 0x63: case 0x64: case 0x65: case 0x66: case 0x67: { xor_partial(); break; }
		case 0x68: case 0x69: case 0x6a: case 0x6b: case 0x6c: case 0x6d: case 0x6e: case 0x6f: {
			if (!(m_ir[0] == 0x04 || m_ir[0] == 0x0c)) {
				bnot_partial();
			}
			else if ((m_ir[0] == 0x04 || m_ir[0] == 0x0c)) {
				xorc_partial();
			}
			break;
		}
		case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77: { cmp_ea_rd_partial(); break; }
		case 0x78: case 0x79: case 0x7a: case 0x7b: case 0x7c: case 0x7d: case 0x7e: case 0x7f: { btst_rn_partial(); break; }
		case 0x80: case 0x81: case 0x82: case 0x83: case 0x84: case 0x85: case 0x86: case 0x87: { movg_r_partial(); break; }
		case 0x88: case 0x89: case 0x8a: case 0x8b: case 0x8c: case 0x8d: case 0x8e: case 0x8f: { ldc_partial(); break; }
		case 0x90: case 0x91: case 0x92: case 0x93: case 0x94: case 0x95: case 0x96: case 0x97: {
			if (!((m_ir[0] & 0xf8) == 0xa8)) {
				movg_w_partial();
			}
			else if (((m_ir[0] & 0xf8) == 0xa8)) {
				xch_partial();
			}
			break;
		}
		case 0x98: case 0x99: case 0x9a: case 0x9b: case 0x9c: case 0x9d: case 0x9e: case 0x9f: { stc_partial(); break; }
		case 0xa0: case 0xa1: case 0xa2: case 0xa3: case 0xa4: case 0xa5: case 0xa6: case 0xa7: { addx_partial(); break; }
		case 0xa8: case 0xa9: case 0xaa: case 0xab: case 0xac: case 0xad: case 0xae: case 0xaf: { mulxu_partial(); break; }
		case 0xb0: case 0xb1: case 0xb2: case 0xb3: case 0xb4: case 0xb5: case 0xb6: case 0xb7: { subx_partial(); break; }
		case 0xb8: case 0xb9: case 0xba: case 0xbb: case 0xbc: case 0xbd: case 0xbe: case 0xbf: { divxu_partial(); break; }
		case 0xc0: case 0xc1: case 0xc2: case 0xc3: case 0xc4: case 0xc5: case 0xc6: case 0xc7: case 0xc8: case 0xc9: case 0xca: case 0xcb: case 0xcc: case 0xcd: case 0xce: case 0xcf: { bset_imm_partial(); break; }
		case 0xd0: case 0xd1: case 0xd2: case 0xd3: case 0xd4: case 0xd5: case 0xd6: case 0xd7: case 0xd8: case 0xd9: case 0xda: case 0xdb: case 0xdc: case 0xdd: case 0xde: case 0xdf: { bclr_imm_partial(); break; }
		case 0xe0: case 0xe1: case 0xe2: case 0xe3: case 0xe4: case 0xe5: case 0xe6: case 0xe7: case 0xe8: case 0xe9: case 0xea: case 0xeb: case 0xec: case 0xed: case 0xee: case 0xef: { bnot_imm_partial(); break; }
		case 0xf0: case 0xf1: case 0xf2: case 0xf3: case 0xf4: case 0xf5: case 0xf6: case 0xf7: case 0xf8: case 0xf9: case 0xfa: case 0xfb: case 0xfc: case 0xfd: case 0xfe: case 0xff: { btst_imm_partial(); break; }
		default: illegal(); break;
		}
		break;
	}
	case 0x03: {
		switch(m_inst_state & 0xf8) {
		case 0xb8: { scb_f_partial(); break; }
		default: illegal(); break;
		}
		break;
	}
	case 0x04: {
		switch(m_inst_state & 0xf8) {
		case 0xb8: { scb_ne_partial(); break; }
		default: illegal(); break;
		}
		break;
	}
	case 0x05: {
		switch(m_inst_state & 0xf8) {
		case 0xb8: { scb_eq_partial(); break; }
		default: illegal(); break;
		}
		break;
	}
	case 0x06: {
		switch(m_inst_state & 0xf0) {
		case 0x10: { trapa_partial(); break; }
		default: illegal(); break;
		}
		break;
	}
	case 0x07: {
		switch(m_inst_state & 0xff) {
		case 0x14: { prtd_partial(); break; }
		case 0x19: { prts_partial(); break; }
		case 0x1c: { prtd_16_partial(); break; }
		case 0xc0: case 0xc1: case 0xc2: case 0xc3: case 0xc4: case 0xc5: case 0xc6: case 0xc7: { pjmp_rn_partial(); break; }
		case 0xc8: case 0xc9: case 0xca: case 0xcb: case 0xcc: case 0xcd: case 0xce: case 0xcf: { pjsr_rn_partial(); break; }
		case 0xd0: case 0xd1: case 0xd2: case 0xd3: case 0xd4: case 0xd5: case 0xd6: case 0xd7: { jmp_rn_partial(); break; }
		case 0xd8: case 0xd9: case 0xda: case 0xdb: case 0xdc: case 0xdd: case 0xde: case 0xdf: { jsr_rn_partial(); break; }
		case 0xe0: case 0xe1: case 0xe2: case 0xe3: case 0xe4: case 0xe5: case 0xe6: case 0xe7: { jmp_d8r_partial(); break; }
		case 0xe8: case 0xe9: case 0xea: case 0xeb: case 0xec: case 0xed: case 0xee: case 0xef: { jsr_d8r_partial(); break; }
		case 0xf0: case 0xf1: case 0xf2: case 0xf3: case 0xf4: case 0xf5: case 0xf6: case 0xf7: { jmp_d16r_partial(); break; }
		case 0xf8: case 0xf9: case 0xfa: case 0xfb: case 0xfc: case 0xfd: case 0xfe: case 0xff: { jsr_d16r_partial(); break; }
		default: illegal(); break;
		}
		break;
	}
	case 0x08: {
		switch(m_inst_state & 0xf8) {
		case 0xa0: { dadd_partial(); break; }
		default: illegal(); break;
		}
		break;
	}
	default: illegal(); break;
	}
}

