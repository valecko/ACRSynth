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
			src/controllermap.o \
			src/infoscreen.o \
			src/panel.o \
			src/main.o \
			src/midimonitor.o \
			src/midiparser.o \
			src/midiplayer.o \
			src/mt32pi.o \
			src/net/applemidi.o \
			src/net/ftpdaemon.o \
			src/net/ftpworker.o \
			src/net/udpmidi.o \
			src/pisound.o \
			src/power.o \
			src/rommanager.o \
			src/soundfontmanager.o \
			src/synth/amy/amycore.o \
			src/synth/amy/amyglue.o \
			src/synth/amysynth.o \
			src/synth/dexedsynth.o \
			src/synth/hammondsynth.o \
			src/synth/minisynth/minisynthcore.o \
			src/synth/minisynthsynth.o \
			src/synth/mt32synth.o \
			src/synth/open303/open303core.o \
			src/synth/open303synth.o \
			src/synth/opl3/oplmidi.o \
			src/synth/opl3/cqm/snd_cqm_nuked.o \
			src/synth/opl3/esfmu/esfm.o \
			src/synth/opl3/esfmu/esfm_registers.o \
			src/synth/opl3synth.o \
			src/synth/plaits/plaitscore.o \
			src/synth/plaitssynth.o \
			src/synth/physical/physicalcore.o \
			src/synth/physical/ringspart.o \
			src/synth/physical/warpsvoice.o \
			src/synth/physical/tidesvoice.o \
			src/synth/physicalsynth.o \
			src/synth/epiano/epianocore.o \
			src/synth/epianosynth.o \
			src/synth/stk/stkbase.o \
			src/synth/stk/stkcore.o \
			src/synth/stk/stkfileread.o \
			src/synth/stk/stkrawwaves.o \
			src/synth/stksynth.o \
			src/synth/aeolus/aeoluscore.o \
			src/synth/aeolus/aeolusrankwave.o \
			src/synth/aeolus/aeolusstops.o \
			src/synth/aeolussynth.o \
			src/synth/jx10/jx10core.o \
			src/synth/jx10synth.o \
			src/synth/obxd/obxdcore.o \
			src/synth/obxd/obxdprograms.o \
			src/synth/obxdsynth.o \
			src/synth/piano/pianocore.o \
			src/synth/pianosynth.o \
			src/synth/imfc/imfccore.o \
			src/synth/imfc/imfcfirmware.o \
			src/synth/imfcsynth.o \
			src/synth/sc55/sc55emu_mcu.o \
			src/synth/sc55/sc55emu_interrupt.o \
			src/synth/sc55/sc55emu_opcodes.o \
			src/synth/sc55/sc55emu_timer.o \
			src/synth/sc55/sc55emu_submcu.o \
			src/synth/sc55/sc55emu_pcm.o \
			src/synth/sc55/sc55core.o \
			src/synth/sc55synth.o \
			src/synth/soundscape/sscapeemu_m68kcpu.o \
			src/synth/soundscape/sscapeemu_m68kops.o \
			src/synth/soundscape/sscapeemu_softfloat.o \
			src/synth/soundscape/sscapeemu_es5506.o \
			src/synth/soundscape/sscapecore.o \
			src/synth/soundscapesynth.o \
			src/synth/opl4/opl4emu_yrw801.o \
			src/synth/opl4/opl4core.o \
			src/synth/opl4synth.o \
			src/synth/sid/residfp/Dac.o \
			src/synth/sid/residfp/EnvelopeGenerator.o \
			src/synth/sid/residfp/ExternalFilter.o \
			src/synth/sid/residfp/Filter.o \
			src/synth/sid/residfp/Filter6581.o \
			src/synth/sid/residfp/Filter8580.o \
			src/synth/sid/residfp/FilterModelConfig.o \
			src/synth/sid/residfp/FilterModelConfig6581.o \
			src/synth/sid/residfp/FilterModelConfig8580.o \
			src/synth/sid/residfp/Integrator6581.o \
			src/synth/sid/residfp/Integrator8580.o \
			src/synth/sid/residfp/OpAmp.o \
			src/synth/sid/residfp/SID.o \
			src/synth/sid/residfp/Spline.o \
			src/synth/sid/residfp/State.o \
			src/synth/sid/residfp/WaveformCalculator.o \
			src/synth/sid/residfp/WaveformGenerator.o \
			src/synth/sid/residfp/resample/SincResampler.o \
			src/synth/sid/sidcore.o \
			src/synth/sidsynth.o \
			src/synth/chips/ChipArcade.o \
			src/synth/chips/ChipAy8910.o \
			src/synth/chips/ChipFamicomExp.o \
			src/synth/chips/ChipGbDmg.o \
			src/synth/chips/ChipHandheld.o \
			src/synth/chips/ChipHuC6280.o \
			src/synth/chips/ChipK051649.o \
			src/synth/chips/ChipMsm5232.o \
			src/synth/chips/ChipNesApu.o \
			src/synth/chips/ChipPokey.o \
			src/synth/chips/ChipSaa1099.o \
			src/synth/chips/ChipSn76489.o \
			src/synth/chips/chipscore.o \
			src/synth/chipssynth.o \
			src/synth/theremin/theremincore.o \
			src/synth/thereminsynth.o \
			src/synth/sampler/samplercore.o \
			src/synth/sampler/samplerlibrary.o \
			src/synth/sampler/samplerakai.o \
			src/synth/sampler/sampleremu.o \
			src/synth/samplersynth.o \
			src/synth/audiopci/ecwbank.o \
			src/synth/audiopci/audiopcicore.o \
			src/synth/audiopcisynth.o \
			src/synth/fmchips/fmchipscore.o \
			src/synth/fmchips/fmchipspatches.o \
			src/synth/fmchips/ymf271.o \
			src/synth/fmchipssynth.o \
			src/synth/granular/granularcore.o \
			src/synth/granular/granularwav.o \
			src/synth/granularsynth.o \
			src/synth/vector/vectorcore.o \
			src/synth/vector/vectordata.o \
			src/synth/vectorsynth.o \
			src/synth/faust/faustcore.o \
			src/synth/faust/faustpresets.o \
			src/synth/faust/gen/faust_strings.o \
			src/synth/faust/gen/faust_flute.o \
			src/synth/faust/gen/faust_clarinet.o \
			src/synth/faust/gen/faust_brass.o \
			src/synth/faust/gen/faust_bells.o \
			src/synth/faust/gen/faust_modal.o \
			src/synth/faust/gen/faust_guitar.o \
			src/synth/faust/gen/faust_nylonguitar.o \
			src/synth/faust/gen/faust_harp.o \
			src/synth/faust/gen/faust_reverb.o \
			src/synth/faustsynth.o \
			src/synth/tape/tapecore.o \
			src/synth/tapesynth.o \
			src/synth/bristol/bristolcore.o \
			src/synth/bristol/bristolgui.o \
			src/synth/bristol/bristolhost.o \
			src/synth/bristol/bristolmemories.o \
			src/synth/bristolsynth.o \
			src/synth/tx81z/tx81zcore.o \
			src/synth/tx81z/tx81zvoice.o \
			src/synth/tx81z/tx81zymfm.o \
			src/synth/tx81zsynth.o \
			src/synth/cz101/cz101core.o \
			src/synth/cz101/cz101voice.o \
			src/synth/cz101/upd933.o \
			src/synth/cz101synth.o \
			src/synth/h8/h8.o \
			src/synth/gz70sp/gt913.o \
			src/synth/gz70sp/gt913_sound.o \
			src/synth/gz70sp/gz70spcore.o \
			src/synth/gz70spsynth.o \
			src/synth/h8/h8h.o \
			src/synth/xg/xgcpu.o \
			src/synth/xg/swp00.o \
			src/synth/xg/xgcore.o \
			src/synth/xgsynth.o \
			src/synth/h8500/h8500.o \
			src/synth/h8500/h8500periph.o \
			src/synth/tg100/tg100cpu.o \
			src/synth/tg100/tg100sound.o \
			src/synth/tg100/tg100core.o \
			src/synth/tg100synth.o \
			src/synth/pd/pdcompat.o \
			src/synth/pd/pdcore.o \
			src/synth/pdsynth.o \
			src/synth/combo/combofilter.o \
			src/synth/combo/combomodels.o \
			src/synth/combo/combocore.o \
			src/synth/combosynth.o \
			src/synth/homekeys/homekeyscore.o \
			src/synth/homekeys/homekeysnames.o \
			src/synth/homekeys/homekeysgt913.o \
			src/synth/homekeys/homekeysmatrix.o \
			src/synth/homekeys/hd6301emu.o \
			src/synth/homekeys/homekeyshd6301.o \
			src/synth/homekeys/gew7emu.o \
			src/synth/homekeys/homekeysgew7.o \
			src/synth/homekeyssynth.o \
			src/synth/ensoniq/ensemu_m68kcpu.o \
			src/synth/ensoniq/ensemu_m68kops.o \
			src/synth/ensoniq/esq_es5505.o \
			src/synth/ensoniq/esq_es5510.o \
			src/synth/ensoniq/esq_duart.o \
			src/synth/ensoniq/ensoniqcore.o \
			src/synth/ensoniqsynth.o \
			src/synth/sc88/sc88cpu.o \
			src/synth/sc88/roland_xp.o \
			src/synth/sc88/roland_lsp.o \
			src/synth/sc88/sc88core.o \
			src/synth/sc88synth.o \
			src/synth/guitar/guitarmodels.o \
			src/synth/guitar/guitarcore.o \
			src/synth/guitarsynth.o \
			src/synth/csound/csoundcompat.o \
			src/synth/csound/csoundcore.o \
			src/synth/csoundsynth.o \
			src/synth/awe32/emu8k/snd_emu8k.o \
			src/synth/awe32/sf2bank.o \
			src/synth/awe32/awe32core.o \
			src/synth/awe32synth.o \
			src/synth/gus/gf1/gf1.o \
			src/synth/gus/guspatch.o \
			src/synth/gus/guscore.o \
			src/synth/gussynth.o \
			src/synth/paula/paulachip.o \
			src/synth/paula/modbank.o \
			src/synth/paula/paulacore.o \
			src/synth/paulasynth.o \
			src/synth/linndrum/linndrumaudio.o \
			src/synth/linndrum/linndrumcore.o \
			src/synth/linndrumsynth.o \
			src/synth/dmx/dmxaudio.o \
			src/synth/dmx/dmxcore.o \
			src/synth/dmxsynth.o \
			src/synth/d50/d50core.o \
			src/synth/d50synth.o \
			src/synth/tr707/tr707audio.o \
			src/synth/tr707/tr707core.o \
			src/synth/tr707synth.o \
			src/synth/rz1/rz1audio.o \
			src/synth/rz1/rz1core.o \
			src/synth/rz1synth.o \
			src/synth/mks20/mcu.o \
			src/synth/mks20/sound_chip.o \
			src/synth/mks20/spaced.o \
			src/synth/mks20/mks20core.o \
			src/synth/mks20synth.o \
			src/synth/midiverb/midiverbdsp.o \
			src/synth/midiverb/midiverbcore.o \
			src/synth/midiverbsynth.o \
			src/synth/prophet5/prophet5core.o \
			src/synth/prophet5synth.o \
			src/synth/geonkick/dsp/envelope.o \
			src/synth/geonkick/dsp/oscillator.o \
			src/synth/geonkick/dsp/filter.o \
			src/synth/geonkick/dsp/distortion.o \
			src/synth/geonkick/dsp/gkick_buffer.o \
			src/synth/geonkick/gkick_acrsynth.o \
			src/synth/geonkick/geonkickcore.o \
			src/synth/geonkicksynth.o \
			src/synth/adpcm/adpcmchips.o \
			src/synth/adpcm/adpcmcore.o \
			src/synth/adpcmsynth.o \
			src/synth/demoscene/wavesabre/AllPass.o \
			src/synth/demoscene/wavesabre/AllPassDelay.o \
			src/synth/demoscene/wavesabre/BiquadFilter.o \
			src/synth/demoscene/wavesabre/Cathedral.o \
			src/synth/demoscene/wavesabre/Chamber.o \
			src/synth/demoscene/wavesabre/Comb.o \
			src/synth/demoscene/wavesabre/Crusher.o \
			src/synth/demoscene/wavesabre/DelayBuffer.o \
			src/synth/demoscene/wavesabre/Device.o \
			src/synth/demoscene/wavesabre/Echo.o \
			src/synth/demoscene/wavesabre/Envelope.o \
			src/synth/demoscene/wavesabre/Falcon.o \
			src/synth/demoscene/wavesabre/Helpers.o \
			src/synth/demoscene/wavesabre/Leveller.o \
			src/synth/demoscene/wavesabre/ResampleBuffer.o \
			src/synth/demoscene/wavesabre/Scissor.o \
			src/synth/demoscene/wavesabre/Slaughter.o \
			src/synth/demoscene/wavesabre/Smasher.o \
			src/synth/demoscene/wavesabre/StateVariableFilter.o \
			src/synth/demoscene/wavesabre/SynthDevice.o \
			src/synth/demoscene/wavesabre/Twister.o \
			src/synth/demoscene/tunefish/runtime/runtime.o \
			src/synth/demoscene/tunefish/runtime/random.o \
			src/synth/demoscene/tunefish/runtime/simd.o \
			src/synth/demoscene/tunefish/synth/tf4.o \
			src/synth/demoscene/tunefish/synth/tf4fx.o \
			src/synth/demoscene/demoscenecore.o \
			src/synth/demoscenesynth.o \
			src/synth/speech/chipsp0256.o \
			src/synth/speech/chipvotrax.o \
			src/synth/speech/chiptms5220.o \
			src/synth/speech/chipmea8000.o \
			src/synth/speech/speechphonemes.o \
			src/synth/speech/speechcore.o \
			src/synth/speechsynth.o \
			src/synth/snes/snesdsp.o \
			src/synth/snes/brr.o \
			src/synth/snes/snesbank.o \
			src/synth/snes/snescore.o \
			src/synth/snessynth.o \
			src/synth/m1/picofacem1/m1_engine/m1_engine.o \
			src/synth/m1/picofacem1/m1_engine/m1_fx.o \
			src/synth/m1/m1rom.o \
			src/synth/m1/m1core.o \
			src/synth/m1synth.o \
			src/synth/prophetvs/picofacevs/provs_engine.o \
			src/synth/prophetvs/prophetvscore.o \
			src/synth/prophetvssynth.o \
			src/synth/jvpico/picofacejv/jv_engine/jv_engine.o \
			src/synth/jvpico/jvpicocore.o \
			src/synth/jvpicosynth.o \
			src/synth/juno60/picofacej6/juno/juno.o \
			src/synth/juno60/picofacej6/juno/juno_fx.o \
			src/synth/juno60/picofacej6/juno/juno_params.o \
			src/synth/juno60/picofacej6/juno/juno_presets.o \
			src/synth/juno60synth.o \
			src/synth/refacedx/picofacedx/presets.o \
			src/synth/refacedx/refacedxcore.o \
			src/synth/refacedxsynth.o \
			src/synth/refacecp/picofacecp/src/mdaEPiano.o \
			src/synth/refacecpsynth.o \
			src/synth/obx/picofaceob/src/OB_Engine.o \
			src/synth/obxpicosynth.o \
			src/synth/refaceycsynth.o \
			src/synth/mellotron/picofacemt/src/engine.o \
			src/synth/mellotron/picofacemt/src/mello_click.o \
			src/synth/mellotronsynth.o \
			src/synth/rd/picofacerd/src/rd_new_engine.o \
			src/synth/rd/picofacerd/src/rd_effects.o \
			src/synth/rdpicodata.o \
			src/synth/rdpicosynth.o \
			src/synth/minimoog/picofacemd/src/moog.o \
			src/synth/minimoog/picofacemd/src/moog_fx.o \
			src/synth/minimoog/picofacemd/src/moog_params.o \
			src/synth/minimoog/picofacemd/src/moog_presets.o \
			src/synth/minimoog/picofacemd/src/moog_voice.o \
			src/synth/minimoogsynth.o \
			src/synth/solina/picofacesm/solina/solina.o \
			src/synth/solina/picofacesm/solina/solina_ensemble.o \
			src/synth/solina/picofacesm/solina/solina_keyboard.o \
			src/synth/solina/picofacesm/solina/solina_phaser.o \
			src/synth/solina/picofacesm/solina/solina_registers.o \
			src/synth/solina/solinacore.o \
			src/synth/solinasynth.o \
			src/synth/picosynth.o \
			src/synth/picoinstruments.o \
			src/synth/soundfontsynth.o \
			src/zoneallocator.o

EXTRACLEAN	+=	src/*.d src/*.o \
			src/control/*.d src/control/*.o \
			src/lcd/*.d src/lcd/*.o \
			src/lcd/drivers/*.d src/lcd/drivers/*.o \
			src/net/*.d src/net/*.o \
			src/synth/*.d src/synth/*.o \
			src/synth/opl3/*.d src/synth/opl3/*.o \
			src/synth/opl3/cqm/*.d src/synth/opl3/cqm/*.o \
			src/synth/opl3/esfmu/*.d src/synth/opl3/esfmu/*.o \
			src/synth/minisynth/*.d src/synth/minisynth/*.o \
			src/synth/open303/*.d src/synth/open303/*.o \
			src/synth/plaits/*.d src/synth/plaits/*.o \
			src/synth/physical/*.d src/synth/physical/*.o \
			src/synth/epiano/*.d src/synth/epiano/*.o \
			src/synth/stk/*.d src/synth/stk/*.o \
			src/synth/aeolus/*.d src/synth/aeolus/*.o \
			src/synth/jx10/*.d src/synth/jx10/*.o \
			src/synth/obxd/*.d src/synth/obxd/*.o \
			src/synth/piano/*.d src/synth/piano/*.o \
			src/synth/imfc/*.d src/synth/imfc/*.o \
			src/synth/sc55/*.d src/synth/sc55/*.o \
			src/synth/soundscape/*.d src/synth/soundscape/*.o \
			src/synth/opl4/*.d src/synth/opl4/*.o \
			src/synth/sid/*.d src/synth/sid/*.o \
			src/synth/sid/residfp/*.d src/synth/sid/residfp/*.o \
			src/synth/sid/residfp/resample/*.d src/synth/sid/residfp/resample/*.o \
			src/synth/chips/*.d src/synth/chips/*.o \
			src/synth/theremin/*.d src/synth/theremin/*.o \
			src/synth/sampler/*.d src/synth/sampler/*.o \
			src/synth/audiopci/*.d src/synth/audiopci/*.o \
			src/synth/fmchips/*.d src/synth/fmchips/*.o \
			src/synth/granular/*.d src/synth/granular/*.o \
			src/synth/vector/*.d src/synth/vector/*.o \
			src/synth/faust/*.d src/synth/faust/*.o \
			src/synth/faust/gen/*.d src/synth/faust/gen/*.o \
			src/synth/tape/*.d src/synth/tape/*.o \
			src/synth/bristol/*.d src/synth/bristol/*.o \
			src/synth/tx81z/*.d src/synth/tx81z/*.o \
			src/synth/cz101/*.d src/synth/cz101/*.o \
			src/synth/gz70sp/*.d src/synth/gz70sp/*.o \
			src/synth/h8/*.d src/synth/h8/*.o \
			src/synth/xg/*.d src/synth/xg/*.o \
			src/synth/h8500/*.d src/synth/h8500/*.o \
			src/synth/tg100/*.d src/synth/tg100/*.o \
			src/synth/pd/*.d src/synth/pd/*.o \
			src/synth/combo/*.d src/synth/combo/*.o \
			src/synth/homekeys/*.d src/synth/homekeys/*.o \
			src/synth/ensoniq/*.d src/synth/ensoniq/*.o \
			src/synth/sc88/*.d src/synth/sc88/*.o \
			src/synth/guitar/*.d src/synth/guitar/*.o \
			src/synth/csound/*.d src/synth/csound/*.o \
			src/synth/awe32/*.d src/synth/awe32/*.o \
			src/synth/awe32/emu8k/*.d src/synth/awe32/emu8k/*.o \
			src/synth/gus/*.d src/synth/gus/*.o \
			src/synth/gus/gf1/*.d src/synth/gus/gf1/*.o \
			src/synth/paula/*.d src/synth/paula/*.o \
			src/synth/linndrum/*.d src/synth/linndrum/*.o \
			src/synth/dmx/*.d src/synth/dmx/*.o \
			src/synth/d50/*.d src/synth/d50/*.o \
			src/synth/tr707/*.d src/synth/tr707/*.o \
			src/synth/rz1/*.d src/synth/rz1/*.o \
			src/synth/mks20/*.d src/synth/mks20/*.o \
			src/synth/midiverb/*.d src/synth/midiverb/*.o \
			src/synth/prophet5/*.d src/synth/prophet5/*.o \
			src/synth/geonkick/*.d src/synth/geonkick/*.o \
			src/synth/geonkick/dsp/*.d src/synth/geonkick/dsp/*.o \
			src/synth/adpcm/*.d src/synth/adpcm/*.o \
			src/synth/demoscene/*.d src/synth/demoscene/*.o \
			src/synth/demoscene/wavesabre/*.d src/synth/demoscene/wavesabre/*.o \
			src/synth/demoscene/tunefish/runtime/*.d src/synth/demoscene/tunefish/runtime/*.o \
			src/synth/demoscene/tunefish/synth/*.d src/synth/demoscene/tunefish/synth/*.o \
			src/synth/speech/*.d src/synth/speech/*.o \
			src/synth/snes/*.d src/synth/snes/*.o \
			src/synth/m1/*.d src/synth/m1/*.o \
			src/synth/m1/picofacem1/m1_engine/*.d src/synth/m1/picofacem1/m1_engine/*.o \
			src/synth/prophetvs/*.d src/synth/prophetvs/*.o \
			src/synth/prophetvs/picofacevs/*.d src/synth/prophetvs/picofacevs/*.o \
			src/synth/jvpico/*.d src/synth/jvpico/*.o \
			src/synth/jvpico/picofacejv/jv_engine/*.d src/synth/jvpico/picofacejv/jv_engine/*.o \
			src/synth/juno60/picofacej6/juno/*.d src/synth/juno60/picofacej6/juno/*.o \
			src/synth/refacedx/*.d src/synth/refacedx/*.o \
			src/synth/refacedx/picofacedx/*.d src/synth/refacedx/picofacedx/*.o \
			src/synth/refacecp/picofacecp/src/*.d src/synth/refacecp/picofacecp/src/*.o \
			src/synth/obx/picofaceob/src/*.d src/synth/obx/picofaceob/src/*.o \
			src/synth/mellotron/picofacemt/src/*.d src/synth/mellotron/picofacemt/src/*.o \
			src/synth/rd/picofacerd/src/*.d src/synth/rd/picofacerd/src/*.o \
			src/synth/minimoog/picofacemd/src/*.d src/synth/minimoog/picofacemd/src/*.o \
			src/synth/bristol/upstream/*.d src/synth/bristol/upstream/*.o \
			src/synth/amy/*.d src/synth/amy/*.o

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
# ymfm (Yamaha FM chip emulation): the OPL family for the OPL3 engine (ymfm_opl.cpp
# also contains the Y8950/YMF278B, which pull in the ADPCM/PCM units), the OPM
# family (YM2164) for the IMFC engine and the OPN family with its SSG (YM2612,
# YM2203, YM2608) for the FM Chips engine and the YM2164 (OPP) for the TX81Z engine.
# The YM2414 (OPZ) of the TX81Z engine is compiled by src/synth/tx81z/tx81zymfm.cpp
# (includes ymfm_opz.cpp with a fixed-frequency fix), not here.
#
YMFM_SRCS	:=	ymfm_opl.cpp ymfm_adpcm.cpp ymfm_pcm.cpp ymfm_opm.cpp ymfm_opn.cpp ymfm_ssg.cpp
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

#
# Open303 (TB-303 engine), unchanged sources. Like MiniSynth, its directory is only
# added with -iquote for the files that need it (generic header names).
#
OPEN303DSP	:=	$(OPEN303HOME)/Source/DSPCode
OPEN303_CPP_OBJS	:=	$(patsubst %.cpp,%.o,$(wildcard $(OPEN303DSP)/rosic_*.cpp)) $(OPEN303DSP)/GlobalFunctions.o
OPEN303_C_OBJS	:=	$(OPEN303DSP)/fft4g.o
OBJS		+=	$(OPEN303_CPP_OBJS) $(OPEN303_C_OBJS)
EXTRACLEAN	+=	$(OPEN303DSP)/*.d $(OPEN303DSP)/*.o

#
# Plaits (Mutable Instruments macro-oscillator) and stmlib, unchanged sources.
# Built with -DTEST: portable C instead of Cortex-M assembly, factory FM banks
# instead of the module's flash user data. Include roots ("plaits/...",
# "stmlib/...") are only added with -iquote for the files that need them.
#
PLAITS_OBJS	:=	$(patsubst %.cc,%.o,$(wildcard $(EURORACKHOME)/plaits/dsp/*.cc $(EURORACKHOME)/plaits/dsp/*/*.cc)) \
			$(EURORACKHOME)/plaits/resources.o \
			$(STMLIBHOME)/dsp/units.o $(STMLIBHOME)/utils/random.o
OBJS		+=	$(PLAITS_OBJS)
EXTRACLEAN	+=	$(PLAITS_OBJS) $(PLAITS_OBJS:.o=.d)

# Elements, Rings, Warps and Tides 2 (Mutable Instruments) for the Physical engine:
# same eurorack repository and stmlib objects as Plaits, same flags
PHYSICAL_OBJS	:=	$(patsubst %.cc,%.o,$(wildcard $(EURORACKHOME)/elements/dsp/*.cc $(EURORACKHOME)/rings/dsp/*.cc \
			$(EURORACKHOME)/warps/dsp/*.cc)) \
			$(EURORACKHOME)/elements/resources.o $(EURORACKHOME)/rings/resources.o $(EURORACKHOME)/warps/resources.o \
			$(EURORACKHOME)/tides2/poly_slope_generator.o $(EURORACKHOME)/tides2/resources.o
OBJS		+=	$(PHYSICAL_OBJS)
EXTRACLEAN	+=	$(PHYSICAL_OBJS) $(PHYSICAL_OBJS:.o=.d)

# Beads (Mutable Instruments) for the Granular engine: only the DSP blocks the engine
# uses (the rest of beads/dsp is header-only), same stmlib objects and flags as Plaits
BEADS_OBJS	:=	$(EURORACKHOME)/beads/dsp/trigger_generator.o $(EURORACKHOME)/beads/dsp/mu_law.o \
			$(EURORACKHOME)/beads/resources.o
OBJS		+=	$(BEADS_OBJS)
EXTRACLEAN	+=	$(BEADS_OBJS) $(BEADS_OBJS:.o=.d)

# Plaits / stmlib use the .cc extension, for which Circle's Rules.mk has no rule
# (make would fall back to its built-in rule and the host compiler); same as %.cpp
%.o: %.cc
	@echo "  CPP   $@"
	@$(CPP) $(CPPFLAGS) -c -o $@ $<

%.d: %.cc
	@$(CPP) $(CPPFLAGS) -M -MG -MT $*.o -MT $@ -MF $@ $<

#
# AMY (Juno-6 / DX7 / drums synthesizer library, C), unchanged sources.
# Built without audio/MIDI device layers (src/synth/amy/amyglue.c provides the host
# platform functions); its directory only via -iquote for the files that need it.
#
AMY_SRCS	:=	algorithms amy envelope examples parse filters oscillators pcm interp_partials \
			custom delay log2_exp2 patches transfer sequencer instrument amy_midi api \
			midi_mappings cv_trigger note_output
AMY_OBJS	:=	$(addprefix $(AMYHOME)/src/,$(addsuffix .o,$(AMY_SRCS)))
OBJS		+=	$(AMY_OBJS)
EXTRACLEAN	+=	$(AMY_OBJS) $(AMY_OBJS:.o=.d)

#
# Pure Data (libpd 0.16.1 + pure-data 0.56-5, BSD-3-Clause), engine 37 Pd: unchanged
# Pd core and libpd wrapper (file list in libpd.mk, docker/fetch_libpd.sh). POSIX
# functions missing in Circle newlib (sockets, threads, glob, ...) are stubbed by
# src/synth/pd/pdcompat.c; include/pdcompat must come before the newlib headers
# (pthread.h), so these objects have their own rule below Rules.mk.
#
include libpd.mk
LIBPD_OBJS	:=	$(addprefix $(LIBPDHOME)/,$(LIBPD_SRCS:.c=.o))
OBJS		+=	$(LIBPD_OBJS)
EXTRACLEAN	+=	$(LIBPD_OBJS) $(LIBPD_OBJS:.o=.d)

#
# Csound 7.0.0 (LGPL-2.1-or-later), engine 43 Csound: unchanged static library without
# plugins (file list in csound.mk, docker/fetch_csound.sh; the parser is generated once
# in the mt32pi-win image, which has flex and bison). Linked into one object where only
# the API (csound*) stays global: Csound has global names like reverb that clash with
# setBfree. POSIX functions missing in newlib: src/synth/csound/csoundcompat.c; C99
# math in std:: for the C++ opcodes: include/csoundcompat/csound_prefix.h.
#
include csound.mk
CSOUND_C_OBJS	:=	$(addprefix $(CSOUNDHOME)/,$(CSOUND_SRCS:.c=.o)) \
			$(addprefix $(CSOUNDGEN)/,$(CSOUND_GENSRCS:.c=.o))
CSOUND_CPP_OBJS	:=	$(addprefix $(CSOUNDHOME)/,$(CSOUND_CXXSRCS:.cpp=.o))
OBJS		+=	$(CSOUNDHOME)/acrsynth-csound.o
EXTRACLEAN	+=	$(CSOUND_C_OBJS) $(CSOUND_C_OBJS:.o=.d) $(CSOUND_CPP_OBJS) $(CSOUND_CPP_OBJS:.o=.d) \
			$(CSOUNDHOME)/acrsynth-csound*.o

#
# STK (Synthesis ToolKit in C++), unchanged sources: only the classes used by the
# STK engine instruments. Stk.cpp and FileRead.cpp are replaced by
# src/synth/stk/stkbase.cpp (no exceptions) and stkfileread.cpp (embedded
# rawwaves); STK headers have generic names (Filter.h, Delay.h, ...), so the
# include directory is only added with -iquote for the files that need it.
#
STK_SRCS	:=	ADSR BandedWG BeeThree BiQuad BlowBotl Bowed Clarinet DelayA DelayL Envelope FM FMVoices 			FileLoop FileWvIn Fir Flute FormSwep HevyMetl Mandolin Modal ModalBar Moog Noise OnePole OneZero 			PercFlut Phonemes PoleZero Rhodey Sampler Saxofony Shakers SineWave Sitar StifKarp TubeBell Twang 			TwoZero Wurley
STK_OBJS	:=	$(addprefix $(STKHOME)/src/,$(addsuffix .o,$(STK_SRCS)))
OBJS		+=	$(STK_OBJS)
EXTRACLEAN	+=	$(STK_OBJS) $(STK_OBJS:.o=.d)

#
# Aeolus (pipe organ synthesis), unchanged sources: stop model, divisions, spatial
# section and reverb. rankwave.cc is replaced by src/synth/aeolus/aeolusrankwave.cpp
# (faster generation of the pipe waves); model, audio and the user interfaces
# (threads, JACK / ALSA, X11) are replaced by src/synth/aeolus/aeoluscore.cpp.
#
AEOLUS_SRCS	:=	addsynth asection division exp2ap reverb rngen scales
AEOLUS_OBJS	:=	$(addprefix $(AEOLUSHOME)/source/,$(addsuffix .o,$(AEOLUS_SRCS)))
OBJS		+=	$(AEOLUS_OBJS)
EXTRACLEAN	+=	$(AEOLUS_OBJS) $(AEOLUS_OBJS:.o=.d)

#
# Bristol (Nick Copeland, bristol-0.60.11, GPLv3+): copy of the engine operators,
# emulation algorithms and brighton GUI files of six emulations in
# src/synth/bristol/upstream (small patches marked "ACRSynth:"); threads, drivers,
# sockets and files are replaced by src/synth/bristol/bristolhost.c / bristolgui.c.
#
BRISTOL_UPSTREAM_OBJS	:=	$(patsubst %.c,%.o,$(wildcard src/synth/bristol/upstream/*.c))
OBJS		+=	$(BRISTOL_UPSTREAM_OBJS)

# Roland JV-880 objects (optional, see the JV880 block below Rules.mk for the licence note)
ifeq ($(strip $(JV880)),1)
JV880_EMU_OBJS	:=	$(addprefix $(MINIJV880HOME)/src/emulator/,mcu.o mcu_opcodes.o pcm.o lcd.o)
OBJS		+=	$(JV880_EMU_OBJS) src/synth/jv880/jv880core.o src/synth/jv880synth.o
endif

include $(CIRCLEHOME)/Rules.mk

CFLAGS		+=	-Werror -Wextra -Wno-unused-parameter

CFLAGS		+=	-I "$(NEWLIBDIR)/include" \
			-I $(STDDEF_INCPATH) \
			-I $(CIRCLESTDLIBHOME)/include \
			-I include \
			-I .

# ACRSynth: libcirclenewlib before libc, so fcntl (used by Pd and Csound) comes from Circle's
# io.o and not from libc's sysfcntl.o (both would be linked: multiple definition)
LIBS 		:=	$(NEWLIBDIR)/lib/libcirclenewlib.a \
			$(CIRCLE_STDLIB_LIBS) \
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

#
# Roland JV-880 (Mini-JV880 emulator, Nuked-SC55 licence: no sale / no commercial
# use, NOT GPL-compatible). Only built on request: make JV880=1 (local builds); a
# kernel built with it must not be distributed. See synth/jv880/jv880core.h.
#
ifeq ($(strip $(JV880)),1)
DEFINE		+=	-D ACRSYNTH_JV880
EXTRACLEAN	+=	$(JV880_EMU_OBJS) $(JV880_EMU_OBJS:.o=.d) src/synth/jv880/*.d src/synth/jv880/*.o
JV880_FLAGS	:=	-iquote $(MINIJV880HOME)/src
$(JV880_EMU_OBJS) $(JV880_EMU_OBJS:.o=.d): CFLAGS += -w $(JV880_FLAGS)
$(JV880_EMU_OBJS) $(JV880_EMU_OBJS:.o=.d) src/synth/jv880/jv880core.o src/synth/jv880/jv880core.d: CPPFLAGS += -include include/jv880compat/jv880_prefix.h
# the emulator headers use "pcm_t pcm = {0};" (partial initialiser)
src/synth/jv880/jv880core.o src/synth/jv880/jv880core.d: CFLAGS += $(JV880_FLAGS) -Wno-missing-field-initializers
endif

# Synth_Dexed sources (see above) are third-party code: no warnings for them
$(DEXED_OBJS): CFLAGS += -w
$(YMFM_OBJS): CFLAGS += -w
# MKS-20: librdpiano (HD63701 + SA chip) and SpaceD are third-party code; mcu.h uses
# "PAIR x = {0,0};" (partial initialiser), included by the own core
src/synth/mks20/mcu.o src/synth/mks20/sound_chip.o src/synth/mks20/spaced.o: CFLAGS += -w
src/synth/mks20/mks20core.o src/synth/mks20/mks20core.d: CFLAGS += -Wno-missing-field-initializers
# M1: engine PicoFaceM1 (third-party code, include root "m1_engine/...")
M1_ENGINE_OBJS	:=	src/synth/m1/picofacem1/m1_engine/m1_engine.o src/synth/m1/picofacem1/m1_engine/m1_fx.o
M1_OBJS		:=	$(M1_ENGINE_OBJS) src/synth/m1/m1rom.o src/synth/m1/m1core.o src/synth/m1synth.o
$(M1_ENGINE_OBJS) $(M1_ENGINE_OBJS:.o=.d): CFLAGS += -w
$(M1_OBJS) $(M1_OBJS:.o=.d): CPPFLAGS += -I src/synth/m1/picofacem1
# Prophet VS: engine PicoFaceVS (third-party code, C++17, include root "provs/..."); the own
# core includes its headers as system headers, the synth wrapper stays C++14
PROPHETVS_ENGINE_OBJS	:=	src/synth/prophetvs/picofacevs/provs_engine.o
$(PROPHETVS_ENGINE_OBJS) $(PROPHETVS_ENGINE_OBJS:.o=.d): CFLAGS += -w
$(PROPHETVS_ENGINE_OBJS) $(PROPHETVS_ENGINE_OBJS:.o=.d) src/synth/prophetvs/prophetvscore.o src/synth/prophetvs/prophetvscore.d: CPPFLAGS += -std=gnu++17 -isystem src/synth/prophetvs/picofacevs
# JV-880 (Pico): engine PicoFaceJV (third-party code, include root "jv_engine/...")
JVPICO_ENGINE_OBJS	:=	src/synth/jvpico/picofacejv/jv_engine/jv_engine.o
$(JVPICO_ENGINE_OBJS) $(JVPICO_ENGINE_OBJS:.o=.d): CFLAGS += -w
$(JVPICO_ENGINE_OBJS) $(JVPICO_ENGINE_OBJS:.o=.d) src/synth/jvpico/jvpicocore.o src/synth/jvpico/jvpicocore.d: CPPFLAGS += -I src/synth/jvpico/picofacejv
# Juno-60 (Pico): engine PicoFaceJ6 (third-party code, C++17, include root "juno/...")
JUNO60_ENGINE_OBJS	:=	$(addprefix src/synth/juno60/picofacej6/juno/,juno.o juno_fx.o juno_params.o juno_presets.o)
$(JUNO60_ENGINE_OBJS) $(JUNO60_ENGINE_OBJS:.o=.d): CFLAGS += -w
$(JUNO60_ENGINE_OBJS) $(JUNO60_ENGINE_OBJS:.o=.d) src/synth/juno60synth.o src/synth/juno60synth.d: CPPFLAGS += -std=gnu++17 -I src/synth/juno60/picofacej6
# reface DX (Pico): engine PicoFaceDX (third-party header-only code, C++17, include root
# "dx_engine/..."); presets.cpp = factory voice table. -fbuiltin: its lookup tables are
# constexpr over powf / expf, which -ffreestanding would not fold at compile time
REFACEDX_OBJS	:=	src/synth/refacedx/picofacedx/presets.o src/synth/refacedx/refacedxcore.o
$(REFACEDX_OBJS) $(REFACEDX_OBJS:.o=.d): CPPFLAGS += -std=gnu++17 -fbuiltin -isystem src/synth/refacedx/picofacedx
src/synth/refacedx/picofacedx/presets.o: CFLAGS += -w
# reface CP (Pico): engine PicoFaceCP (third-party code, C++17); Rd I samples = mda-lv2
# mdaEPianoData.h (-idirafter: mda-lv2 has its own mdaEPiano.h)
REFACECP_INCLUDES	:=	-I src/synth/refacecp/picofacecp/include -I src/synth/refacecp/picofacecp/effects
src/synth/refacecp/picofacecp/src/mdaEPiano.o src/synth/refacecp/picofacecp/src/mdaEPiano.d: CFLAGS += -w
src/synth/refacecp/picofacecp/src/mdaEPiano.o src/synth/refacecp/picofacecp/src/mdaEPiano.d: CPPFLAGS += -std=gnu++17 $(REFACECP_INCLUDES) -idirafter $(MDALV2HOME)/src
src/synth/refacecpsynth.o src/synth/refacecpsynth.d: CPPFLAGS += -std=gnu++17 $(REFACECP_INCLUDES)
# OB-X (Pico): engine PicoFaceOB (port of OB-Xf, third-party code, C++17, namespace picofaceob)
src/synth/obx/picofaceob/src/OB_Engine.o src/synth/obx/picofaceob/src/OB_Engine.d: CFLAGS += -w
src/synth/obx/picofaceob/src/OB_Engine.o src/synth/obx/picofaceob/src/OB_Engine.d src/synth/obxpicosynth.o src/synth/obxpicosynth.d: CPPFLAGS += -std=gnu++17 -I src/synth/obx/picofaceob/include
# Mellotron (Pico): engine PicoFaceMT (third-party code, C++17); tapes read from tape/ at run time
MELLOTRON_OBJS	:=	src/synth/mellotron/picofacemt/src/engine.o src/synth/mellotron/picofacemt/src/mello_click.o
$(MELLOTRON_OBJS) $(MELLOTRON_OBJS:.o=.d): CFLAGS += -w
$(MELLOTRON_OBJS) $(MELLOTRON_OBJS:.o=.d) src/synth/mellotronsynth.o src/synth/mellotronsynth.d: CPPFLAGS += -std=gnu++17 -I src/synth/mellotron/picofacemt/include
# RD (Pico): engine PicoFaceRD (third-party code, C++17); data built at run time from the MKS-20 ROMs
RDPICO_DIR	:=	src/synth/rd/picofacerd
RDPICO_OBJS	:=	$(RDPICO_DIR)/src/rd_new_engine.o $(RDPICO_DIR)/src/rd_effects.o
$(RDPICO_OBJS) $(RDPICO_OBJS:.o=.d): CFLAGS += -w
$(RDPICO_OBJS) $(RDPICO_OBJS:.o=.d): CPPFLAGS += -std=gnu++17 -I $(RDPICO_DIR)/include -I $(RDPICO_DIR)/include/rd_engine -I $(RDPICO_DIR)/effects
src/synth/rdpicosynth.o src/synth/rdpicosynth.d: CPPFLAGS += -std=gnu++17 -isystem $(RDPICO_DIR)/include -isystem $(RDPICO_DIR)/include/rd_engine
# Minimoog (Pico): engine PicoFaceMD (third-party code, C++17), host build switch with 64-frame blocks
MOOG_DIR	:=	src/synth/minimoog/picofacemd
MOOG_OBJS	:=	$(addprefix $(MOOG_DIR)/src/,moog.o moog_fx.o moog_params.o moog_presets.o moog_voice.o)
MOOG_FLAGS	:=	-std=gnu++17 -I $(MOOG_DIR)/include -DMOOG_HOST_BUILD -DSAMPLES_PER_BUFFER=64
$(MOOG_OBJS) $(MOOG_OBJS:.o=.d): CFLAGS += -w
$(MOOG_OBJS) $(MOOG_OBJS:.o=.d) src/synth/minimoogsynth.o src/synth/minimoogsynth.d: CPPFLAGS += $(MOOG_FLAGS)
# reface YC (Pico): header-only engine PicoFaceYC (third-party code, C++17 inline variables)
src/synth/refaceycsynth.o src/synth/refaceycsynth.d: CPPFLAGS += -std=gnu++17 -isystem src/synth/refaceyc/picofaceyc/include -isystem src/synth/refaceyc/picofaceyc/include/yc_engine -isystem src/synth/refaceyc/picofaceyc/effects
# Solina: DSP PicoFaceSM (third-party code, include root "solina/...", host build
# switch instead of the Pico audio subsystem)
SOLINA_DSP_OBJS	:=	$(addprefix src/synth/solina/picofacesm/solina/,solina.o solina_ensemble.o solina_keyboard.o solina_phaser.o solina_registers.o)
SOLINA_OBJS	:=	$(SOLINA_DSP_OBJS) src/synth/solina/solinacore.o
$(SOLINA_DSP_OBJS) $(SOLINA_DSP_OBJS:.o=.d): CFLAGS += -w
$(SOLINA_OBJS) $(SOLINA_OBJS:.o=.d): CPPFLAGS += -I src/synth/solina/picofacesm -DSOLINA_HOST_BUILD -DSAMPLES_PER_BUFFER=64
# OPL3 clones (variants of the OPL3 engine): Nuked CQM and ESFMu, LGPL-2.1+ C cores
# copied from 86Box (tests/opl3/extract_86box_fm.py), compiled without warnings
OPL3_CLONE_OBJS	:=	src/synth/opl3/cqm/snd_cqm_nuked.o src/synth/opl3/esfmu/esfm.o src/synth/opl3/esfmu/esfm_registers.o
$(OPL3_CLONE_OBJS) $(OPL3_CLONE_OBJS:.o=.d): CFLAGS += -w
src/synth/tx81z/tx81zymfm.o src/synth/tx81z/tx81zymfm.d: CFLAGS += -w
# XG: swp00.cpp is a mechanical port of MAME (tests/xg/port_swp00.py)
src/synth/xg/swp00.o src/synth/xg/swp00.d: CFLAGS += -Wno-sign-compare
# TG100, SC-88: h8500.hxx is generated by the MAME script h8500make.py (tests/tg100/gen_hxx.sh)
src/synth/h8500/h8500.o src/synth/h8500/h8500.d: CFLAGS += -Wno-sign-compare
# Pd: include/pdcompat first (its pthread.h adds the declarations missing in newlib)
LIBPD_FLAGS	:=	$(LIBPD_DEFS) -I $(LIBPDHOME)/pure-data/src -I $(LIBPDHOME)/libpd_wrapper
$(LIBPD_OBJS): %.o: %.c
	@echo "  CC    $@"
	@$(CC) -I include/pdcompat $(CFLAGS) $(LIBPD_FLAGS) -w -std=gnu99 -c -o $@ $<
src/synth/pd/pdcompat.o: src/synth/pd/pdcompat.c
	@echo "  CC    $@"
	@$(CC) -I include/pdcompat $(CFLAGS) -std=gnu99 -c -o $@ $<
# Circle generates the .d files with its generic rule (CFLAGS only): give them the same flags
$(LIBPD_OBJS:.o=.d): CFLAGS += -I include/pdcompat $(LIBPD_FLAGS) -w -std=gnu99
src/synth/pd/pdcompat.d: CFLAGS += -I include/pdcompat -std=gnu99
src/synth/pd/pdcore.o src/synth/pd/pdcore.d: CPPFLAGS += -isystem $(LIBPDHOME)/pure-data/src -isystem $(LIBPDHOME)/libpd_wrapper
# Csound: own flags (CSOUND_DEFS), library objects linked and localized into one object
CSOUND_FLAGS	:=	$(CSOUND_DEFS) $(addprefix -I $(CSOUNDHOME)/,$(CSOUND_INCDIRS)) \
			$(addprefix -I $(CSOUNDGEN)/,$(CSOUND_GENINCDIRS))
$(CSOUND_C_OBJS): %.o: %.c
	@echo "  CC    $@"
	@$(CC) $(CFLAGS) $(CSOUND_FLAGS) -w -std=gnu11 -c -o $@ $<
$(CSOUND_CPP_OBJS): %.o: %.cpp
	@echo "  CPP   $@"
	@$(CPP) $(CPPFLAGS) -include include/csoundcompat/csound_prefix.h $(CSOUND_FLAGS) -w -std=gnu++11 -c -o $@ $<
$(CSOUNDHOME)/acrsynth-csound.o: $(CSOUND_C_OBJS) $(CSOUND_CPP_OBJS)
	@echo "  LD    $@"
	@$(LD) -r -o $(CSOUNDHOME)/acrsynth-csound-all.o $^
	@$(PREFIX)objcopy -w --keep-global-symbol='csound*' $(CSOUNDHOME)/acrsynth-csound-all.o $@
src/synth/csound/csoundcore.o src/synth/csound/csoundcore.d: CPPFLAGS += -isystem $(CSOUNDHOME)/include -isystem $(CSOUNDGEN)/include
$(MINISYNTH_OBJS) $(PROPERTIES_OBJS): CFLAGS += -w
src/synth/minisynth/minisynthcore.o src/synth/minisynth/minisynthcore.d: CFLAGS += -iquote $(MINISYNTHHOME)/src
# Open303 was written for MSVC: force-include <cstring>/<climits> for its C++ sources.
# Its EXPOFDBL macro type-puns a double, so strict aliasing is off for all Open303 code.
$(OPEN303_C_OBJS): CFLAGS += -w
$(OPEN303_CPP_OBJS) $(OPEN303_CPP_OBJS:.o=.d): CFLAGS += -w -fno-strict-aliasing
$(OPEN303_CPP_OBJS) $(OPEN303_CPP_OBJS:.o=.d): CPPFLAGS += -include include/open303compat/open303_prefix.h
src/synth/open303/open303core.o src/synth/open303/open303core.d: CFLAGS += -iquote $(OPEN303DSP) -fno-strict-aliasing
PLAITS_FLAGS	:=	-DTEST -iquote $(EURORACKHOME) -iquote $(dir $(STMLIBHOME))
$(PLAITS_OBJS) $(PLAITS_OBJS:.o=.d): CFLAGS += -w $(PLAITS_FLAGS)
$(PLAITS_OBJS) $(PLAITS_OBJS:.o=.d): CPPFLAGS += -include include/plaitscompat/plaits_prefix.h
# stmlib STATIC_ASSERT expands to unused local typedefs in Plaits headers
src/synth/plaits/plaitscore.o src/synth/plaits/plaitscore.d: CFLAGS += $(PLAITS_FLAGS) -Wno-unused-local-typedefs
src/synth/plaits/plaitscore.o src/synth/plaits/plaitscore.d: CPPFLAGS += -include include/plaitscompat/plaits_prefix.h
$(PHYSICAL_OBJS) $(PHYSICAL_OBJS:.o=.d): CFLAGS += -w $(PLAITS_FLAGS)
$(PHYSICAL_OBJS) $(PHYSICAL_OBJS:.o=.d): CPPFLAGS += -include include/plaitscompat/plaits_prefix.h
PHYSICAL_CORE	:=	src/synth/physical/physicalcore.o src/synth/physical/physicalcore.d \
			src/synth/physical/ringspart.o src/synth/physical/ringspart.d \
			src/synth/physical/warpsvoice.o src/synth/physical/warpsvoice.d \
			src/synth/physical/tidesvoice.o src/synth/physical/tidesvoice.d
$(PHYSICAL_CORE): CFLAGS += $(PLAITS_FLAGS) -Wno-unused-local-typedefs
$(PHYSICAL_CORE): CPPFLAGS += -include include/plaitscompat/plaits_prefix.h
$(BEADS_OBJS) $(BEADS_OBJS:.o=.d): CFLAGS += -w $(PLAITS_FLAGS)
$(BEADS_OBJS) $(BEADS_OBJS:.o=.d): CPPFLAGS += -include include/plaitscompat/plaits_prefix.h
GRANULAR_CORE	:=	src/synth/granular/granularcore.o src/synth/granular/granularcore.d
$(GRANULAR_CORE): CFLAGS += $(PLAITS_FLAGS)
$(GRANULAR_CORE): CPPFLAGS += -include include/plaitscompat/plaits_prefix.h
# D-50: PicoFaceD5 (header-only) needs C++17; its headers are third-party (-isystem, no warnings)
src/synth/d50/d50core.o src/synth/d50/d50core.d: CPPFLAGS += -std=gnu++17 -isystem src/synth/d50/picofaced5
# Bristol: third-party sources without warnings; their headers contain tentative
# definitions shared between files (-fcommon, GCC >= 10 defaults to -fno-common)
$(BRISTOL_UPSTREAM_OBJS) $(BRISTOL_UPSTREAM_OBJS:.o=.d): CFLAGS += -w -fcommon
# mda ePiano sample data (mda-lv2/src/mdaEPianoData.h, only included by epianocore.cpp)
src/synth/epiano/epianocore.o src/synth/epiano/epianocore.d: CFLAGS += -iquote $(MDALV2HOME)/src
# STK: third-party sources without warnings; our STK files see the STK headers
STK_CORE	:=	src/synth/stk/stkbase.o src/synth/stk/stkcore.o src/synth/stk/stkfileread.o
$(STK_OBJS) $(STK_OBJS:.o=.d): CFLAGS += -w -iquote $(STKHOME)/include
$(STK_CORE) $(STK_CORE:.o=.d): CFLAGS += -iquote $(STKHOME)/include
$(STK_OBJS) $(STK_OBJS:.o=.d) $(STK_CORE) $(STK_CORE:.o=.d): CPPFLAGS += -include include/stkcompat/stk_prefix.h
# stkbase.cpp is a copy of STK Stk.cpp (third-party style, unused parameters)
src/synth/stk/stkbase.o src/synth/stk/stkbase.d: CFLAGS += -w
# Rawwaves embedded with .incbin (path given to the assembler)
src/synth/stk/stkrawwaves.o src/synth/stk/stkrawwaves.d: CFLAGS += -DSTK_RAWWAVES_DIR=\"$(STKHOME)/rawwaves/\"
# Aeolus: third-party sources (and the rankwave.cc copy) without warnings, with
# <endian.h> and the prefix (M_PI, fixed random seed); aeoluscore.cpp sees the
# Aeolus headers; stop files embedded with .incbin (path given to the assembler)
AEOLUS_THIRDPARTY	:=	$(AEOLUS_OBJS) src/synth/aeolus/aeolusrankwave.o
$(AEOLUS_THIRDPARTY) $(AEOLUS_THIRDPARTY:.o=.d): CFLAGS += -w -I include/aeoluscompat -iquote $(AEOLUSHOME)/source
$(AEOLUS_THIRDPARTY) $(AEOLUS_THIRDPARTY:.o=.d): CPPFLAGS += -include include/aeoluscompat/aeolus_prefix.h
src/synth/aeolus/aeoluscore.o src/synth/aeolus/aeoluscore.d: CFLAGS += -I include/aeoluscompat -iquote $(AEOLUSHOME)/source
src/synth/aeolus/aeolusstops.o src/synth/aeolus/aeolusstops.d: CFLAGS += -DAEOLUS_STOPS_DIR=\"$(AEOLUSHOME)/stops/\"
# OB-Xd: the engine is header-only and only obxdcore.cpp includes it. Its directory
# goes in as a system directory for that file alone: generic header names (Filter.h,
# Lfo.h ...), global enum / macro names, and no -Wextra warnings for third-party code.
src/synth/obxd/obxdcore.o src/synth/obxd/obxdcore.d: CFLAGS += -isystem $(OBXDHOME)/Source/Engine
# Piano: unchanged sample data mdaPianoData.h from mda-lv2, only for pianocore.o
src/synth/piano/pianocore.o src/synth/piano/pianocore.d: CFLAGS += -iquote $(MDALV2HOME)/src
# IMFC: the firmware port from DOSBox Staging is third-party code with its own macros
# and type names (own translation unit, -w); imfc_rom.c (preset configurations and
# voice banks) is included unchanged from the clone, only by imfcfirmware.o
src/synth/imfc/imfcfirmware.o src/synth/imfc/imfcfirmware.d: CFLAGS += -w -iquote $(DOSBOXHOME)/src/hardware/audio
# SC-55: unchanged Nuked-SC55 sources (GPL-2.0-or-later) included inside namespace
# NukedSC55 by the sc55emu_*.cpp wrappers (global emulator state, generic names such as
# mcu, pcm, rom1 – no clash with Mini-JV880); SDL stand-ins in include/sc55compat
SC55EMU_OBJS	:=	$(addprefix src/synth/sc55/sc55emu_,mcu.o interrupt.o opcodes.o timer.o submcu.o pcm.o)
$(SC55EMU_OBJS) $(SC55EMU_OBJS:.o=.d): CFLAGS += -w -iquote $(NUKEDSC55HOME)/src -iquote include/sc55compat
# SoundScape: unchanged 86Box sources (Musashi 68000, ES5506 OTTO) compiled by the
# sscapeemu_*.c wrappers (third-party code: -w); sscapecore.cpp (board emulation adapted
# from 86Box snd_sscape.c) needs their headers. Musashi state is global (one instance).
SSCAPE_FLAGS	:=	-iquote $(B86HOME)/src/sound/musashi -iquote $(B86HOME)/src/sound -I $(B86HOME)/src/include
SSCAPEEMU_OBJS	:=	$(addprefix src/synth/soundscape/sscapeemu_,m68kcpu.o m68kops.o softfloat.o es5506.o)
$(SSCAPEEMU_OBJS) $(SSCAPEEMU_OBJS:.o=.d): CFLAGS += -w $(SSCAPE_FLAGS)
src/synth/soundscape/sscapecore.o src/synth/soundscape/sscapecore.d: CFLAGS += $(SSCAPE_FLAGS)
# Ensoniq: second copy of the 86Box Musashi, symbols renamed to ens_* (ensm68k_config.h),
# so it does not clash with SoundScape; softfloat is shared with SoundScape
ENSEMU_OBJS	:=	$(addprefix src/synth/ensoniq/ensemu_,m68kcpu.o m68kops.o)
$(ENSEMU_OBJS) $(ENSEMU_OBJS:.o=.d): CFLAGS += -w $(SSCAPE_FLAGS)
src/synth/ensoniq/ensoniqcore.o src/synth/ensoniq/ensoniqcore.d: CFLAGS += $(SSCAPE_FLAGS) -iquote src/synth/ensoniq
# OPL4: YRW801 tables of 86Box (midi_opl4_yrw801.c) compiled unchanged by the
# opl4emu_yrw801.c wrapper (-w); opl4core.cpp (GM player ported from midi_opl4.c)
# needs yrw801.h and 86box/opl4_defines.h; the chip is ymfm (global -isystem)
OPL4_FLAGS	:=	-iquote $(B86HOME)/src/sound -I $(B86HOME)/src/include
src/synth/opl4/opl4emu_yrw801.o src/synth/opl4/opl4emu_yrw801.d: CFLAGS += -w $(OPL4_FLAGS)
src/synth/opl4/opl4core.o src/synth/opl4/opl4core.d: CFLAGS += $(OPL4_FLAGS)
# AWE32: EMU8000 of 86Box (snd_emu8k.c, taken code with one ACRSynth patch) -w
src/synth/awe32/emu8k/snd_emu8k.o src/synth/awe32/emu8k/snd_emu8k.d: CFLAGS += -w
# GUS: GF1 of 86Box (gf1.c extracted from snd_gus.c, taken code with ACRSynth patches) -w
src/synth/gus/gf1/gf1.o src/synth/gus/gf1/gf1.d: CFLAGS += -w
# Geonkick: DSP of Geonkick 3.9.3 (src/synth/geonkick/dsp, taken C code with
# ACRSynth patches: no threads, glibc rand_r range, bezier without pow) -w
GEONKICK_DSP_OBJS :=	$(filter src/synth/geonkick/dsp/%,$(OBJS))
$(GEONKICK_DSP_OBJS) $(GEONKICK_DSP_OBJS:.o=.d): CFLAGS += -w
# Demoscene: WaveSabre (MIT) and Tunefish 4 (GPL-3.0+), taken C++ code with
# ACRSynth patches (voice stealing, scalar SIMD, no MXCSR / clock) -w;
# WaveSabre includes its headers as <WaveSabreCore/...>
DEMOSCENE_TAKEN_OBJS :=	$(filter src/synth/demoscene/wavesabre/% src/synth/demoscene/tunefish/%,$(OBJS))
$(DEMOSCENE_TAKEN_OBJS) $(DEMOSCENE_TAKEN_OBJS:.o=.d): CFLAGS += -w
$(DEMOSCENE_TAKEN_OBJS) $(DEMOSCENE_TAKEN_OBJS:.o=.d): CPPFLAGS += -I src/synth/demoscene/wavesabre
# SNES: S-DSP of blargg snes_spc 0.9.0 (SPC_DSP.cpp, taken code without changes) -w
src/synth/snes/snesdsp.o src/synth/snes/snesdsp.d: CFLAGS += -w
# SID: reSIDfp (libresidfp 1.3.0) copied into src/synth/sid/residfp (headers in
# include/synth/sid/residfp, siddefs-fp.h without threads / exceptions);
# third-party code: -w. sidcore.cpp (MIDI layer) needs the same include paths.
# sid_prefix.h: Circle macros WEAK / likely vs. reSIDfp, std::log1p (-ffreestanding)
# (checked by tests/sid/check_aarch64.sh)
SID_FLAGS	:=	-iquote include/synth/sid/residfp -iquote include/synth/sid/residfp/resample
RESIDFP_OBJS	:=	$(filter src/synth/sid/residfp/%,$(OBJS))
$(RESIDFP_OBJS) $(RESIDFP_OBJS:.o=.d): CFLAGS += -w $(SID_FLAGS)
src/synth/sid/sidcore.o src/synth/sid/sidcore.d: CFLAGS += $(SID_FLAGS)
$(RESIDFP_OBJS) $(RESIDFP_OBJS:.o=.d) src/synth/sid/sidcore.o src/synth/sid/sidcore.d: CPPFLAGS += -include include/sidcompat/sid_prefix.h
AMY_FLAGS	:=	-DAMY_NO_MINIAUDIO -DAMY_HOST_MIDI -DAMY_WAVETABLE -iquote $(AMYHOME)/src
$(AMY_OBJS) $(AMY_OBJS:.o=.d) src/synth/amy/amyglue.o src/synth/amy/amyglue.d: CFLAGS += -w $(AMY_FLAGS)

#
# Generate version string from git tag
#
VERSION=$(shell git describe --tags --dirty --always 2>/dev/null)
ifneq ($(VERSION),)
DEFINE		+=	-D MT32_PI_VERSION=\"$(VERSION)\"
endif
