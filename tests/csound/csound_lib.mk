# Statická knihovna Csound pro host test a kontrolu aarch64 (Windows a kernel Pi
# mají vlastní pravidla ve win/Makefile a Kernel.mk). Seznam zdrojů je v csound.mk.
#   make -f /src/tests/csound/csound_lib.mk -j8 EXT=/work/hammond/external OBJ=/tmp/x \
#        CC=gcc CXX=g++ XFLAGS="-O2" [CXXPREFIX="-include …/csound_prefix.h" (Pi)]
include /src/csound.mk

CS	:= $(EXT)/csound
CSG	:= $(EXT)/csound-cfg
INC	:= $(addprefix -I $(CS)/,$(CSOUND_INCDIRS)) $(addprefix -I $(CSG)/,$(CSOUND_GENINCDIRS))
OBJS	:= $(addprefix $(OBJ)/,$(CSOUND_SRCS:.c=.o) $(CSOUND_CXXSRCS:.cpp=.o)) \
	   $(addprefix $(OBJ)/gen/,$(CSOUND_GENSRCS:.c=.o))

$(OBJ)/libcsound.a: $(OBJS)
	@rm -f $@
	$(AR) rcs $@ $^

$(OBJ)/gen/%.o: $(CSG)/%.c
	@mkdir -p $(dir $@)
	@$(CC) $(XFLAGS) $(CSOUND_DEFS) $(INC) -std=gnu11 -w -c -o $@ $<

$(OBJ)/%.o: $(CS)/%.c
	@mkdir -p $(dir $@)
	@$(CC) $(XFLAGS) $(CSOUND_DEFS) $(INC) -std=gnu11 -w -c -o $@ $<

$(OBJ)/%.o: $(CS)/%.cpp
	@mkdir -p $(dir $@)
	@$(CXX) $(XFLAGS) $(CXXPREFIX) $(CSOUND_DEFS) $(INC) -std=gnu++11 -w -c -o $@ $<
