/*
 * Host test for the SWD bit I/O in src/DAP/SW_DP.c
 *
 * Runs the current implementation and the reference implementation
 * (SW_DP_reference.c) with the same randomized inputs against a simulated
 * target and checks that both produce exactly the same pin sequence, the same
 * delays and the same results.
 *
 * The pin sequence is recorded as a string:
 *   C/c  SWCLK high/low
 *   D/d  SWDIO driven high/low
 *   O/I  SWDIO switched to output/input
 *   w<n> delay with value n
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "DAP/CMSIS_DAP_hal.h"
#include "DAP/CMSIS_DAP.h"

#define TRANSFER_RUNS   200000
#define SEQUENCE_RUNS   20000
#define TRACE_MAX       2048

DAP_Data_t DAP_Data;

/* Reference implementation, compiled with renamed symbols */
extern void     ref_SWJ_Sequence (uint32_t count, const uint8_t *data);
extern void     ref_SWD_Sequence (uint32_t info, const uint8_t *swdo, uint8_t *swdi);
extern uint8_t  ref_SWD_Transfer (uint32_t request, uint32_t *data);


/*
 * Simulated pins and target
 */

typedef struct {
    char   text[TRACE_MAX];
    size_t len;
} trace_t;

static struct {
    uint32_t swclk;
    uint32_t swdio;
    uint32_t output;
    uint32_t edges;         /* rising SWCLK edges so far */
    uint32_t target_seed;   /* selects the bits the target drives */
    uint32_t timestamp;
    trace_t *trace;
} pins;

static void trace_add(char c) {
    trace_t *t = pins.trace;
    if (t->len < TRACE_MAX - 1U) {
        t->text[t->len++] = c;
        t->text[t->len] = '\0';
    }
}

static void pins_reset(trace_t *trace, uint32_t target_seed) {
    pins.swclk = 1U;
    pins.swdio = 1U;
    pins.output = 1U;
    pins.edges = 0U;
    pins.target_seed = target_seed;
    pins.timestamp = 0U;
    pins.trace = trace;
    trace->len = 0U;
    trace->text[0] = '\0';
}

void mock_delay(uint32_t delay) {
    trace_add('w');
    trace_add((char)('0' + (delay % 10U)));
}

void mock_swclk(uint32_t level) {
    if (level != pins.swclk) {
        if (level) {
            pins.edges++;
        }
        trace_add(level ? 'C' : 'c');
    }
    pins.swclk = level;
}

void mock_swdio(uint32_t level) {
    if (pins.output && (level != pins.swdio)) {
        trace_add(level ? 'D' : 'd');
    }
    pins.swdio = level;
}

void mock_swdio_output(uint32_t enable) {
    if (enable != pins.output) {
        trace_add(enable ? 'O' : 'I');
        if (enable) {
            trace_add(pins.swdio ? 'D' : 'd');
        }
    }
    pins.output = enable;
}

/* The target drives a pseudo-random bit per clock cycle while SWDIO is an input */
uint32_t mock_swdio_in(void) {
    uint32_t x;

    if (pins.output) {
        return pins.swdio;
    }
    x = (pins.edges + 1U) * 2654435761U ^ pins.target_seed;
    x ^= x >> 13;
    x *= 0x5bd1e995U;
    x ^= x >> 15;
    return x & 1U;
}

uint32_t mock_timestamp(void) {
    return ++pins.timestamp;
}


/*
 * Test helpers
 */

static uint32_t rnd(void) {
    static uint32_t state = 12345U;
    state = state * 1103515245U + 12345U;
    return state >> 8;
}

static uint32_t rnd32(void) {
    return rnd() ^ (rnd() << 16);
}

static void random_config(void) {
    memset(&DAP_Data, 0, sizeof(DAP_Data));
    DAP_Data.fast_clock = rnd() & 1U;
    DAP_Data.clock_delay = 1U + (rnd() & 3U);
    DAP_Data.swd_conf.turnaround = 1U + (rnd() & 3U);
    DAP_Data.swd_conf.data_phase = rnd() & 1U;
    DAP_Data.transfer.idle_cycles = ((rnd() & 7U) < 5U) ? 0U : (rnd() & 7U);
}

static int failures;

static void report(const char *what, int run, const char *detail,
                   const trace_t *ref, const trace_t *cur) {
    failures++;
    if (failures <= 5) {
        printf("FAIL %s run %d: %s\n", what, run, detail);
        printf("  fast=%u delay=%u turnaround=%u data_phase=%u idle=%u\n",
               DAP_Data.fast_clock, (unsigned)DAP_Data.clock_delay,
               DAP_Data.swd_conf.turnaround, DAP_Data.swd_conf.data_phase,
               DAP_Data.transfer.idle_cycles);
        printf("  reference: %s\n", ref->text);
        printf("  current:   %s\n", cur->text);
    }
}


/*
 * Tests
 */

static void test_swd_transfer(void) {
    static trace_t ref_trace, cur_trace;
    unsigned long ack_count[16] = {0};
    int run;

    for (run = 0; run < TRANSFER_RUNS; run++) {
        const uint32_t request = rnd() & 0x8FU;   /* timestamp, A3:A2, RnW, APnDP */
        const uint32_t data = rnd32();
        const uint32_t target_seed = rnd32();
        const int null_data = (request & DAP_TRANSFER_RnW) && ((rnd() & 7U) == 0U);
        uint32_t ref_data = data, cur_data = data;
        uint32_t ref_timestamp, cur_timestamp;
        uint8_t ref_ack, cur_ack;

        random_config();

        pins_reset(&ref_trace, target_seed);
        ref_ack = ref_SWD_Transfer(request, null_data ? NULL : &ref_data);
        ref_timestamp = DAP_Data.timestamp;
        DAP_Data.timestamp = 0U;

        pins_reset(&cur_trace, target_seed);
        cur_ack = SWD_Transfer(request, null_data ? NULL : &cur_data);
        cur_timestamp = DAP_Data.timestamp;

        ack_count[ref_ack & 0x0FU]++;

        if (strcmp(ref_trace.text, cur_trace.text) != 0) {
            report("SWD_Transfer", run, "pin sequence differs", &ref_trace, &cur_trace);
        } else if (ref_ack != cur_ack) {
            report("SWD_Transfer", run, "ACK differs", &ref_trace, &cur_trace);
        } else if (ref_data != cur_data) {
            report("SWD_Transfer", run, "data differs", &ref_trace, &cur_trace);
        } else if (ref_timestamp != cur_timestamp) {
            report("SWD_Transfer", run, "timestamp differs", &ref_trace, &cur_trace);
        }
    }

    printf("SWD_Transfer: %d runs (OK %lu, WAIT %lu, FAULT %lu, parity error %lu, other %lu)\n",
           TRANSFER_RUNS, ack_count[DAP_TRANSFER_OK], ack_count[DAP_TRANSFER_WAIT],
           ack_count[DAP_TRANSFER_FAULT], ack_count[DAP_TRANSFER_ERROR],
           TRANSFER_RUNS - ack_count[DAP_TRANSFER_OK] - ack_count[DAP_TRANSFER_WAIT]
               - ack_count[DAP_TRANSFER_FAULT] - ack_count[DAP_TRANSFER_ERROR]);

    /* Make sure every response path was actually exercised */
    if (!ack_count[DAP_TRANSFER_OK] || !ack_count[DAP_TRANSFER_WAIT] ||
        !ack_count[DAP_TRANSFER_FAULT] || !ack_count[DAP_TRANSFER_ERROR] ||
        !ack_count[0]) {
        printf("FAIL SWD_Transfer: not all response paths were covered\n");
        failures++;
    }
}

static void test_swj_sequence(void) {
    static trace_t ref_trace, cur_trace;
    uint8_t data[16];
    int run;

    for (run = 0; run < SEQUENCE_RUNS; run++) {
        const uint32_t count = 1U + (rnd() % (8U * sizeof(data)));
        size_t i;

        for (i = 0; i < sizeof(data); i++) {
            data[i] = (uint8_t)rnd();
        }
        random_config();

        pins_reset(&ref_trace, 0U);
        ref_SWJ_Sequence(count, data);
        pins_reset(&cur_trace, 0U);
        SWJ_Sequence(count, data);

        if (strcmp(ref_trace.text, cur_trace.text) != 0) {
            report("SWJ_Sequence", run, "pin sequence differs", &ref_trace, &cur_trace);
        }
    }
    printf("SWJ_Sequence: %d runs\n", SEQUENCE_RUNS);
}

static void test_swd_sequence(void) {
    static trace_t ref_trace, cur_trace;
    uint8_t swdo[8], ref_swdi[8], cur_swdi[8];
    int run;

    for (run = 0; run < SEQUENCE_RUNS; run++) {
        const uint32_t info = rnd() & (SWD_SEQUENCE_CLK | SWD_SEQUENCE_DIN);
        const uint32_t target_seed = rnd32();
        size_t i;

        for (i = 0; i < sizeof(swdo); i++) {
            swdo[i] = (uint8_t)rnd();
        }
        memset(ref_swdi, 0xA5, sizeof(ref_swdi));
        memset(cur_swdi, 0xA5, sizeof(cur_swdi));
        random_config();

        /* SWD_Sequence expects SWDIO to be switched by the caller for input */
        pins_reset(&ref_trace, target_seed);
        pins.output = (info & SWD_SEQUENCE_DIN) ? 0U : 1U;
        ref_SWD_Sequence(info, swdo, ref_swdi);
        pins_reset(&cur_trace, target_seed);
        pins.output = (info & SWD_SEQUENCE_DIN) ? 0U : 1U;
        SWD_Sequence(info, swdo, cur_swdi);

        if (strcmp(ref_trace.text, cur_trace.text) != 0) {
            report("SWD_Sequence", run, "pin sequence differs", &ref_trace, &cur_trace);
        } else if (memcmp(ref_swdi, cur_swdi, sizeof(ref_swdi)) != 0) {
            report("SWD_Sequence", run, "captured data differs", &ref_trace, &cur_trace);
        }
    }
    printf("SWD_Sequence: %d runs\n", SEQUENCE_RUNS);
}

int main(void) {
    test_swd_transfer();
    test_swj_sequence();
    test_swd_sequence();

    if (failures) {
        printf("FAILED: %d mismatches\n", failures);
        return EXIT_FAILURE;
    }
    printf("PASSED\n");
    return EXIT_SUCCESS;
}
