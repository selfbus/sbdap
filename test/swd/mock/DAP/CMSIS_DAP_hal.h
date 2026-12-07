/*
 * Host mock of the CMSIS-DAP HAL for the SWD transfer test.
 *
 * Instead of driving GPIOs, every pin access is forwarded to the test, which
 * records the resulting pin sequence and simulates the target's SWDIO output.
 */

#ifndef MOCK_CMSIS_DAP_HAL_H
#define MOCK_CMSIS_DAP_HAL_H

#include <stdint.h>

/* Configuration as on the STM32F042 boards */
#define DAP_SWD                 1
#define DAP_JTAG                0
#define DAP_JTAG_DEV_CNT        8U
#define DAP_DEFAULT_PORT        1U
#define DAP_DEFAULT_SWJ_CLOCK   10000000U
#define CPU_CLOCK               48000000U
#define IO_PORT_WRITE_CYCLES    8U
#define DAP_PACKET_SIZE         64U
#define DAP_PACKET_COUNT        12U
#define SWO_UART                0
#define SWO_MANCHESTER          0
#define SWO_STREAM              0
#define TIMESTAMP_CLOCK         1000U
#define TARGET_DEVICE_FIXED     0

/* Provided by the test */
void     mock_delay (uint32_t delay);
void     mock_swclk (uint32_t level);
void     mock_swdio (uint32_t level);
void     mock_swdio_output (uint32_t enable);
uint32_t mock_swdio_in (void);
uint32_t mock_timestamp (void);

/* Replace the Cortex-M assembly delay loop in CMSIS_DAP.h */
#define DAP_HAL_PIN_DELAY_SLOW
static inline void PIN_DELAY_SLOW (uint32_t delay) { mock_delay(delay); }

static inline uint32_t TIMESTAMP_GET (void)          { return mock_timestamp(); }

static inline void     PIN_SWCLK_TCK_SET (void)      { mock_swclk(1U); }
static inline void     PIN_SWCLK_TCK_CLR (void)      { mock_swclk(0U); }
static inline void     PIN_SWDIO_TMS_SET (void)      { mock_swdio(1U); }
static inline void     PIN_SWDIO_TMS_CLR (void)      { mock_swdio(0U); }
static inline uint32_t PIN_SWDIO_TMS_IN (void)       { return mock_swdio_in(); }
static inline uint32_t PIN_SWDIO_IN (void)           { return mock_swdio_in(); }
static inline void     PIN_SWDIO_OUT (uint32_t bit)  { mock_swdio(bit & 1U); }
static inline void     PIN_SWDIO_OUT_ENABLE (void)   { mock_swdio_output(1U); }
static inline void     PIN_SWDIO_OUT_DISABLE (void)  { mock_swdio_output(0U); }

#endif /* MOCK_CMSIS_DAP_HAL_H */
