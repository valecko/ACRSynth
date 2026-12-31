#
# player/Makefile – ACRMidiPlayer: standalone MIDI file player with the General MIDI
# engines of ACRSynth (one engine at a time, UI copied from the ACRComp VGM player).
#
#   PLATFORM=win   (default) MinGW-w64 inside the mt32pi-win Docker image, run by
#                  player/build_player_win.sh; output $(OUT)/ACRMidiPlayer.exe
#   PLATFORM=posix native g++ (Linux): the windowless host tests of tests/midiplayer
#                  (targets core_test, app_test), run by tests/midiplayer/build_player_test.sh.
#                  The SDL2 front end for Linux / retro86 is not written yet.
#
#   SRC = repository root, EXT = engine sources (/work/hammond/external),
#   OBJ = object directory, OUT = output directory,
#   MUNT = Munt build directory (libmt32emu.a for the platform),
#   FSHOME / FLUIDSYNTH = patched FluidSynth sources / build directory (libfluidsynth.a)
#
# The engine sources, object paths ($(OBJ)/core/...) and flags are the same as in
# win/Makefile: with the same OBJ directory the engine objects of the ACRSynth build
# are reused. Keep both files in sync when an engine's file list changes.
# JV880=1 (default) includes the Roland JV-880 engine – a build with it must not be
# distributed (see src/synth/jv880/jv880core.h).
#

PLATFORM	?= win
JV880		?= 1

ifeq ($(PLATFORM),win)
CXX		:= x86_64-w64-mingw32-g++
CC		:= x86_64-w64-mingw32-gcc
STRIP		:= x86_64-w64-mingw32-strip
else
CXX		?= g++
CC		?= gcc
endif

# -MMD -MP: header dependencies (.d next to each object), included at the end
COMMON		:= -O2 -w -MMD -MP -I $(SRC)/win/shim -I $(SRC)/include -I $(EXT)/inih \
		   -I $(MUNT)/include -I $(EXT)/munt/mt32emu/src
CXXFLAGS	:= $(COMMON) -std=gnu++14
CFLAGS		:= $(COMMON) -std=gnu11
ifeq ($(JV880),1)
CXXFLAGS	+= -D ACRSYNTH_JV880
endif

# --- engines (as in win/Makefile) ---------------------------------------------
SC55EMU		:= $(addprefix src/synth/sc55/sc55emu_,mcu.cpp interrupt.cpp opcodes.cpp timer.cpp submcu.cpp pcm.cpp)
SSCAPEEMU	:= $(addprefix src/synth/soundscape/sscapeemu_,m68kcpu.c m68kops.c softfloat.c es5506.c)
OPL4EMU		:= src/synth/opl4/opl4emu_yrw801.c
OPL3CLONES	:= src/synth/opl3/cqm/snd_cqm_nuked.c src/synth/opl3/esfmu/esfm.c src/synth/opl3/esfmu/esfm_registers.c
AWE32EMU	:= src/synth/awe32/emu8k/snd_emu8k.c
GUSEMU		:= src/synth/gus/gf1/gf1.c

ENGINES		:= src/soundfontmanager.cpp src/synth/soundfontsynth.cpp \
		   src/config.cpp src/midimonitor.cpp src/midiplayer.cpp src/rommanager.cpp \
		   src/synth/mt32synth.cpp \
		   src/synth/opl3synth.cpp src/synth/opl3/oplmidi.cpp \
		   src/synth/amysynth.cpp src/synth/amy/amycore.cpp \
		   src/synth/sc55synth.cpp src/synth/sc55/sc55core.cpp $(SC55EMU) \
		   src/synth/soundscapesynth.cpp src/synth/soundscape/sscapecore.cpp \
		   src/synth/opl4synth.cpp src/synth/opl4/opl4core.cpp \
		   src/synth/audiopcisynth.cpp src/synth/audiopci/audiopcicore.cpp src/synth/audiopci/ecwbank.cpp \
		   src/synth/gz70spsynth.cpp src/synth/gz70sp/gz70spcore.cpp src/synth/h8/h8.cpp \
		   src/synth/gz70sp/gt913.cpp src/synth/gz70sp/gt913_sound.cpp \
		   src/synth/xgsynth.cpp src/synth/xg/xgcore.cpp src/synth/xg/xgcpu.cpp src/synth/xg/swp00.cpp \
		   src/synth/h8/h8h.cpp \
		   src/synth/tg100synth.cpp src/synth/tg100/tg100core.cpp src/synth/tg100/tg100cpu.cpp \
		   src/synth/tg100/tg100sound.cpp src/synth/h8500/h8500.cpp src/synth/h8500/h8500periph.cpp \
		   src/synth/sc88synth.cpp src/synth/sc88/sc88core.cpp src/synth/sc88/sc88cpu.cpp \
		   src/synth/sc88/roland_xp.cpp src/synth/sc88/roland_lsp.cpp \
		   src/synth/awe32synth.cpp src/synth/awe32/awe32core.cpp src/synth/awe32/sf2bank.cpp \
		   src/synth/gussynth.cpp src/synth/gus/guscore.cpp src/synth/gus/guspatch.cpp \
		   src/synth/snessynth.cpp src/synth/snes/snesdsp.cpp src/synth/snes/brr.cpp src/synth/snes/snesbank.cpp src/synth/snes/snescore.cpp
ifeq ($(JV880),1)
ENGINES		+= src/synth/jv880synth.cpp src/synth/jv880/jv880core.cpp
endif
ENGINE_OBJS	:= $(addprefix $(OBJ)/core/,$(ENGINES:.cpp=.o)) $(OBJ)/core/src/synth/amy/amyglue.o $(OBJ)/inih/ini.o \
		   $(addprefix $(OBJ)/core/,$(SSCAPEEMU:.c=.o)) $(addprefix $(OBJ)/core/,$(OPL4EMU:.c=.o)) \
		   $(addprefix $(OBJ)/core/,$(OPL3CLONES:.c=.o)) $(addprefix $(OBJ)/core/,$(AWE32EMU:.c=.o)) \
		   $(addprefix $(OBJ)/core/,$(GUSEMU:.c=.o))

# Engine libraries (unchanged sources)
YM_SRCS		:= ymfm_opl ymfm_adpcm ymfm_pcm
AMY_SRCS	:= algorithms amy envelope examples parse filters oscillators pcm interp_partials custom delay \
		   log2_exp2 patches transfer sequencer instrument amy_midi api midi_mappings cv_trigger note_output
JV_SRCS		:= mcu mcu_opcodes pcm lcd
LIB_OBJS	:= $(addprefix $(OBJ)/ymfm/,$(addsuffix .o,$(YM_SRCS))) \
		   $(addprefix $(OBJ)/amy/,$(addsuffix .o,$(AMY_SRCS)))
ifeq ($(JV880),1)
LIB_OBJS	+= $(addprefix $(OBJ)/jv880/,$(addsuffix .o,$(JV_SRCS)))
endif

YM_FLAGS	:= -isystem $(EXT)/ymfm/src
AMY_FLAGS	:= -DAMY_NO_MINIAUDIO -DAMY_HOST_MIDI -DAMY_WAVETABLE -iquote $(EXT)/amy/src
JV_FLAGS	:= -include $(SRC)/include/jv880compat/jv880_prefix.h -iquote $(EXT)/mini-jv880/src
SSCAPE_FLAGS	:= -iquote $(EXT)/86Box/src/sound/musashi -iquote $(EXT)/86Box/src/sound -I $(EXT)/86Box/src/include
OPL4_FLAGS	:= -iquote $(EXT)/86Box/src/sound -I $(EXT)/86Box/src/include
FS_FLAGS	:= -I $(FLUIDSYNTH)/include -I $(FSHOME)/include

# --- the player -----------------------------------------------------------------
# Portable core (no window, no platform calls) and the UI copied from ACRComp
PLAYER_CORE	:= player/enginehost.cpp player/playercore.cpp player/uistubs.cpp
PLAYER_UI	:= player/midiapp.cpp player/acrcomp/core/FileSys.cpp \
		   $(addprefix player/acrcomp/core/osd/,UiCanvas.cpp FileBrowser.cpp OsdMenu.cpp TextViewer.cpp)
PLAYER_FLAGS	:= -std=gnu++17 -Wall -Wextra -Wno-unused-parameter -I $(SRC)/player -I $(SRC)/player/acrcomp $(FS_FLAGS)

ifeq ($(PLATFORM),win)
PLATFORM_SRCS	:= player/main_win.cpp player/acrcomp/platform/win32/Win32Display.cpp
# Win32Display uses SetProcessDPIAware (Vista+); MinGW declares it from this version on
PLAYER_FLAGS	+= -D_WIN32_WINNT=0x0601 -DWINVER=0x0601
else
PLATFORM_SRCS	:=
endif
ifeq ($(PLATFORM),win)
SHIM		:= win/shim/winshim.cpp
else
SHIM		:= player/posix/posixshim.cpp
endif
# Windowless core (engines, MIDI file player, render) and the whole application
CORE_OBJS	:= $(addprefix $(OBJ)/player/,$(PLAYER_CORE:.cpp=.o) $(SHIM:.cpp=.o)) $(ENGINE_OBJS) $(LIB_OBJS)
ALL_OBJS	:= $(addprefix $(OBJ)/player/,$(PLAYER_UI:.cpp=.o) $(PLATFORM_SRCS:.cpp=.o)) $(CORE_OBJS)
LIBS		:= $(MUNT)/libmt32emu.a $(FLUIDSYNTH)/src/libfluidsynth.a

.PHONY: all core_test app_test
ifeq ($(PLATFORM),win)
all: $(OUT)/ACRMidiPlayer.exe
else
all: core_test app_test
endif

$(OUT)/ACRMidiPlayer.exe: $(ALL_OBJS) $(LIBS)
	@mkdir -p $(dir $@)
	@echo "  LINK  $@"
	@$(CXX) -static -mwindows -o $@ $^ -lwinmm -lgdi32 -lshell32 -lws2_32
	@$(STRIP) $@

# Host tests (PLATFORM=posix): the same objects without a window
core_test: $(OUT)/player_core_test
app_test: $(OUT)/player_app_test

$(OUT)/player_core_test: $(OBJ)/player/tests/midiplayer/player_core_test.o $(CORE_OBJS) $(LIBS)
	@mkdir -p $(dir $@)
	@echo "  LINK  $@"
	@$(CXX) -o $@ $^ -lm -lpthread

$(OUT)/player_app_test: $(OBJ)/player/tests/midiplayer/player_app_test.o $(ALL_OBJS) $(LIBS)
	@mkdir -p $(dir $@)
	@echo "  LINK  $@"
	@$(CXX) -o $@ $^ -lm -lpthread

# Player code: own code with warnings, code copied from ACRComp as it is
$(OBJ)/player/%.o: $(SRC)/%.cpp
	@mkdir -p $(dir $@)
	@echo "  CPP   $*"
	@$(CXX) $(filter-out -w,$(CXXFLAGS)) $(PLAYER_FLAGS) $(XFLAGS) -c -o $@ $<

# mt32-pi / ACRSynth code (engine wrappers get their engine's include paths)
$(OBJ)/core/src/synth/opl3/oplmidi.o $(OBJ)/core/src/synth/opl3synth.o: XFLAGS := $(YM_FLAGS)
$(OBJ)/core/src/synth/jv880/jv880core.o: XFLAGS := $(JV_FLAGS)
$(addprefix $(OBJ)/core/,$(SC55EMU:.cpp=.o)): XFLAGS := -iquote $(EXT)/Nuked-SC55/src -iquote $(SRC)/include/sc55compat
$(OBJ)/core/src/synth/soundscape/sscapecore.o: XFLAGS := $(SSCAPE_FLAGS)
$(OBJ)/core/src/synth/opl4/opl4core.o $(OBJ)/core/src/synth/opl4synth.o: XFLAGS := $(YM_FLAGS) $(OPL4_FLAGS)
$(OBJ)/core/src/synth/soundfontsynth.o: XFLAGS := $(FS_FLAGS)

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

$(OBJ)/core/src/synth/opl3/%.o: $(SRC)/src/synth/opl3/%.c
	@mkdir -p $(dir $@)
	@echo "  CC    opl3/$*"
	@$(CC) $(CFLAGS) -w -c -o $@ $<

$(OBJ)/core/src/synth/awe32/%.o: $(SRC)/src/synth/awe32/%.c
	@mkdir -p $(dir $@)
	@echo "  CC    awe32/$*"
	@$(CC) $(CFLAGS) -w -c -o $@ $<

$(OBJ)/core/src/synth/gus/%.o: $(SRC)/src/synth/gus/%.c
	@mkdir -p $(dir $@)
	@echo "  CC    gus/$*"
	@$(CC) $(CFLAGS) -w -c -o $@ $<

$(OBJ)/core/src/synth/amy/amyglue.o: $(SRC)/src/synth/amy/amyglue.c
	@mkdir -p $(dir $@)
	@echo "  CC    amyglue"
	@$(CC) $(CFLAGS) $(AMY_FLAGS) -c -o $@ $<

$(OBJ)/inih/ini.o: $(EXT)/inih/ini.c
	@mkdir -p $(dir $@)
	@$(CC) $(CFLAGS) -c -o $@ $<

# Engine libraries
$(OBJ)/ymfm/%.o: $(EXT)/ymfm/src/%.cpp
	@mkdir -p $(dir $@)
	@echo "  CPP   ymfm/$*"
	@$(CXX) $(CXXFLAGS) $(YM_FLAGS) -c -o $@ $<

$(OBJ)/amy/%.o: $(EXT)/amy/src/%.c
	@mkdir -p $(dir $@)
	@echo "  CC    amy/$*"
	@$(CC) $(CFLAGS) $(AMY_FLAGS) -c -o $@ $<

$(OBJ)/jv880/%.o: $(EXT)/mini-jv880/src/emulator/%.cpp
	@mkdir -p $(dir $@)
	@echo "  CPP   mini-jv880/$*"
	@$(CXX) $(CXXFLAGS) $(JV_FLAGS) -c -o $@ $<

# Header dependencies written by -MMD (missing on the first build)
-include $(ALL_OBJS:.o=.d)
