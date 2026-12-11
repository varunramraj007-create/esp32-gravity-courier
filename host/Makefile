# Laptop player for Gravity Courier (writes PNG screenshots and GIF replays).
#   make                                  build ./courier
#   ./courier --level 1 --script ../levels/solutions/01.txt --gif out/01.gif
#   make previews                         a GIF per level in out/
CC       ?= gcc
CFLAGS   ?= -std=c11 -Wall -Wextra -Werror -O2
CORE     := ../components/courier_core
CPPFLAGS := -I$(CORE)/include -I.
SRCS     := main.c script.c png.c gif.c $(wildcard $(CORE)/src/*.c) $(wildcard $(CORE)/assets/*.c)
HDRS     := $(wildcard *.h) $(wildcard $(CORE)/include/*.h) $(wildcard $(CORE)/src/*.h)
LEVELS   := 01 02 03 04 05 06 07 08 09 10 11 12

.PHONY: all previews clean
all: courier

courier: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ $(SRCS)

previews: courier | out
	@for n in $(LEVELS); do \
	  ./courier --level $$(expr $$n + 0) --script ../levels/solutions/$$n.txt --gif out/$$n.gif || exit 1; \
	done

out:
	mkdir -p $@

clean:
	rm -rf courier out
