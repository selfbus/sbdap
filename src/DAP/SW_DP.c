/* CMSIS-DAP Interface Firmware
 * Copyright (c) 2009-2013 ARM Limited
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "DAP/CMSIS_DAP_hal.h"
#include "DAP/CMSIS_DAP.h"


// SW Macros

#define PIN_SWCLK_SET PIN_SWCLK_TCK_SET
#define PIN_SWCLK_CLR PIN_SWCLK_TCK_CLR

#define SW_CLOCK_CYCLE()                \
  PIN_SWCLK_CLR();                      \
  PIN_DELAY();                          \
  PIN_SWCLK_SET();                      \
  PIN_DELAY()

#define SW_WRITE_BIT(bit)               \
  PIN_SWDIO_OUT(bit);                   \
  PIN_SWCLK_CLR();                      \
  PIN_DELAY();                          \
  PIN_SWCLK_SET();                      \
  PIN_DELAY()

#define SW_READ_BIT(bit)                \
  PIN_SWCLK_CLR();                      \
  PIN_DELAY();                          \
  bit = PIN_SWDIO_IN();                 \
  PIN_SWCLK_SET();                      \
  PIN_DELAY()

#define PIN_DELAY() PIN_DELAY_SLOW(DAP_Data.clock_delay)


// Generate SWJ Sequence
//   count:  sequence bit count
//   data:   pointer to sequence bit data
//   return: none
#if ((DAP_SWD != 0) || (DAP_JTAG != 0))
void SWJ_Sequence (uint32_t count, const uint8_t *data) {
  uint32_t val;
  uint32_t n;

  val = 0U;
  n = 0U;
  while (count--) {
    if (n == 0U) {
      val = *data++;
      n = 8U;
    }
    if (val & 1U) {
      PIN_SWDIO_TMS_SET();
    } else {
      PIN_SWDIO_TMS_CLR();
    }
    SW_CLOCK_CYCLE();
    val >>= 1;
    n--;
  }
}
#endif


// Generate SWD Sequence
//   info:   sequence information
//   swdo:   pointer to SWDIO generated data
//   swdi:   pointer to SWDIO captured data
//   return: none
#if (DAP_SWD != 0)
void SWD_Sequence (uint32_t info, const uint8_t *swdo, uint8_t *swdi) {
  uint32_t val;
  uint32_t bit;
  uint32_t n, k;

  n = info & SWD_SEQUENCE_CLK;
  if (n == 0U) {
    n = 64U;
  }

  if (info & SWD_SEQUENCE_DIN) {
    while (n) {
      val = 0U;
      for (k = 8U; k && n; k--, n--) {
        SW_READ_BIT(bit);
        val >>= 1;
        val  |= bit << 7;
      }
      val >>= k;
      *swdi++ = (uint8_t)val;
    }
  } else {
    while (n) {
      val = *swdo++;
      for (k = 8U; k && n; k--, n--) {
        SW_WRITE_BIT(val);
        val >>= 1;
      }
    }
  }
}
#endif


#if (DAP_SWD != 0)


// Bit level SWD I/O
//
// The bit loops live in small functions with few live variables, so that GCC
// can keep everything in registers on a Cortex-M0. Each function exists in a
// fast variant (no delay) and a slow variant (delay from DAP_Data.clock_delay).
//
// Read:  n = 1..32 bits, LSB first; returns the bits left-aligned (in the
//        upper n bits), use SWD_READ() to get them right-aligned
// Write: n = 1..32 bits of val, LSB first
// Clock: n >= 1 clock cycles without data
// n must not be 0: the loops test at the end, which saves cycles per bit.
#define SWD_BitFunctions(speed)         /**/                                    \
static uint32_t SWD_Read##speed (uint32_t n) {                                  \
  const uint32_t delay = DAP_Data.clock_delay;                                  \
  uint32_t bit;                                                                 \
  uint32_t val = 0U;                                                            \
  (void)delay;                                                                  \
  do {                                                                          \
    SW_READ_BIT(bit);                                                           \
    val = (val >> 1) | (bit << 31);                                             \
  } while (--n);                                                                \
  return val;                                                                   \
}                                                                               \
static void SWD_Write##speed (uint32_t val, uint32_t n) {                       \
  const uint32_t delay = DAP_Data.clock_delay;                                  \
  (void)delay;                                                                  \
  do {                                                                          \
    SW_WRITE_BIT(val);                                                          \
    val >>= 1;                                                                  \
  } while (--n);                                                                \
}                                                                               \
static void SWD_Clock##speed (uint32_t n) {                                     \
  const uint32_t delay = DAP_Data.clock_delay;                                  \
  (void)delay;                                                                  \
  do {                                                                          \
    SW_CLOCK_CYCLE();                                                           \
  } while (--n);                                                                \
}

#undef  PIN_DELAY
#define PIN_DELAY() PIN_DELAY_FAST()
SWD_BitFunctions(Fast)

#undef  PIN_DELAY
#define PIN_DELAY() PIN_DELAY_SLOW(delay)
SWD_BitFunctions(Slow)

#undef  PIN_DELAY
#define PIN_DELAY() PIN_DELAY_SLOW(DAP_Data.clock_delay)

typedef struct {
  uint32_t (*read)  (uint32_t n);
  void     (*write) (uint32_t val, uint32_t n);
  void     (*clock) (uint32_t n);
} SWD_IO;

static const SWD_IO SWD_IO_Fast = { SWD_ReadFast, SWD_WriteFast, SWD_ClockFast };
static const SWD_IO SWD_IO_Slow = { SWD_ReadSlow, SWD_WriteSlow, SWD_ClockSlow };

// Read n bits (n must be a constant 1..32), right-aligned
#define SWD_READ(io, n) ((io)->read(n) >> (32U - (n)))


// Parity of a 32-bit value (1 if an odd number of bits is set)
static uint32_t SWD_Parity (uint32_t val) {
  val ^= val >> 16;
  val ^= val >> 8;
  val ^= val >> 4;
  return (0x6996U >> (val & 0xFU)) & 1U;
}


// SWD Transfer I/O
//   request: A[3:2] RnW APnDP
//   data:    DATA[31:0]
//   return:  ACK[2:0]
uint8_t  SWD_Transfer(uint32_t request, uint32_t *data) {
  const SWD_IO *io = DAP_Data.fast_clock ? &SWD_IO_Fast : &SWD_IO_Slow;
  uint32_t ack;
  uint32_t val;
  uint32_t turnaround = DAP_Data.swd_conf.turnaround;
  uint32_t n;

  /* Packet Request: Start, APnDP, RnW, A2, A3, Parity, Stop, Park */
  val = request & 0x0FU;
  val = 0x81U | (val << 1) | (SWD_Parity(val) << 5);
  io->write(val, 8U);

  /* Turnaround */
  PIN_SWDIO_OUT_DISABLE();
  io->clock(turnaround);

  /* Acknowledge response */
  ack = SWD_READ(io, 3U);

  if (ack == DAP_TRANSFER_OK) {         /* OK response */
    /* Data transfer */
    if (request & DAP_TRANSFER_RnW) {
      /* Read data */
      val = SWD_READ(io, 32U);          /* Read RDATA[0:31] */
      if (SWD_Parity(val) != SWD_READ(io, 1U)) { /* Read Parity */
        ack = DAP_TRANSFER_ERROR;
      }
      if (data) { *data = val; }
      /* Turnaround */
      io->clock(turnaround);
      PIN_SWDIO_OUT_ENABLE();
    } else {
      /* Turnaround */
      io->clock(turnaround);
      PIN_SWDIO_OUT_ENABLE();
      /* Write data */
      val = *data;
      io->write(val, 32U);              /* Write WDATA[0:31] */
      io->write(SWD_Parity(val), 1U);   /* Write Parity Bit */
    }
    /* Capture Timestamp */
    if (request & DAP_TRANSFER_TIMESTAMP) {
      DAP_Data.timestamp = TIMESTAMP_GET();
    }
    /* Idle cycles */
    n = DAP_Data.transfer.idle_cycles;
    if (n) {
      PIN_SWDIO_OUT(0U);
      io->clock(n);
    }
    PIN_SWDIO_OUT(1U);
    return ((uint8_t)ack);
  }

  if ((ack == DAP_TRANSFER_WAIT) || (ack == DAP_TRANSFER_FAULT)) {
    /* WAIT or FAULT response */
    if (DAP_Data.swd_conf.data_phase && ((request & DAP_TRANSFER_RnW) != 0U)) {
      io->clock(32U+1U);                /* Dummy Read RDATA[0:31] + Parity */
    }
    /* Turnaround */
    io->clock(turnaround);
    PIN_SWDIO_OUT_ENABLE();
    if (DAP_Data.swd_conf.data_phase && ((request & DAP_TRANSFER_RnW) == 0U)) {
      PIN_SWDIO_OUT(0U);
      io->clock(32U+1U);                /* Dummy Write WDATA[0:31] + Parity */
    }
    PIN_SWDIO_OUT(1U);
    return ((uint8_t)ack);
  }

  /* Protocol error */
  io->clock(turnaround + 32U + 1U);     /* Back off data phase */
  PIN_SWDIO_OUT_ENABLE();
  PIN_SWDIO_OUT(1U);
  return ((uint8_t)ack);
}


#endif  /* (DAP_SWD != 0) */
