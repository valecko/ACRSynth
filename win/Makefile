#
# win/Makefile – ACRSynth for Windows (MinGW-w64), run by win/build_win.sh inside
# the mt32pi-win Docker image:
#   SRC = repository root (/src), EXT = engine sources (/work/hammond/external),
#   OBJ = object directory, MUNT = Munt build directory (libmt32emu.a)
#
# Uses the same engine code as the kernel; the Circle library is replaced by the
# stand-ins in win/shim. JV880=1 (default) includes the Roland JV-880 engine – a
# build with it must not be distributed (see src/synth/jv880/jv880core.h).
#

CXX		:= x86_64-w64-mingw32-g++
CC		:= x86_64-w64-mingw32-gcc
JV880		?= 1

# -MMD -MP: header dependencies (.d next to each object), included at the end
COMMON		:= -O2 -w -MMD -MP -I $(SRC)/win/shim -I $(SRC)/include -I $(EXT)/inih \
		   -I $(MUNT)/include -I $(EXT)/munt/mt32emu/src
CXXFLAGS	:= $(COMMON) -std=gnu++14
CFLAGS		:= $(COMMON) -std=gnu11
ifeq ($(JV880),1)
CXXFLAGS	+= -D ACRSYNTH_JV880
endif

# --- mt32-pi code and the Windows front end ---------------------------------
# SC-55: wrappers that include the unchanged Nuked-SC55 sources in namespace NukedSC55
SC55EMU		:= $(addprefix src/synth/sc55/sc55emu_,mcu.cpp interrupt.cpp opcodes.cpp timer.cpp submcu.cpp pcm.cpp)
# SoundScape: C wrappers that compile the unchanged 86Box sources (Musashi, ES5506)
SSCAPEEMU	:= $(addprefix src/synth/soundscape/sscapeemu_,m68kcpu.c m68kops.c softfloat.c es5506.c)
# OPL4: C wrapper that compiles the unchanged 86Box YRW801 tables
OPL4EMU		:= src/synth/opl4/opl4emu_yrw801.c
# SID: reSIDfp (libresidfp 1.3.0, copy in src/synth/sid/residfp)
RESIDFP		:= $(patsubst $(SRC)/%,%,$(wildcard $(SRC)/src/synth/sid/residfp/*.cpp)) \
		   src/synth/sid/residfp/resample/SincResampler.cpp
# Chips: sound chip emulations from ACRComp
CHIPS		:= $(addprefix src/synth/chips/Chip,Ay8910.cpp GbDmg.cpp HuC6280.cpp K051649.cpp NesApu.cpp Pokey.cpp Saa1099.cpp Sn76489.cpp)
CORE		:= win/shim/winshim.cpp win/hat.cpp win/main_win.cpp \
		   src/config.cpp src/controllermap.cpp src/infoscreen.cpp src/panel.cpp src/midimonitor.cpp src/midiparser.cpp src/rommanager.cpp \
		   src/lcd/ui.cpp src/lcd/drivers/ssd1306.cpp \
		   src/synth/mt32synth.cpp src/synth/hammondsynth.cpp src/synth/dexedsynth.cpp \
		   src/synth/opl3synth.cpp src/synth/opl3/oplmidi.cpp \
		   src/synth/minisynthsynth.cpp src/synth/minisynth/minisynthcore.cpp \
		   src/synth/open303synth.cpp src/synth/open303/open303core.cpp \
		   src/synth/plaitssynth.cpp src/synth/plaits/plaitscore.cpp \
		   src/synth/amysynth.cpp src/synth/amy/amycore.cpp \
		   src/synth/physicalsynth.cpp src/synth/physical/physicalcore.cpp src/synth/physical/ringspart.cpp \
		   src/synth/epianosynth.cpp src/synth/epiano/epianocore.cpp \
		   src/synth/stksynth.cpp src/synth/stk/stkcore.cpp src/synth/stk/stkbase.cpp \
		   src/synth/stk/stkfileread.cpp src/synth/stk/stkrawwaves.cpp \
		   src/synth/aeolussynth.cpp src/synth/aeolus/aeoluscore.cpp src/synth/aeolus/aeolusrankwave.cpp \
		   src/synth/aeolus/aeolusstops.cpp \
		   src/synth/jx10synth.cpp src/synth/jx10/jx10core.cpp \
		   src/synth/obxdsynth.cpp src/synth/obxd/obxdcore.cpp src/synth/obxd/obxdprograms.cpp \
		   src/synth/pianosynth.cpp src/synth/piano/pianocore.cpp \
		   src/synth/imfcsynth.cpp src/synth/imfc/imfccore.cpp src/synth/imfc/imfcfirmware.cpp \
		   src/synth/sc55synth.cpp src/synth/sc55/sc55core.cpp $(SC55EMU) \
		   src/synth/soundscapesynth.cpp src/synth/soundscape/sscapecore.cpp \
		   src/synth/opl4synth.cpp src/synth/opl4/opl4core.cpp \
		   src/synth/sidsynth.cpp src/synth/sid/sidcore.cpp $(RESIDFP)	\
		   src/synth/chipssynth.cpp src/synth/chips/chipscore.cpp $(CHIPS)	\
		   src/synth/thereminsynth.cpp src/synth/theremin/theremincore.cpp	\
		   src/synth/samplersynth.cpp src/synth/sampler/samplercore.cpp src/synth/sampler/samplerlibrary.cpp \
		   src/synth/sampler/samplerakai.cpp src/synth/sampler/sampleremu.cpp \
		   src/synth/audiopcisynth.cpp src/synth/audiopci/audiopcicore.cpp src/synth/audiopci/ecwbank.cpp	\
		   src/synth/fmchipssynth.cpp src/synth/fmchips/fmchipscore.cpp src/synth/fmchips/fmchipspatches.cpp	\
		   src/synth/granularsynth.cpp src/synth/granular/granularcore.cpp src/synth/granular/granularwav.cpp	\
		   src/synth/vectorsynth.cpp src/synth/vector/vectorcore.cpp src/synth/vector/vectordata.cpp	\
		   src/synth/bristolsynth.cpp src/synth/bristol/bristolcore.cpp
# Bristol: host, headless GUI and memories (C) + copy of the bristol sources (upstream/*.c)
BRISTOLC	:= $(addprefix src/synth/bristol/,bristolhost.c bristolgui.c bristolmemories.c) \
		   $(patsubst $(SRC)/%,%,$(wildcard $(SRC)/src/synth/bristol/upstream/*.c))
ifeq ($(JV880),1)
CORE		+= src/synth/jv880synth.cpp src/synth/jv880/jv880core.cpp
endif
CORE_OBJS	:= $(addprefix $(OBJ)/core/,$(CORE:.cpp=.o)) $(OBJ)/core/src/synth/amy/amyglue.o $(OBJ)/inih/ini.o \
		   $(addprefix $(OBJ)/core/,$(SSCAPEEMU:.c=.o)) $(addprefix $(OBJ)/core/,$(OPL4EMU:.c=.o)) \
		   $(addprefix $(OBJ)/core/,$(BRISTOLC:.c=.o))

# --- engine libraries (unchanged sources) -------------------------------------
SB_SRCS		:= src/tonegen.c src/vibrato.c src/midi.c src/program.c src/pgmParser.c src/cfgParser.c src/state.c \
		   b_overdrive/overdrive.c b_reverb/reverb.c b_whirl/whirl.c b_whirl/eqcomp.c
DX_SRCS		:= PluginFx dexed dx7note env exp2 fm_core fm_op_kernel freqlut lfo pitchenv porta sin EngineMkI EngineMsfa EngineOpl
YM_SRCS		:= ymfm_opl ymfm_adpcm ymfm_pcm ymfm_opm ymfm_opn ymfm_ssg
MS_SRCS		:= amplifier envelopegenerator filter mixer oscillator parameter patch reverbmodule voice
O3_SRCS		:= $(notdir $(wildcard $(EXT)/open303/Source/DSPCode/rosic_*.cpp)) GlobalFunctions.cpp
PL_SRCS		:= $(patsubst $(EXT)/%,%,$(wildcard $(EXT)/eurorack/plaits/dsp/*.cc $(EXT)/eurorack/plaits/dsp/*/*.cc)) \
		   eurorack/plaits/resources.cc stmlib/dsp/units.cc stmlib/utils/random.cc
PH_SRCS		:= $(patsubst $(EXT)/%,%,$(wildcard $(EXT)/eurorack/elements/dsp/*.cc $(EXT)/eurorack/rings/dsp/*.cc)) \
		   eurorack/elements/resources.cc eurorack/rings/resources.cc
BE_SRCS		:= eurorack/beads/dsp/trigger_generator.cc eurorack/beads/dsp/mu_law.cc eurorack/beads/resources.cc
AMY_SRCS	:= algorithms amy envelope examples parse filters oscillators pcm interp_partials custom delay \
		   log2_exp2 patches transfer sequencer instrument amy_midi api midi_mappings cv_trigger note_output
JV_SRCS		:= mcu mcu_opcodes pcm lcd
STK_SRCS	:= ADSR BandedWG BeeThree BiQuad BlowBotl Bowed Clarinet DelayA DelayL Envelope FM FMVoices \
		   FileLoop FileWvIn Fir Flute FormSwep HevyMetl Mandolin Modal ModalBar Moog Noise OnePole OneZero \
		   PercFlut Phonemes PoleZero Rhodey Sampler Saxofony Shakers SineWave Sitar StifKarp TubeBell Twang \
		   TwoZero Wurley
AEOLUS_SRCS	:= addsynth asection division exp2ap reverb rngen scales

LIB_OBJS	:= $(addprefix $(OBJ)/setbfree/,$(SB_SRCS:.c=.o)) \
		   $(addprefix $(OBJ)/dexed/,$(addsuffix .o,$(DX_SRCS))) \
		   $(addprefix $(OBJ)/ymfm/,$(addsuffix .o,$(YM_SRCS))) \
		   $(addprefix $(OBJ)/minisynth/,$(addsuffix .o,$(MS_SRCS))) \
		   $(addprefix $(OBJ)/open303/,$(O3_SRCS:.cpp=.o)) $(OBJ)/open303/fft4g.o \
		   $(addprefix $(OBJ)/plaits/,$(PL_SRCS:.cc=.o)) \
		   $(addprefix $(OBJ)/plaits/,$(PH_SRCS:.cc=.o)) \
		   $(addprefix $(OBJ)/plaits/,$(BE_SRCS:.cc=.o)) \
		   $(addprefix $(OBJ)/amy/,$(addsuffix .o,$(AMY_SRCS))) \
		   $(addprefix $(OBJ)/stk/,$(addsuffix .o,$(STK_SRCS))) \
		   $(addprefix $(OBJ)/aeolus/,$(addsuffix .o,$(AEOLUS_SRCS)))
ifeq ($(JV880),1)
LIB_OBJS	+= $(addprefix $(OBJ)/jv880/,$(addsuffix .o,$(JV_SRCS)))
endif

# Per-engine flags (as in Kernel.mk and the host tests)
SB_FLAGS	:= -DNDEBUG -DSHAREDIR=\".\" -isystem $(EXT)/setBfree/src -isystem $(EXT)/setBfree/b_overdrive \
		   -isystem $(EXT)/setBfree/b_reverb -isystem $(EXT)/setBfree/b_whirl
DX_FLAGS	:= -D__circle__ -isystem $(EXT)/Synth_Dexed/src -isystem $(SRC)/include/dexedcompat
YM_FLAGS	:= -isystem $(EXT)/ymfm/src
MS_FLAGS	:= -DRASPPI=3 -include $(SRC)/tests/minisynth/compat/minisynth_prefix.h -iquote $(EXT)/minisynth/src
O3_FLAGS	:= -fno-strict-aliasing -iquote $(EXT)/open303/Source/DSPCode
O3_PREFIX	:= -include $(SRC)/include/open303compat/open303_prefix.h
PL_FLAGS	:= -DTEST -include $(SRC)/include/plaitscompat/plaits_prefix.h -iquote $(EXT)/eurorack -iquote $(EXT)
AMY_FLAGS	:= -DAMY_NO_MINIAUDIO -DAMY_HOST_MIDI -DAMY_WAVETABLE -iquote $(EXT)/amy/src
STK_FLAGS	:= -include $(SRC)/include/stkcompat/stk_prefix.h -iquote $(EXT)/stk/include
JV_FLAGS	:= -include $(SRC)/include/jv880compat/jv880_prefix.h -iquote $(EXT)/mini-jv880/src
AEOLUS_FLAGS	:= -I $(SRC)/include/aeoluscompat -iquote $(EXT)/aeolus/source
AEOLUS_PREFIX	:= -w -include $(SRC)/include/aeoluscompat/aeolus_prefix.h
SSCAPE_FLAGS	:= -iquote $(EXT)/86Box/src/sound/musashi -iquote $(EXT)/86Box/src/sound -I $(EXT)/86Box/src/include
OPL4_FLAGS	:= -iquote $(EXT)/86Box/src/sound -I $(EXT)/86Box/src/include
SID_FLAGS	:= -iquote $(SRC)/include/synth/sid/residfp -iquote $(SRC)/include/synth/sid/residfp/resample

.PHONY: all
all: $(OUT)/ACRSynth.exe

$(OUT)/ACRSynth.exe: $(CORE_OBJS) $(LIB_OBJS) $(MUNT)/libmt32emu.a
	@mkdir -p $(dir $@)
	@echo "  LINK  $@"
	@$(CXX) -static -mwindows -o $@ $^ -lwinmm -lgdi32
	@x86_64-w64-mingw32-strip $@

# mt32-pi / ACRSynth code (engine wrappers get their engine's include paths)
$(OBJ)/core/src/synth/hammondsynth.o: XFLAGS := $(SB_FLAGS)
$(OBJ)/core/src/synth/dexedsynth.o: XFLAGS := $(DX_FLAGS)
$(OBJ)/core/src/synth/opl3/oplmidi.o $(OBJ)/core/src/synth/opl3synth.o: XFLAGS := $(YM_FLAGS)
$(OBJ)/core/src/synth/minisynth/minisynthcore.o: XFLAGS := $(MS_FLAGS)
$(OBJ)/core/src/synth/open303/open303core.o: XFLAGS := $(O3_FLAGS)
$(OBJ)/core/src/synth/plaits/plaitscore.o $(OBJ)/core/src/synth/physical/physicalcore.o $(OBJ)/core/src/synth/physical/ringspart.o: XFLAGS := $(PL_FLAGS)
$(OBJ)/core/src/synth/jv880/jv880core.o: XFLAGS := $(JV_FLAGS)
$(OBJ)/core/src/synth/epiano/epianocore.o: XFLAGS := -iquote $(EXT)/mda-lv2/src
$(OBJ)/core/src/synth/stk/stkcore.o $(OBJ)/core/src/synth/stk/stkbase.o $(OBJ)/core/src/synth/stk/stkfileread.o: XFLAGS := $(STK_FLAGS)
$(OBJ)/core/src/synth/stk/stkrawwaves.o: XFLAGS := -DSTK_RAWWAVES_DIR=\"$(EXT)/stk/rawwaves/\"
$(OBJ)/core/src/synth/aeolus/aeoluscore.o: XFLAGS := $(AEOLUS_FLAGS)
$(OBJ)/core/src/synth/aeolus/aeolusrankwave.o: XFLAGS := $(AEOLUS_FLAGS) $(AEOLUS_PREFIX)
$(OBJ)/core/src/synth/aeolus/aeolusstops.o: XFLAGS := -DAEOLUS_STOPS_DIR=\"$(EXT)/aeolus/stops/\"
$(OBJ)/core/src/synth/obxd/obxdcore.o: XFLAGS := -isystem $(EXT)/obxd/Source/Engine
$(OBJ)/core/src/synth/piano/pianocore.o: XFLAGS := -iquote $(EXT)/mda-lv2/src
$(OBJ)/core/src/synth/imfcsynth.o $(OBJ)/core/src/synth/imfc/imfccore.o: XFLAGS := $(YM_FLAGS)
$(OBJ)/core/src/synth/imfc/imfcfirmware.o: XFLAGS := -iquote $(EXT)/dosbox-staging/src/hardware/audio
$(addprefix $(OBJ)/core/,$(SC55EMU:.cpp=.o)): XFLAGS := -iquote $(EXT)/Nuked-SC55/src -iquote $(SRC)/include/sc55compat
$(OBJ)/core/src/synth/soundscape/sscapecore.o: XFLAGS := $(SSCAPE_FLAGS)
$(OBJ)/core/src/synth/opl4/opl4core.o $(OBJ)/core/src/synth/opl4synth.o: XFLAGS := $(YM_FLAGS) $(OPL4_FLAGS)
$(OBJ)/core/src/synth/sid/sidcore.o $(addprefix $(OBJ)/core/,$(RESIDFP:.cpp=.o)): XFLAGS := $(SID_FLAGS)
$(OBJ)/core/src/synth/fmchips/fmchipscore.o: XFLAGS := $(YM_FLAGS)
$(OBJ)/core/src/synth/granular/granularcore.o: XFLAGS := $(PL_FLAGS)
$(OBJ)/core/win/hat.o: XFLAGS := $(SB_FLAGS)

$(OBJ)/core/%.o: $(SRC)/%.cpp
	@mkdir -p $(dir $@)
	@echo "  CPP   $*"
	@$(CXX) $(CXXFLAGS) $(XFLAGS) -c -o $@ $<

$(OBJ)/core/src/synth/soundscape/%.o: $(SRC)/src/synth/soundscape/%.c
	@mkdir -p $(dir $@)
	@echo "  CC    soundscape/$*"
	@$(CC) $(CFLAGS) $(SSCAPE_FLAGS) -c -o $@ $<

$(OBJ)/core/src/synth/opl4/%.o: $(SRC)/src/synth/opl4/%.c
	@mkdir -p $(dir $@)
	@echo "  CC    opl4/$*"
	@$(CC) $(CFLAGS) $(OPL4_FLAGS) -c -o $@ $<

# Bristol: -fcommon for the tentative definitions in the bristol headers (as Kernel.mk)
$(OBJ)/core/src/synth/bristol/%.o: $(SRC)/src/synth/bristol/%.c
	@mkdir -p $(dir $@)
	@echo "  CC    bristol/$*"
	@$(CC) $(CFLAGS) -fcommon -c -o $@ $<

$(OBJ)/core/src/synth/amy/amyglue.o: $(SRC)/src/synth/amy/amyglue.c
	@mkdir -p $(dir $@)
	@echo "  CC    amyglue"
	@$(CC) $(CFLAGS) $(AMY_FLAGS) -c -o $@ $<

$(OBJ)/inih/ini.o: $(EXT)/inih/ini.c
	@mkdir -p $(dir $@)
	@$(CC) $(CFLAGS) -c -o $@ $<

# Engine libraries
$(OBJ)/setbfree/%.o: $(EXT)/setBfree/%.c
	@mkdir -p $(dir $@)
	@echo "  CC    setBfree/$*"
	@$(CC) $(CFLAGS) $(SB_FLAGS) -c -o $@ $<

$(OBJ)/dexed/%.o: $(EXT)/Synth_Dexed/src/%.cpp
	@mkdir -p $(dir $@)
	@echo "  CPP   Synth_Dexed/$*"
	@$(CXX) $(CXXFLAGS) $(DX_FLAGS) -c -o $@ $<

$(OBJ)/ymfm/%.o: $(EXT)/ymfm/src/%.cpp
	@mkdir -p $(dir $@)
	@echo "  CPP   ymfm/$*"
	@$(CXX) $(CXXFLAGS) $(YM_FLAGS) -c -o $@ $<

$(OBJ)/minisynth/%.o: $(EXT)/minisynth/src/%.cpp
	@mkdir -p $(dir $@)
	@echo "  CPP   minisynth/$*"
	@$(CXX) $(CXXFLAGS) $(MS_FLAGS) -c -o $@ $<

$(OBJ)/open303/fft4g.o: $(EXT)/open303/Source/DSPCode/fft4g.c
	@mkdir -p $(dir $@)
	@$(CC) $(CFLAGS) -c -o $@ $<

$(OBJ)/open303/%.o: $(EXT)/open303/Source/DSPCode/%.cpp
	@mkdir -p $(dir $@)
	@echo "  CPP   open303/$*"
	@$(CXX) $(CXXFLAGS) $(O3_FLAGS) $(O3_PREFIX) -c -o $@ $<

$(OBJ)/plaits/%.o: $(EXT)/%.cc
	@mkdir -p $(dir $@)
	@echo "  CPP   $*"
	@$(CXX) $(CXXFLAGS) $(PL_FLAGS) -c -o $@ $<

$(OBJ)/amy/%.o: $(EXT)/amy/src/%.c
	@mkdir -p $(dir $@)
	@echo "  CC    amy/$*"
	@$(CC) $(CFLAGS) $(AMY_FLAGS) -c -o $@ $<

$(OBJ)/stk/%.o: $(EXT)/stk/src/%.cpp
	@mkdir -p $(dir $@)
	@echo "  CPP   stk/$*"
	@$(CXX) $(CXXFLAGS) $(STK_FLAGS) -c -o $@ $<

$(OBJ)/aeolus/%.o: $(EXT)/aeolus/source/%.cc
	@mkdir -p $(dir $@)
	@echo "  CPP   aeolus/$*"
	@$(CXX) $(CXXFLAGS) $(AEOLUS_FLAGS) $(AEOLUS_PREFIX) -c -o $@ $<

$(OBJ)/jv880/%.o: $(EXT)/mini-jv880/src/emulator/%.cpp
	@mkdir -p $(dir $@)
	@echo "  CPP   mini-jv880/$*"
	@$(CXX) $(CXXFLAGS) $(JV_FLAGS) -c -o $@ $<

# Header dependencies written by -MMD (missing on the first build)
-include $(CORE_OBJS:.o=.d) $(LIB_OBJS:.o=.d)
