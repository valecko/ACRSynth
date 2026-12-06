#
# Build kernel
#

include Config.mk

OBJS		:=	src/config.o \
			src/control/control.o \
			src/control/mister.o \
			src/control/rotaryencoder.o \
			src/control/simplebuttons.o \
			src/control/simpleencoder.o \
			src/kernel.o \
			src/lcd/drivers/hd44780.o \
			src/lcd/drivers/hd44780fourbit.o \
			src/lcd/drivers/hd44780i2c.o \
			src/lcd/drivers/sh1106.o \
			src/lcd/drivers/ssd1306.o \
			src/lcd/ui.o \
			src/main.o \
			src/midimonitor.o \
			src/midiparser.o \
			src/mt32pi.o \
			src/net/applemidi.o \
			src/net/ftpdaemon.o \
			src/net/ftpworker.o \
			src/net/udpmidi.o \
			src/pisound.o \
			src/power.o \
			src/rommanager.o \
			src/soundfontmanager.o \
			src/synth/dexedsynth.o \
			src/synth/hammondsynth.o \
			src/synth/minisynth/minisynthcore.o \
			src/synth/minisynthsynth.o \
			src/synth/mt32synth.o \
			src/synth/opl3/oplmidi.o \
			src/synth/opl3synth.o \
			src/synth/soundfontsynth.o \
			src/zoneallocator.o

EXTRACLEAN	+=	src/*.d src/*.o \
			src/control/*.d src/control/*.o \
			src/lcd/*.d src/lcd/*.o \
			src/lcd/drivers/*.d src/lcd/drivers/*.o \
			src/net/*.d src/net/*.o \
			src/synth/*.d src/synth/*.o \
			src/synth/opl3/*.d src/synth/opl3/*.o \
			src/synth/minisynth/*.d src/synth/minisynth/*.o

#
# inih
#
OBJS		+=	$(INIHHOME)/ini.o
INCLUDE		+=	-I $(INIHHOME)
EXTRACLEAN	+=	$(INIHHOME)/ini.d \
			$(INIHHOME)/ini.o

#
# Synth_Dexed (6-operator FM). Built with the kernel's flags, but warnings are
# disabled for the third-party sources (the kernel uses -Werror -Wextra).
# include/dexedcompat provides a minimal CMSIS-DSP arm_math.h.
#
DEXED_SRCS	:=	PluginFx.cpp dexed.cpp dx7note.cpp env.cpp exp2.cpp fm_core.cpp \
			fm_op_kernel.cpp freqlut.cpp lfo.cpp pitchenv.cpp porta.cpp sin.cpp \
			EngineMkI.cpp EngineMsfa.cpp EngineOpl.cpp
DEXED_OBJS	:=	$(addprefix $(DEXEDHOME)/src/,$(DEXED_SRCS:.cpp=.o))
OBJS		+=	$(DEXED_OBJS)
INCLUDE		+=	-isystem $(DEXEDHOME)/src \
			-isystem include/dexedcompat
EXTRACLEAN	+=	$(DEXEDHOME)/src/*.d $(DEXEDHOME)/src/*.o

#
# ymfm (Yamaha FM chip emulation, OPL3 engine). Only the OPL family is needed;
# ymfm_opl.cpp also contains the Y8950/YMF278B, which pull in the ADPCM/PCM units.
#
YMFM_SRCS	:=	ymfm_opl.cpp ymfm_adpcm.cpp ymfm_pcm.cpp
YMFM_OBJS	:=	$(addprefix $(YMFMHOME)/src/,$(YMFM_SRCS:.cpp=.o))
OBJS		+=	$(YMFM_OBJS)
INCLUDE		+=	-isystem $(YMFMHOME)/src
EXTRACLEAN	+=	$(YMFMHOME)/src/*.d $(YMFMHOME)/src/*.o

#
# MiniSynth Pi synthesis modules (virtual analog engine) and Circle's Properties
# addon, which MiniSynth uses to read patch files. The MiniSynth directory is only
# added with -iquote for the files that need it: it contains headers named
# math.h and config.h, which must not shadow the system / mt32-pi ones.
#
MINISYNTH_SRCS	:=	amplifier.cpp envelopegenerator.cpp filter.cpp mixer.cpp oscillator.cpp \
			parameter.cpp patch.cpp reverbmodule.cpp voice.cpp
MINISYNTH_OBJS	:=	$(addprefix $(MINISYNTHHOME)/src/,$(MINISYNTH_SRCS:.cpp=.o))
PROPERTIES_OBJS	:=	$(addprefix $(CIRCLEHOME)/addon/Properties/,properties.o propertiesbasefile.o propertiesfatfsfile.o)
OBJS		+=	$(MINISYNTH_OBJS) $(PROPERTIES_OBJS)
EXTRACLEAN	+=	$(MINISYNTHHOME)/src/*.d $(MINISYNTHHOME)/src/*.o \
			$(PROPERTIES_OBJS) $(PROPERTIES_OBJS:.o=.d)

include $(CIRCLEHOME)/Rules.mk

CFLAGS		+=	-Werror -Wextra -Wno-unused-parameter

CFLAGS		+=	-I "$(NEWLIBDIR)/include" \
			-I $(STDDEF_INCPATH) \
			-I $(CIRCLESTDLIBHOME)/include \
			-I include \
			-I .

LIBS 		:=	$(CIRCLE_STDLIB_LIBS) \
			$(CIRCLEHOME)/addon/fatfs/libfatfs.a \
			$(CIRCLEHOME)/addon/SDCard/libsdcard.a \
			$(CIRCLEHOME)/addon/wlan/hostap/wpa_supplicant/libwpa_supplicant.a \
			$(CIRCLEHOME)/addon/wlan/libwlan.a \
			$(CIRCLEHOME)/lib/fs/libfs.a \
			$(CIRCLEHOME)/lib/input/libinput.a \
			$(CIRCLEHOME)/lib/libcircle.a \
			$(CIRCLEHOME)/lib/net/libnet.a \
			$(CIRCLEHOME)/lib/sched/libsched.a \
			$(CIRCLEHOME)/lib/sound/libsound.a \
			$(CIRCLEHOME)/lib/usb/libusb.a

ifeq ($(HDMI_CONSOLE), 1)
DEFINE		+=	-D HDMI_CONSOLE
endif

-include $(DEPS)

INCLUDE		+=	-I $(MT32EMUBUILDDIR)/include
EXTRALIBS	+=	$(MT32EMULIB)

INCLUDE		+=	-I $(FLUIDSYNTHBUILDDIR)/include \
			-I $(FLUIDSYNTHHOME)/include
EXTRALIBS	+=	$(FLUIDSYNTHLIB)

# setBfree headers are C and not -Wextra clean; treat them as system headers
INCLUDE		+=	-isystem $(SETBFREEHOME)/src \
			-isystem $(SETBFREEHOME)/b_overdrive \
			-isystem $(SETBFREEHOME)/b_reverb \
			-isystem $(SETBFREEHOME)/b_whirl
EXTRALIBS	+=	$(SETBFREELIB)

# Synth_Dexed sources (see above) are third-party code: no warnings for them
$(DEXED_OBJS): CFLAGS += -w
$(YMFM_OBJS): CFLAGS += -w
$(MINISYNTH_OBJS) $(PROPERTIES_OBJS): CFLAGS += -w
src/synth/minisynth/minisynthcore.o src/synth/minisynth/minisynthcore.d: CFLAGS += -iquote $(MINISYNTHHOME)/src

#
# Generate version string from git tag
#
VERSION=$(shell git describe --tags --dirty --always 2>/dev/null)
ifneq ($(VERSION),)
DEFINE		+=	-D MT32_PI_VERSION=\"$(VERSION)\"
endif
