/*
 * bristolhost.c
 *
 * ACRSynth: engine Bristol – host for the Bristol synthesis engine (Nick
 * Copeland, bristol 0.60.11, GPLv3+). Replaces the parts of the bristol daemon
 * that deal with threads, audio/MIDI drivers, sockets and files:
 *
 *	audiothread.c   initBristolAudio(), initPalette(), initMidiVoices(),
 *	                doNoteChanges(), bristolMidiController()
 *	midihandlers.c  buildCurrentTable(), initFrequencyTable(), doPitchWheel(),
 *	                midiPitchWheel(), midiChannelPressure(), midiControl(),
 *	                midiSystem(), findBristolAudio*()
 *	bristolsystem.c the HELLO / INIT_ALGO sequence and a few system requests
 *	bristol.c       alterAllNotes(), the audiomain global
 *	libbristol      bristolmalloc() and friends
 *
 * The functions marked "from <file>" are copies of the upstream code, changes
 * are marked "ACRSynth:". Everything runs in one thread under the engine lock:
 * MIDI events go directly to rbMidiNote() (the jack ringbuffer is a stub that
 * is always empty), parameter messages from the headless GUI (bristolgui.c) go
 * directly to the operators. All memory is allocated in BristolHostInit() and
 * BristolHostCreate().
 *
 * This file is part of ACRSynth (mt32-pi fork), GPLv3+.
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "upstream/bristol.h"

#include "synth/bristol/bristolhost.h"

/* Operators (palette.h) */
extern bristolOP *dcoinit(bristolOP **, int, int, int);
extern bristolOP *envinit(bristolOP **, int, int, int);
extern bristolOP *dcainit(bristolOP **, int, int, int);
extern bristolOP *filterinit(bristolOP **, int, int, int);
extern bristolOP *noiseinit(bristolOP **, int, int, int);
extern bristolOP *prophetdcoinit(bristolOP **, int, int, int);
extern bristolOP *hpfinit(bristolOP **, int, int, int);
extern bristolOP *junodcoinit(bristolOP **, int, int, int);
extern bristolOP *chorusinit(bristolOP **, int, int, int);
extern bristolOP *filter2init(bristolOP **, int, int, int);
extern bristolOP *expdcoinit(bristolOP **, int, int, int);
extern bristolOP *lfoinit(bristolOP **, int, int, int);
extern bristolOP *arpdcoinit(bristolOP **, int, int, int);
extern bristolOP *ringmodinit(bristolOP **, int, int, int);

/* Emulations (palette.h) */
extern int bristolMMInit(audioMain *, Baudio *);
extern int bristolExpInit(audioMain *, Baudio *);
extern int bristolProphetInit(audioMain *, Baudio *);
extern int bristolOBXInit(audioMain *, Baudio *);
extern int bristolJunoInit(audioMain *, Baudio *);
extern int bristolOdysseyInit(audioMain *, Baudio *);

/* Engine code used here */
extern int doAudioOps(audioMain *, float *, float *);
extern void rbMidiNote(audioMain *, bristolMidiMsg *);
extern void allNotesOff(audioMain *, int);
extern void sustainedNotesOff(audioMain *, int);
extern void bristolArpeggiatorInit(Baudio *);

/* Globals of the bristol daemon (bristol.c, midithread.c, bristolmidiapidata.h) */
audioMain audiomain;
bristolMidiHandler bristolMidiRoutines;
tableEntry defaultTable[DEF_TAB_SIZE];
tableEntry gainTable[CONTROLLER_RANGE];

/*
 * ACRSynth: palette of the operators used by the emulations below, indexed as
 * in palette.h (the emulations address them by these numbers).
 */
static const struct {
	int index;
	bristolOP *(*initialise)(bristolOP **, int, int, int);
} hostPalette[] = {
	{B_DCO, dcoinit},
	{B_ENV, envinit},
	{B_DCA, dcainit},
	{B_FILTER, filterinit},
	{B_NOISE, noiseinit},
	{B_PRODCO, prophetdcoinit},
	{B_HPF, hpfinit},
	{B_JUNODCO, junodcoinit},
	{B_CHORUS, chorusinit},
	{B_FILTER2, filter2init},
	{B_EXPDCO, expdcoinit},
	{B_LFO, lfoinit},
	{B_ARPDCO, arpdcoinit},
	{B_RINGMOD, ringmodinit},
};

static int (*const hostAlgos[BristolEmulationCount])(audioMain *, Baudio *) = {
	bristolMMInit,		/* BristolEmulationMini */
	bristolExpInit,		/* BristolEmulationExplorer */
	bristolProphetInit,	/* BristolEmulationProphet */
	bristolOBXInit,		/* BristolEmulationOBX */
	bristolJunoInit,	/* BristolEmulationJuno */
	bristolOdysseyInit,	/* BristolEmulationOdyssey */
};

static Baudio *hostAudio[BristolEmulationCount];
static bristolVoice *hostVoices[BRISTOL_MAXVOICECOUNT];
static int hostSelected = -1;
static float *hostStartbuf;
static unsigned long hostAllocated;

/*
 * Memory: from libbristol/bristolcdefs.c. ACRSynth: calloc() instead of
 * malloc() + bzero(), the total is counted (no allocations after start).
 */
void *
bristolmalloc(int size)
{
	hostAllocated += size;
	return(calloc(1, size));
}

void *
bristolmalloc0(int size)
{
	return(bristolmalloc(size));
}

void
bristolfree(void *mem)
{
	free(mem);
}

void
bristolbzero(void *mem, int count)
{
	memset(mem, 0, count);
}

unsigned long
BristolHostGetAllocatedBytes(void)
{
	return(hostAllocated);
}

/*
 * ACRSynth: the jack ringbuffer only transferred MIDI notes from the MIDI
 * thread to the audio thread. Notes are delivered directly here, the
 * ringbuffer is always empty.
 */
size_t
jack_ringbuffer_read_space(const jack_ringbuffer_t *rb)
{
	return(0);
}

size_t
jack_ringbuffer_write_space(const jack_ringbuffer_t *rb)
{
	return(0);
}

size_t
jack_ringbuffer_read(jack_ringbuffer_t *rb, char *dest, size_t cnt)
{
	return(0);
}

size_t
jack_ringbuffer_write(jack_ringbuffer_t *rb, const char *src, size_t cnt)
{
	return(0);
}

void
jack_ringbuffer_stop(jack_ringbuffer_t *rb)
{
}

void
jack_ringbuffer_reset(jack_ringbuffer_t *rb)
{
}

void
jack_ringbuffer_go(jack_ringbuffer_t *rb)
{
}

/* ACRSynth: no debug output, no MIDI library, no threads */
void
bristolMidiPrint(bristolMidiMsg *msg)
{
}

int
bristolMidiOption(int handle, int option, int value)
{
	return(0);
}

void
midithreadexit(void)
{
}

void
freeBristolAudio(audioMain *audiomain, Baudio *baudio)
{
}

/* from midihandlers.c */
Baudio *
findBristolAudioByChan(Baudio *baudio, int chan)
{
	if (baudio == (Baudio *) NULL)
		return(NULL);

	if ((baudio->midichannel == chan)
		|| (baudio->midichannel == BRISTOL_CHAN_OMNI))
		return(baudio);

	return(findBristolAudioByChan(baudio->next, chan));
}

/* from midihandlers.c */
Baudio *
findBristolAudio(Baudio *baudio, int id, int channel)
{
	if (baudio == (Baudio *) NULL)
		return(NULL);

	if (baudio->sid == id)
		return(baudio);

	return(findBristolAudio(baudio->next, id, channel));
}

/* from midihandlers.c */
int
buildCurrentTable(Baudio *baudio, float gtune)
{
	int i;

	if (gtune > 10)
		return(0);

	if (gtune == 0)
	{
		if (baudio->gtune == 0)
			return(0);
		gtune = baudio->gtune;
	}

	for (i = 0; i < DEF_TAB_SIZE; i++) {
		baudio->ctab[i].step = defaultTable[i].defnote * gtune;
		baudio->ctab[i].freq = defaultTable[i].rate * gtune;
	}

	return(0);
}

/*
 * from midihandlers.c: frequency table (A3 = 220 Hz, steps through the 1024
 * sample wavetables), key gain table and the envelope rate table.
 */
static int
initFrequencyTable(float rate)
{
	static const float octave[12] = {
		220.000, 233.082, 246.942, 261.626, 277.183, 293.665,
		311.127, 329.626, 349.228, 369.994, 391.995, 415.305};
	int i;
	float gain_diff, accum = 1.0;

	/* ACRSynth: the twelve assignments of the original as a loop */
	for (i = 0; i < 12; i++)
	{
		defaultTable[57 + i].rate = octave[i];
		defaultTable[57 + i].defnote = ((float) 1024.0)/(rate / octave[i]);
	}

	for (i = 56; i >= 0; i--)
	{
		defaultTable[i].rate = defaultTable[i + 12].rate / 2;
		defaultTable[i].defnote = defaultTable[i + 12].defnote / 2;
	}

	for (i = 69; i < DEF_TAB_SIZE; i++)
	{
		defaultTable[i].rate = defaultTable[i - 12].rate * 2;
		defaultTable[i].defnote = defaultTable[i - 12].defnote * 2;
	}

	gain_diff = pow((double) 13, ((double) 1)/DEF_TAB_SIZE);

	for (i = 1; i <= DEF_TAB_SIZE; i++)
	{
		defaultTable[i - 1].gain = (accum *= gain_diff);
	}
	gain_diff = pow((double) CONTROLLER_RANGE, ((double) 1)/CONTROLLER_RANGE);
	accum = 1.0;
	gainTable[0].gain = (accum *= gain_diff) / CONTROLLER_RANGE;
	for (i = 1; i < CONTROLLER_RANGE; i++)
	{
		gainTable[i].gain = (accum *= gain_diff) / CONTROLLER_RANGE -
			gainTable[0].gain;
	}
	gainTable[0].gain = gainTable[1].gain;
	gainTable[CONTROLLER_RANGE - 1].gain =
		gainTable[CONTROLLER_RANGE - 2].gain;

	for (i = 1; i < CONTROLLER_RANGE; i++)
		gainTable[i].rate = powf(12.0,
			1.0/(((float) i) * BRISTOL_RAMP_RATE * rate / ((float) C_RANGE_MIN_1)));
	gainTable[0].rate = gainTable[1].rate;

	return(0);
}

/* from audiothread.c */
void
doNoteChanges(bristolVoice *voice)
{
	if (~voice->flags & BRISTOL_KEYDONE)
	{
		if (voice->baudio->microtonalmap[voice->key.key].step > 0.0) {
			voice->dFreq = voice->baudio->microtonalmap[voice->key.key].step;
			voice->dfreq = voice->baudio->microtonalmap[voice->key.key].freq;
		} else if (bristolMidiRoutines.bmr[7].floatmap[voice->key.key] > 0.0) {
			voice->dFreq = bristolMidiRoutines.freq[voice->key.key].step;
			voice->dfreq = bristolMidiRoutines.freq[voice->key.key].freq;
		} else {
			voice->dFreq = voice->baudio->ctab[voice->key.key].step;
			voice->dfreq = voice->baudio->ctab[voice->key.key].freq;
		}

		if (voice->detune != 0.0) {
			voice->dFreq *= voice->detune;
			voice->dfreq *= voice->detune;
		}
	}
}

/* from bristol.c */
void
alterAllNotes(Baudio *baudio)
{
	bristolVoice *voice = audiomain.playlist;

	while (voice != NULL)
	{
		if (voice->baudio == baudio)
			doNoteChanges(voice);

		voice = voice->next;
	}
}

/* from midihandlers.c */
void
doPitchWheel(Baudio *baudio)
{
	float note = 1.0;
	int i;

	if (baudio->pitchwheel >= 0)
	{
		for (i = 0; i < baudio->midi_pitch; i++)
			note *= baudio->note_diff;

		baudio->midi_pitchfreq = 1.0 + (note - 1.0) * baudio->pitchwheel;
	} else {
		for (i = 0; i < baudio->midi_pitch; i++)
			note /= baudio->note_diff;

		baudio->midi_pitchfreq = 1.0 - (note - 1.0) * baudio->pitchwheel;
	}
}

/*
 * from audiothread.c: the bristol RP/NRP (GM-2 registered parameters and the
 * bristol emulation defaults sent by the GUI). ACRSynth: without the MIDI
 * library options and debug requests.
 */
static int
bristolMidiController(Baudio *baudio, int NRP, float value)
{
	int i;

	switch (NRP) {
		case MIDI_RP_PW:
			baudio->midi_pitch = value * 16384.0f;
			doPitchWheel(baudio);
			alterAllNotes(baudio);
			return(0);
		case MIDI_RP_FINETUNE:
			baudio->gtune = 1.0
				+ (baudio->note_diff - 1)
				* (value * 2 - 1);
			buildCurrentTable(baudio, baudio->gtune);
			alterAllNotes(baudio);
			return(0);
		case MIDI_RP_COARSETUNE:
			baudio->finetune = value * 16383.0f;
			return(0);
		case BRISTOL_NRP_VELOCITY:
			/*
			 * ACRSynth: mapVelocityCurve() reduced to the exponential maps,
			 * all the emulations used here default to 520 (quadratic).
			 */
			{
				int v = value * CONTROLLER_RANGE;
				float power = v >= 500 ? (v - 500) / 10.0f : 1.0f;
				float scaler;

				if (power <= 0.0f)
					power = 1.0f;
				scaler = 1 / powf(127, power);
				for (i = 0; i < 128; i++)
					baudio->velocitymap[i] = powf((float) i, power) * scaler;
			}
			return(0);
		case BRISTOL_NRP_DETUNE:
			baudio->detune = value;
			return(0);
		case BRISTOL_NRP_GAIN:
			baudio->gain = value * 64;
			return(0);
		case BRISTOL_NRP_GLIDE:
			baudio->glidemax = value * 30;
			return(0);
		case BRISTOL_NRP_LWF:
			baudio->mixflags &= ~(BRISTOL_LW_FILTER|BRISTOL_LW_FILTER2);
			switch ((int) (value * 16384.0f)) {
				case 1:
					baudio->mixflags |= BRISTOL_LW_FILTER;
					break;
				case 2:
					baudio->mixflags |= BRISTOL_LW_FILTER2;
					break;
				case 3:
					baudio->mixflags |= (BRISTOL_LW_FILTER|BRISTOL_LW_FILTER2);
					break;
			}
			return(0);
		case BRISTOL_NRP_MNL_PREF:
			baudio->notemap.flags &= ~(BRISTOL_MNL_LNP|BRISTOL_MNL_HNP);
			if ((int) (value * CONTROLLER_RANGE) == 1)
				baudio->notemap.flags |= BRISTOL_MNL_LNP;
			else if ((int) (value * CONTROLLER_RANGE) == 2)
				baudio->notemap.flags |= BRISTOL_MNL_HNP;
			baudio->notemap.extreme = -1;
			return(0);
		case BRISTOL_NRP_MNL_TRIG:
			if (value != 0)
				baudio->notemap.flags |= BRISTOL_MNL_TRIG;
			else
				baudio->notemap.flags &= ~BRISTOL_MNL_TRIG;
			return(0);
		case BRISTOL_NRP_MNL_VELOC:
			if (value != 0)
				baudio->notemap.flags |= BRISTOL_MNL_VELOC;
			else
				baudio->notemap.flags &= ~BRISTOL_MNL_VELOC;
			return(0);
		case BRISTOL_NRP_ENABLE_NRP:
			if (value != 0)
				baudio->midiflags |= BRISTOL_MIDI_NRP_ENABLE;
			else
				baudio->midiflags &= ~BRISTOL_MIDI_NRP_ENABLE;
			return(0);
	}

	return(0);
}

/* from audiothread.c: initPalette() with the ACRSynth palette */
static void
initPalette(void)
{
	unsigned int i;

	for (i = 0; i < sizeof(hostPalette) / sizeof(hostPalette[0]); i++)
		audiomain.palette[hostPalette[i].index] =
			hostPalette[i].initialise(
				&audiomain.palette[hostPalette[i].index],
				hostPalette[i].index, audiomain.samplerate,
				audiomain.samplecount);
}

/* from audiothread.c */
static void
initMidiVoices(void)
{
	int i;
	bristolVoice *voice;

	audiomain.playlist = NULL;
	audiomain.playlast = NULL;
	audiomain.freelist = NULL;
	audiomain.freelast = NULL;
	audiomain.newlist = NULL;

	for (i = 0; i < audiomain.voiceCount; i++)
	{
		voice = (bristolVoice *) bristolmalloc0(sizeof(bristolVoice));

		voice->flags = BRISTOL_KEYDONE;
		voice->next = audiomain.freelist;
		voice->last = NULL;
		if (audiomain.freelist == NULL)
			audiomain.freelast = voice;
		else
			audiomain.freelist->last = voice;
		audiomain.freelist = voice;

		voice->index = i;
		hostVoices[i] = voice;
	}
}

int
BristolHostInit(int nSampleRate, int nBlockFrames, int nMaxVoices)
{
	if (audiomain.palette != NULL)
		return(0);

	memset(&audiomain, 0, sizeof(audiomain));
	audiomain.samplerate = nSampleRate;
	audiomain.samplecount = nBlockFrames;
	audiomain.segmentsize = nBlockFrames * sizeof(float);
	audiomain.iosize = audiomain.segmentsize;
	audiomain.voiceCount = nMaxVoices > BRISTOL_MAXVOICECOUNT ?
		BRISTOL_MAXVOICECOUNT : nMaxVoices;
	audiomain.atStatus = BRISTOL_OK;
	audiomain.opCount = BRISTOL_SYNTHCOUNT;

	initFrequencyTable((float) nSampleRate);

	hostStartbuf = (float *) bristolmalloc0(audiomain.iosize);
	audiomain.palette = (bristolOP **)
		bristolmalloc0(sizeof(bristolOP *) * BRISTOL_SYNTHCOUNT);
	if ((hostStartbuf == NULL) || (audiomain.palette == NULL))
		return(-1);

	initPalette();
	audiomain.effects = audiomain.palette;
	initMidiVoices();

	return(0);
}

/*
 * The HELLO request of bristolsystem.c followed by initBristolAudio() of
 * audiothread.c. ACRSynth: no active sensing (the GUI is part of the engine),
 * no microtonal map or MIDI mapping files.
 */
int
BristolHostCreate(int nEmulation, int nVoices)
{
	Baudio *baudio;
	int i, j;

	if ((nEmulation < 0) || (nEmulation >= BristolEmulationCount)
		|| (hostAudio[nEmulation] != NULL))
		return(-1);

	if ((baudio = (Baudio *) bristolmalloc0(sizeof(Baudio))) == NULL)
		return(-1);

	baudio->mixflags = 0;
	baudio->midichannel = 0;
	baudio->samplerate = audiomain.samplerate;
	baudio->samplecount = audiomain.samplecount;
	bristolArpeggiatorInit(baudio);
	baudio->sid = nEmulation + 1;
	baudio->voicecount = nVoices > audiomain.voiceCount ?
		audiomain.voiceCount : nVoices;

	/* initBristolAudio() */
	baudio->leftbuf = (float *) bristolmalloc0(audiomain.segmentsize);
	baudio->rightbuf = (float *) bristolmalloc0(audiomain.segmentsize);

	baudio->glidemax = 5;
	baudio->note_diff = pow((double) 2, (double) 1/12);
	baudio->gain_diff = pow((double) 13, ((double) 1)/DEF_TAB_SIZE);
	baudio->midi_pitch = 2;
	baudio->midi_pitchfreq = 0.0;
	baudio->gtune = 1.0;
	baudio->glide = 0.0;
	baudio->gain = 1.0;
	buildCurrentTable(baudio, 1.0);

	baudio->contcontroller[1] = 0.5;
	baudio->pitchwheel = 0.0;

	hostAlgos[nEmulation](&audiomain, baudio);

	/* Linear velocity until the GUI sends its curve */
	for (i = 0; i < 128; i++)
		baudio->velocitymap[i] = ((float) i) / 127.0f;

	baudio->locals = (char ***)
		bristolmalloc0(sizeof(void *) * BRISTOL_MAXVOICECOUNT);
	baudio->FXlocals = (char ***)
		bristolmalloc0(sizeof(void *) * BRISTOL_MAXVOICECOUNT);

	for (i = 0; i < audiomain.voiceCount; i++)
	{
		bristolOP *op;

		baudio->locals[i] =
			(void *) bristolmalloc0(baudio->soundCount * sizeof(void *));
		baudio->FXlocals[i] =
			(void *) bristolmalloc0(baudio->soundCount * sizeof(void *));

		if ((baudio->effect != NULL) && (baudio->effect[0] != NULL)
			&& (baudio->soundCount != 0))
		{
			op = (audiomain.effects)[(*baudio->effect[0]).index];
			if (op && op->specs)
				baudio->FXlocals[i][0]
					= (char *) bristolmalloc0(op->specs->localsize);
			else
				baudio->FXlocals[i][0] = (char *) bristolmalloc0(256);
		}

		if ((baudio->soundCount > 1)
			&& (baudio->effect != NULL) && (baudio->effect[1] != NULL))
		{
			op = (audiomain.effects)[(*baudio->effect[1]).index];
			baudio->FXlocals[i][1]
				= (char *) bristolmalloc0(op->specs->localsize);
		}

		for (j = 0; j < baudio->soundCount; j++)
		{
			op = (audiomain.palette)[(*baudio->sound[j]).index];
			baudio->locals[i][j]
				= (char *) bristolmalloc0(op->specs->localsize);
		}
	}

	baudio->midi = bristolMidiController;
	baudio->mixflags &= ~BRISTOL_HOLDDOWN;
	baudio->lowkey = 0;
	baudio->highkey = 127;

	hostAudio[nEmulation] = baudio;

	return(0);
}

/*
 * ACRSynth: all voices back to the freelist, as initMidiVoices(). The upstream
 * allNotesOff() marks the voices KEYDONE, but a monophonic emulation with note
 * preference keeps its voice on the playlist and clears KEYDONE again
 * (doAudioOps). The next note then takes another voice, the old one is never
 * freed and after some all notes off requests the emulation is silent.
 */
static void
hostResetVoices(void)
{
	bristolVoice *voice;
	int i;

	audiomain.playlist = audiomain.playlast = NULL;
	audiomain.newlist = audiomain.newlast = NULL;
	audiomain.freelist = audiomain.freelast = NULL;

	/* Voice structures were allocated in one pass, relink them all */
	for (i = 0; i < BristolEmulationCount; i++)
		if (hostAudio[i] != NULL)
		{
			hostAudio[i]->next = hostAudio[i]->last = NULL;
			hostAudio[i]->cvoices = hostAudio[i]->lvoices = 0;
			hostAudio[i]->notemap.count = 0;
			hostAudio[i]->notemap.extreme = -1;
			hostAudio[i]->firstVoice = NULL;
		}

	for (i = 0; i < audiomain.voiceCount; i++)
	{
		voice = hostVoices[i];
		memset(voice, 0, sizeof(bristolVoice));
		voice->flags = BRISTOL_KEYDONE;
		voice->next = audiomain.freelist;
		voice->last = NULL;
		if (audiomain.freelist == NULL)
			audiomain.freelast = voice;
		else
			audiomain.freelist->last = voice;
		audiomain.freelist = voice;
		voice->index = i;
	}
}

/*
 * ACRSynth: only the selected emulation is on the audiolist. All voices are
 * returned to the freelist (they may still point to another emulation).
 */
void
BristolHostSelect(int nEmulation)
{
	if ((nEmulation < 0) || (nEmulation >= BristolEmulationCount)
		|| (hostAudio[nEmulation] == NULL))
		return;

	audiomain.audiolist = hostAudio[nEmulation];
	hostSelected = nEmulation;
	hostResetVoices();
}

int
BristolHostGetSelected(void)
{
	return(hostSelected);
}

void
BristolHostSetVoices(int nEmulation, int nVoices)
{
	if ((nEmulation < 0) || (nEmulation >= BristolEmulationCount)
		|| (hostAudio[nEmulation] == NULL))
		return;

	if (nVoices < 1)
		nVoices = 1;
	if (nVoices > audiomain.voiceCount)
		nVoices = audiomain.voiceCount;
	hostAudio[nEmulation]->voicecount = nVoices;
}

int
BristolHostGetVoices(int nEmulation)
{
	if ((nEmulation < 0) || (nEmulation >= BristolEmulationCount)
		|| (hostAudio[nEmulation] == NULL))
		return(0);
	return(hostAudio[nEmulation]->voicecount);
}

/*
 * from bristolsystem.c: the system requests a GUI sends on operator 127.
 * ACRSynth: only those that change the sound (transpose, hold, key range,
 * unison, all notes off); MIDI channel, debug and forwarding are ignored.
 */
static void
hostSystem(Baudio *baudio, int controller, int flags)
{
	if (controller != 0)
		return;

	switch (flags & BRISTOL_COMMASK)
	{
		case (BRISTOL_TRANSPOSE & BRISTOL_COMMASK):
			baudio->transpose = ((int) (BRISTOL_PARAMMASK & flags)) - 24;
			break;
		case BRISTOL_HOLD:
			if (BRISTOL_PARAMMASK & flags)
				baudio->mixflags |= BRISTOL_KEYHOLD;
			else {
				baudio->mixflags &= ~BRISTOL_KEYHOLD;
				BristolHostAllNotesOff();
			}
			break;
		case BRISTOL_LOWKEY:
			baudio->lowkey = (BRISTOL_PARAMMASK & flags);
			break;
		case BRISTOL_HIGHKEY:
			baudio->highkey = (BRISTOL_PARAMMASK & flags);
			break;
		case BRISTOL_UNISON:
			if ((flags & 0x7f) > 0)
				baudio->mixflags |= BRISTOL_V_UNISON;
			else
				baudio->mixflags &= ~BRISTOL_V_UNISON;
			break;
		case BRISTOL_ALL_NOTES_OFF:
			BristolHostAllNotesOff();
			break;
	}
}

/*
 * from midihandlers.c: midiSystem(), the "SLab" parameter message of the GUI.
 * ACRSynth: sent to the selected emulation, no arpeggiator, LADI or active
 * sense operators.
 */
void
BristolHostParam(int nOperator, int nController, int nValue)
{
	Baudio *baudio = audiomain.audiolist;
	float adjusted;

	if (baudio == NULL)
		return;

	nValue &= C_RANGE_MIN_1;
	adjusted = ((float) nValue) / (CONTROLLER_RANGE - 1);

	if (adjusted > 1.0)
		adjusted = 1.0;
	else if (adjusted < 0)
		adjusted = 0;

	if (nOperator == BRISTOL_SYSTEM)
	{
		hostSystem(baudio, nController, nValue);
		return;
	}

	if (nOperator == BRISTOL_ARPEGGIATOR)
		return;

	if (nOperator < baudio->soundCount) {
		audiomain.palette[baudio->sound[nOperator]->index]->param(
			audiomain.palette[baudio->sound[nOperator]->index],
			baudio->sound[nOperator]->param,
			nController, adjusted);
	} else {
		if (baudio->param != NULL)
			baudio->param(baudio, nOperator, nController, adjusted);
	}
}

/* from midihandlers.c midiControl(): the bristol RP/NRP part */
void
BristolHostNRP(int nNRP, int nValue)
{
	Baudio *baudio = audiomain.audiolist;

	if ((baudio == NULL) || (baudio->midi == NULL))
		return;

	baudio->midi(baudio, nNRP, ((float) (nValue & C_RANGE_MIN_1)) / 16383.0f);
}

static void
hostKey(int command, int nKey, int nVelocity)
{
	bristolMidiMsg msg;

	memset(&msg, 0, sizeof(msg));
	msg.command = command;
	msg.channel = 0;
	msg.params.key.key = nKey & 0x7f;
	msg.params.key.velocity = nVelocity & 0x7f;
	msg.params.key.flags = BRISTOL_KF_RAW;

	rbMidiNote(&audiomain, &msg);
}

void
BristolHostNoteOn(int nKey, int nVelocity)
{
	if (nVelocity == 0)
		hostKey(MIDI_NOTE_OFF, nKey, 64);
	else
		hostKey(MIDI_NOTE_ON, nKey, nVelocity);
}

void
BristolHostNoteOff(int nKey, int nVelocity)
{
	hostKey(MIDI_NOTE_OFF, nKey, nVelocity);
}

/*
 * from midihandlers.c midiControl(): continuous controllers. ACRSynth: no
 * GM-2 value maps (linear), no NRP data entry (BristolHostNRP).
 */
void
BristolHostController(int nController, int nValue)
{
	Baudio *baudio = audiomain.audiolist;

	if ((nController >= MIDI_ALL_SOUNDS_OFF) && (nController <= MIDI_POLY_OFF))
	{
		BristolHostAllNotesOff();
		return;
	}

	if ((nController < 0) || (nController >= MIDI_CONTROLLER_COUNT))
		return;

	if (baudio != NULL)
		baudio->contcontroller[nController] = ((float) nValue) / 127.0;

	if ((nController == BRISTOL_CC_HOLD1) && (nValue == 0))
		sustainedNotesOff(&audiomain, 0);
}

/* from midihandlers.c midiPitchWheel() */
void
BristolHostPitchBend(int nValue)
{
	Baudio *baudio = audiomain.audiolist;

	if (baudio == NULL)
		return;

	baudio->pitchwheel = (((float) nValue) / C_RANGE_MIN_1 - 0.5) * 2;

	if (baudio->gtune == 0)
		baudio->gtune = 1.0;

	doPitchWheel(baudio);

	buildCurrentTable(baudio, baudio->midi_pitchfreq * baudio->gtune);
	alterAllNotes(baudio);
}

/* from midihandlers.c midiChannelPressure() */
void
BristolHostChannelPressure(int nValue)
{
	bristolVoice *voice = audiomain.playlist;
	Baudio *baudio = audiomain.audiolist;

	if (baudio == NULL)
		return;

	baudio->chanPress.pressure = nValue;
	baudio->chanpressure = ((float) baudio->chanPress.pressure)/127.0f;

	for (; voice != NULL; voice = voice->next)
		if (voice->baudio == baudio)
			voice->chanpressure = baudio->chanpressure;
}

/* ACRSynth: all notes off and all voices free (see hostResetVoices()) */
void
BristolHostAllNotesOff(void)
{
	allNotesOff(&audiomain, -1);
	hostResetVoices();
}

void
BristolHostRender(float *pStereo)
{
	doAudioOps(&audiomain, pStereo, hostStartbuf);
}

int
BristolHostGetActiveVoices(void)
{
	bristolVoice *voice;
	int count = 0;

	for (voice = audiomain.playlist; voice != NULL; voice = voice->next)
		if ((~voice->flags & BRISTOL_KEYDONE) && (voice->baudio != NULL))
			count++;

	return(count + (audiomain.newlist != NULL ? 1 : 0));
}
