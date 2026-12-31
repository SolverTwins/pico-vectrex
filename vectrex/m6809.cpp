// license:BSD-3-Clause
// copyright-holders:Nathan Woods
/*
 * Motorola 6809 and Hitachi HD6309, after MAME's src/devices/cpu/m6809; see
 * m6809.h. The functions below are MAME's (m6809inl.h, m6809.cpp,
 * hd6309.cpp) with the device framework taken out.
 */
#include "m6809.h"

#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wunused-label"
#endif

//**************************************************************************
//  m6809_base: life cycle
//**************************************************************************

void m6809_base::start()
{
    m_cc = 0;
    m_pc.w = 0;
    m_ppc.w = 0;
    m_s.w = 0;
    m_u.w = 0;
    m_q.q = 0;
    m_x.w = 0;
    m_y.w = 0;
    m_dp = 0;
    m_temp.w = 0;
    m_opcode = 0;
    m_reg8 = nullptr;
    m_reg16 = nullptr;
    m_reg = 0;
    m_nmi_line = false;
    m_nmi_asserted = false;
    m_firq_line = false;
    m_irq_line = false;
    m_lds_encountered = false;
    m_state = 0;
    m_cond = false;
    m_free_run = false;
    m_addressing_mode = 0;
    m_ea.w = 0;
    m_icount = 0;
}

void m6809_base::reset()
{
    m_nmi_asserted = false;
    m_lds_encountered = false;
    m_free_run = false;

    m_dp = 0x00; // reset direct page register

    m_cc |= CC_I; // IRQ disabled
    m_cc |= CC_F; // FIRQ disabled

    set_ea(VECTOR_RESET_FFFE);

    // reset sub-instruction state
    reset_state();
}

void m6809_base::set_input(int inputnum, int state)
{
    switch (inputnum)
    {
    case INPUT_LINE_NMI:
        // NMI is edge triggered
        m_nmi_asserted = m_nmi_asserted || ((state != CLEAR_LINE) && !m_nmi_line && m_lds_encountered);
        m_nmi_line = (state != CLEAR_LINE);
        break;

    case M6809_FIRQ_LINE:
        // FIRQ is line triggered
        m_firq_line = (state != CLEAR_LINE);
        break;

    case M6809_IRQ_LINE:
        // IRQ is line triggered
        m_irq_line = (state != CLEAR_LINE);
        break;
    }
}

//**************************************************************************
//  m6809_base: helpers (m6809inl.h)
//**************************************************************************

template <class T>
M6809_FORCE_INLINE T m6809_base::rotate_right(T value)
{
    bool new_carry = (value & 1) ? true : false;
    value = value >> 1;

    T high_bit = ((T)1) << (sizeof(T) * 8 - 1);
    if (m_cc & CC_C)
        value |= high_bit;
    else
        value &= ~high_bit;

    if (new_carry)
        m_cc |= CC_C;
    else
        m_cc &= ~CC_C;
    return value;
}

template <class T>
M6809_FORCE_INLINE uint32_t m6809_base::rotate_left(T value)
{
    T high_bit = ((T)1) << (sizeof(T) * 8 - 1);
    bool new_carry = (value & high_bit) ? true : false;

    uint32_t new_value = value;
    new_value <<= 1;

    if (m_cc & CC_C)
        new_value |= 1;
    else
        new_value &= ~1;

    if (new_carry)
        m_cc |= CC_C;
    else
        m_cc &= ~CC_C;
    return new_value;
}

M6809_FORCE_INLINE uint8_t m6809_base::read_operand()
{
    switch (m_addressing_mode)
    {
    case ADDRESSING_MODE_EA:
        return read_memory(m_ea.w);
    case ADDRESSING_MODE_IMMEDIATE:
        return read_opcode_arg();
    case ADDRESSING_MODE_REGISTER_A:
        return m_q.r.a;
    case ADDRESSING_MODE_REGISTER_B:
        return m_q.r.b;
    default:
        fatalerror("Unexpected");
        return 0x00;
    }
}

M6809_FORCE_INLINE uint8_t m6809_base::read_operand(int ordinal)
{
    switch (m_addressing_mode)
    {
    case ADDRESSING_MODE_EA:
        return read_memory(m_ea.w + ordinal);
    case ADDRESSING_MODE_IMMEDIATE:
        return read_opcode_arg();
    default:
        fatalerror("Unexpected");
        return 0x00;
    }
}

M6809_FORCE_INLINE void m6809_base::write_operand(uint8_t data)
{
    switch (m_addressing_mode)
    {
    case ADDRESSING_MODE_IMMEDIATE: /* do nothing */
        break;
    case ADDRESSING_MODE_EA:
        write_memory(m_ea.w, data);
        break;
    case ADDRESSING_MODE_REGISTER_A:
        m_q.r.a = data;
        break;
    case ADDRESSING_MODE_REGISTER_B:
        m_q.r.b = data;
        break;
    default:
        fatalerror("Unexpected");
        break;
    }
}

M6809_FORCE_INLINE void m6809_base::write_operand(int ordinal, uint8_t data)
{
    switch (m_addressing_mode)
    {
    case ADDRESSING_MODE_IMMEDIATE: /* do nothing */
        break;
    case ADDRESSING_MODE_EA:
        write_memory(m_ea.w + ordinal, data);
        break;
    default:
        fatalerror("Unexpected");
        break;
    }
}

M6809_FORCE_INLINE void m6809_base::daa()
{
    uint16_t t, cf = 0;
    uint8_t msn = m_q.r.a & 0xF0;
    uint8_t lsn = m_q.r.a & 0x0F;

    // compute the carry
    if (lsn > 0x09 || m_cc & CC_H)
        cf |= 0x06;
    if (msn > 0x80 && lsn > 0x09)
        cf |= 0x60;
    if (msn > 0x90 || m_cc & CC_C)
        cf |= 0x60;

    // calculate the result
    t = m_q.r.a + cf;

    m_cc &= ~CC_V;
    if (t & 0x0100) // keep carry from previous operation
        m_cc |= CC_C;

    // and put it back into A
    m_q.r.a = set_flags(CC_NZ, (uint8_t)t);
}

M6809_FORCE_INLINE void m6809_base::mul()
{
    // perform multiply
    uint16_t result = ((uint16_t)m_q.r.a) * ((uint16_t)m_q.r.b);

    // set result and Z flag
    m_q.r.d = set_flags(CC_Z, result);

    // set C flag
    if (m_q.r.d & 0x0080)
        m_cc |= CC_C;
    else
        m_cc &= ~CC_C;
}

M6809_FORCE_INLINE uint16_t &m6809_base::ireg()
{
    switch (m_opcode & 0x60)
    {
    case 0x00:
        return m_x.w;
    case 0x20:
        return m_y.w;
    case 0x40:
        return m_u.w;
    case 0x60:
        return m_s.w;
    default:
        fatalerror("Unexpected");
        return m_x.w;
    }
}

template <class T>
inline T m6809_base::set_flags(uint8_t mask, T a, T b, uint32_t r)
{
    T hi_bit = (T)(1 << (sizeof(T) * 8 - 1));

    m_cc &= ~mask;
    if (mask & CC_H)
        m_cc |= ((a ^ b ^ r) & 0x10) ? CC_H : 0;
    if (mask & CC_N)
        m_cc |= (r & hi_bit) ? CC_N : 0;
    if (mask & CC_Z)
        m_cc |= (((T)r) == 0) ? CC_Z : 0;
    if (mask & CC_V)
        m_cc |= ((a ^ b ^ r ^ (r >> 1)) & hi_bit) ? CC_V : 0;
    if (mask & CC_C)
        m_cc |= (r & (hi_bit << 1)) ? CC_C : 0;
    return (T)r;
}

template <class T>
inline T m6809_base::set_flags(uint8_t mask, T r)
{
    return set_flags(mask, (T)0, r, r);
}

M6809_FORCE_INLINE uint16_t m6809_base::get_pending_interrupt()
{
    if (m_nmi_asserted)
        return VECTOR_NMI;
    else if (!(m_cc & CC_F) && m_firq_line)
        return VECTOR_FIRQ;
    else if (!(m_cc & CC_I) && m_irq_line)
        return VECTOR_IRQ;
    else
        return 0;
}

uint16_t m6809_base::read_tfr_exg_816_register(uint8_t reg)
{
    uint16_t result;

    switch (reg & 0x0F)
    {
    case 0:
        result = m_q.r.d;
        break; // D
    case 1:
        result = m_x.w;
        break; // X
    case 2:
        result = m_y.w;
        break; // Y
    case 3:
        result = m_u.w;
        break; // U
    case 4:
        result = m_s.w;
        break; // S
    case 5:
        result = m_pc.w;
        break; // PC
    case 8:
        result = ((uint16_t)0xff00) | m_q.r.a;
        break; // A
    case 9:
        result = ((uint16_t)0xff00) | m_q.r.b;
        break; // B
    case 10:
        result = ((uint16_t)m_cc) << 8 | m_cc;
        break; // CC
    case 11:
        result = ((uint16_t)m_dp) << 8 | m_dp;
        break; // DP
    default:
        result = 0xffff;
        break;
    }
    return result;
}

uint16_t m6809_base::read_exg_168_register(uint8_t reg)
{
    uint16_t result;

    switch (reg & 0x0F)
    {
    case 0:
        result = m_q.r.d;
        break; // D
    case 1:
        result = m_x.w;
        break; // X
    case 2:
        result = m_y.w;
        break; // Y
    case 3:
        result = m_u.w;
        break; // U
    case 4:
        result = m_s.w;
        break; // S
    case 5:
        result = m_pc.w;
        break; // PC
    case 8:
        result = ((uint16_t)0xff00) | m_q.r.a;
        break; // A
    case 9:
        result = ((uint16_t)0xff00) | m_q.r.b;
        break; // B
    case 10:
        result = ((uint16_t)0xff00) | m_cc;
        break; // CC
    case 11:
        result = ((uint16_t)0xff00) | m_dp;
        break; // DP
    default:
        result = 0xffff;
        break;
    }
    return result;
}

void m6809_base::write_exgtfr_register(uint8_t reg, uint16_t value)
{
    switch (reg & 0x0F)
    {
    case 0:
        m_q.r.d = value;
        break; // D
    case 1:
        m_x.w = value;
        break; // X
    case 2:
        m_y.w = value;
        break; // Y
    case 3:
        m_u.w = value;
        break; // U
    case 4:
        m_s.w = value;
        break; // S
    case 5:
        m_pc.w = value;
        break; // PC
    case 8:
        m_q.r.a = (uint8_t)value;
        break; // A
    case 9:
        m_q.r.b = (uint8_t)value;
        break; // B
    case 10:
        m_cc = (uint8_t)value;
        break; // CC
    case 11:
        m_dp = (uint8_t)value;
        break; // DP
    }
}

//**************************************************************************
//  The MC6809
//**************************************************************************

void M6809_HOT m6809_cpu::execute_one()
{
    switch (pop_state())
    {
#include "m6809.hxx"
    }
}

void M6809_HOT m6809_cpu::run(int cycles)
{
    m_icount += cycles;
    m_spin.valid = 0;
    m_spin_floor = SPIN_NO_FLOOR;
    while (m_icount > 0)
        execute_one();
}

