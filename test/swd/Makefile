# Host test for the SWD bit I/O (src/DAP/SW_DP.c)
#
# Builds the current and the reference implementation for the host and checks
# that both produce identical pin sequences. Run with "make" or "make test".

CC        ?= cc
CFLAGS    ?= -O2 -g
CFLAGS    += -std=gnu11 -Wall -Wextra
CPPFLAGS  += -Imock -I../../src

SRC_DIR   := ../../src
REF_NAMES := -DSWJ_Sequence=ref_SWJ_Sequence \
             -DSWD_Sequence=ref_SWD_Sequence \
             -DSWD_Transfer=ref_SWD_Transfer

TARGET    := swd_test

.PHONY: all test clean

all: test

test: $(TARGET)
	./$(TARGET)

$(TARGET): swd_test.o SW_DP.o SW_DP_reference.o
	$(CC) $(CFLAGS) -o $@ $^

swd_test.o: swd_test.c mock/DAP/CMSIS_DAP_hal.h $(SRC_DIR)/DAP/CMSIS_DAP.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

SW_DP.o: $(SRC_DIR)/DAP/SW_DP.c mock/DAP/CMSIS_DAP_hal.h $(SRC_DIR)/DAP/CMSIS_DAP.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

SW_DP_reference.o: SW_DP_reference.c mock/DAP/CMSIS_DAP_hal.h $(SRC_DIR)/DAP/CMSIS_DAP.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(REF_NAMES) -c -o $@ $<

clean:
	$(RM) $(TARGET) *.o
