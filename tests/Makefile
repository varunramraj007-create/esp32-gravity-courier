# Host unit tests for components/courier_core (no ESP32 needed).
#   make        build and run all tests
#   make clean
CC       ?= gcc
CFLAGS   ?= -std=c11 -Wall -Wextra -Werror -O1 -g
CORE     := ../components/courier_core
CPPFLAGS := -I$(CORE)/include -I../host -I.
SRCS     := $(wildcard $(CORE)/src/*.c) $(wildcard $(CORE)/assets/*.c) ../host/script.c
HDRS     := $(wildcard $(CORE)/include/*.h) $(wildcard $(CORE)/src/*.h) $(wildcard *.h)
TESTS    := test_level test_body test_world test_env test_input test_sound test_save test_draw test_game test_render test_script test_solutions
BIN      := bin

.PHONY: all test clean
all test: $(addprefix $(BIN)/,$(TESTS))
	@fail=0; for t in $^; do ./$$t || fail=1; done; \
	if [ $$fail -eq 0 ]; then echo "ALL HOST TESTS PASSED"; else echo "SOME TESTS FAILED"; exit 1; fi

$(BIN)/%: %.c $(SRCS) $(HDRS) | $(BIN)
	@$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ $< $(SRCS)

$(BIN):
	mkdir -p $@

clean:
	rm -rf $(BIN)
