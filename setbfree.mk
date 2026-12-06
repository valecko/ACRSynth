#
# setbfree.mk
#
# Builds the setBfree tonewheel organ DSP core (external/setBfree) as a static
# library for mt32-pi. Only the realtime engine is used: tone generator,
# vibrato scanner, MIDI mapping, programmes, config parser, overdrive, reverb
# and Leslie (whirl). JACK/ALSA, LV2, GUI and convolution are left out.
#
# setBfree is built separately from Kernel.mk because the kernel is compiled
# with -Werror, which the third-party C code is not written for.
#

include Config.mk

SETBFREE_SRCS	:=	src/tonegen.c \
			src/vibrato.c \
			src/midi.c \
			src/program.c \
			src/pgmParser.c \
			src/cfgParser.c \
			src/state.c \
			b_overdrive/overdrive.c \
			b_reverb/reverb.c \
			b_whirl/whirl.c \
			b_whirl/eqcomp.c

SETBFREE_OBJS	:=	$(patsubst %.c,$(SETBFREEBUILDDIR)/%.o,$(SETBFREE_SRCS))

SETBFREE_CFLAGS	:=	$(CFLAGS_EXTERNAL) -Ofast -std=gnu99 -w \
			-DNDEBUG -DSHAREDIR=\".\" \
			-I $(SETBFREEHOME)/src \
			-I $(SETBFREEHOME)/b_overdrive \
			-I $(SETBFREEHOME)/b_reverb \
			-I $(SETBFREEHOME)/b_whirl

.PHONY: all clean

all: $(SETBFREELIB)

$(SETBFREELIB): $(SETBFREE_OBJS)
	@echo "  AR    $@"
	@$(PREFIX)ar rcs $@ $^

$(SETBFREEBUILDDIR)/%.o: $(SETBFREEHOME)/%.c
	@mkdir -p $(dir $@)
	@echo "  CC    $<"
	@$(PREFIX)gcc $(SETBFREE_CFLAGS) -c -o $@ $<

clean:
	@$(RM) -r $(SETBFREEBUILDDIR)
