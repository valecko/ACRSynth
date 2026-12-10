/*
 * bristolgui.c
 *
 * ACRSynth: engine Bristol – headless brighton. The unchanged GUI files of the
 * emulations (brightonMini.c, brightonProphet.c, ...) translate the panel
 * controls and the memories (presets) into engine parameters: their init
 * routine builds the dispatch table, the panel callback converts a control
 * value and sends it to the engine. This file provides the parts of libbrighton
 * and of brightonRoutines.c / libbristolmidi they use, without windows, sockets
 * or files:
 *
 *	findSynth(), initConnection()      one guiSynth per emulation
 *	bristolMidiSendMsg/NRP/RP()        directly to bristolhost.c
 *	loadMemory()                       from brightonRoutines.c, the memories
 *	                                   are compiled in (bristolmemories.c)
 *	brightonParamChange()              value handling of the rotary, scale and
 *	                                   button devices (libbrighton), then the
 *	                                   panel callback
 *	displayText(), brightonPut(), ...  no-ops
 *
 * Copied code is marked "from <file>", changes "ACRSynth:".
 *
 * This file is part of ACRSynth (mt32-pi fork), GPLv3+.
 */

#include <stdlib.h>
#include <string.h>

#include "upstream/brighton.h"
#include "upstream/brightonMini.h"
#include "upstream/brightoninternals.h"
#include "upstream/brightonKeys.h"

#include "synth/bristol/bristolhost.h"
#include "synth/bristol/bristolmemories.h"

/* libbrighton device types (brightonDevtable.h) */
#define DEV_ROTARY		0
#define DEV_SCALE		1
#define DEV_BUTTON		2
#define DEV_DISPLAY		3
#define DEV_PIC			4
#define DEV_VUMETER		6
#define DEV_LEDBLOCK	8
#define DEV_LEVER		10

extern brightonApp miniApp, explorerApp, prophetApp, obxApp, junoApp,
	odysseyApp;

static brightonApp *const guiApps[BristolEmulationCount] = {
	&miniApp,		/* BristolEmulationMini */
	&explorerApp,	/* BristolEmulationExplorer */
	&prophetApp,	/* BristolEmulationProphet */
	&obxApp,		/* BristolEmulationOBX */
	&junoApp,		/* BristolEmulationJuno */
	&odysseyApp,	/* BristolEmulationOdyssey */
};

guimain global;

static guiSynth guiSynths[BristolEmulationCount];
static guiSynth *guiCurrent;
static brightonWindow *guiWindow;

/* Keyboard and mod wheel panels: only their sizes matter (KEY_COUNT...) */
brightonLocations keys[KEY_COUNT_5OCTAVE];
brightonLocations keysprofile[KEY_COUNT_5OCTAVE];
brightonLocations keysprofile2[KEY_COUNT_5OCTAVE];
brightonLocations keys3octave[KEY_COUNT_3OCTAVE];
brightonLocations mods[2];

void *
brightonmalloc(size_t size)
{
	extern void *bristolmalloc(int);

	return(bristolmalloc((int) size));
}

void
brightonfree(void *mem)
{
	free(mem);
}

guiSynth *
findSynth(guiSynth *synth, brightonWindow *win)
{
	return(guiCurrent);
}

int
initConnection(guimain *global, guiSynth *synth)
{
	return(synth->sid);
}

/*
 * from libbristolmidi interface.c. ACRSynth: the operator/controller/value
 * message goes directly to the selected emulation of the engine.
 */
int
bristolMidiSendMsg(int handle, int channel, int operator, int controller,
	int value)
{
	if ((value > C_RANGE_MIN_1) || (value < 0))
		value &= C_RANGE_MIN_1;

	/* Key and pitch events of the GUI keyboard are not used */
	if ((operator == BRISTOL_EVENT_PITCH) || (operator == BRISTOL_EVENT_KEYON)
		|| (operator == BRISTOL_EVENT_KEYOFF))
		return(0);

	BristolHostParam(operator, controller, value);
	return(0);
}

int
bristolMidiSendNRP(int handle, int channel, int nrp, int value)
{
	BristolHostNRP(nrp, value);
	return(0);
}

int
bristolMidiSendRP(int handle, int channel, int nrp, int value)
{
	BristolHostNRP(nrp, value);
	return(0);
}

int
bristolMidiSendControlMsg(int handle, int channel, int ctrl, int value)
{
	return(0);
}

/* ACRSynth: no displays, bitmaps, memory saving or keyboard panels */
int
displayText(guiSynth *synth, char *text, int value, int index)
{
	return(0);
}

int
brightonPut(brightonWindow *bwin, char *image, int x, int y, int w, int h)
{
	return(0);
}

int
saveMemory(guiSynth *synth, char *algo, char *name, int location, int skip)
{
	return(0);
}

int
destroySynth(brightonWindow *win)
{
	return(0);
}

int
keyCallback(brightonWindow *win, int panel, int index, float value)
{
	return(0);
}

int
modCallback(brightonWindow *win, int panel, int index, float value)
{
	return(0);
}

static brightonCallback
guiCallback(brightonResource *res, int index)
{
	if (res->devlocn[index].callback)
		return(res->devlocn[index].callback);
	return(res->callback);
}

/* Rounding of a stepped device (to != 1) as considercallback() in libbrighton */
static float
guiStep(float value)
{
	if ((value - ((int) value)) > 0.5)
		return((float) ((int) value) + 1);
	return((float) ((int) value));
}

/*
 * from libbrighton brightonDevice.c / brightonRotary.c / brightonScale.c /
 * brightonButton.c / brightonLever.c: a BRIGHTON_PARAMCHANGE event sets the
 * device value and calls the panel callback with the device value.
 */
int
brightonParamChange(brightonWindow *bwin, int panel, int index,
	brightonEvent *event)
{
	brightonApp *app;
	brightonResource *res;
	brightonLocations *loc;
	brightonCallback callback;
	float value, to;

	if ((guiCurrent == NULL) || ((app = guiCurrent->resources) == NULL))
		return(-1);

	if ((index < 0) || (panel < 0) || (panel >= app->nresources))
		return(-1);

	if ((event->type == BRIGHTON_EXPOSE) || (event->type == BRIGHTON_LINK)
		|| (event->type == BRIGHTON_UNLINK))
		return(0);

	res = &app->resources[panel];
	if ((index >= res->ndevices) || (res->devlocn == NULL))
		return(-1);

	loc = &res->devlocn[index];
	if ((callback = guiCallback(res, index)) == NULL)
		return(0);

	to = loc->to;
	value = event->value;

	switch (loc->device) {
		case DEV_ROTARY:
			value = value / to;
			if (value < 0)
				value = 0;
			if (to != 1.0)
				value = guiStep(value * to) / to;
			callback(guiWindow, panel, index, value * to);
			break;
		case DEV_SCALE:
		case DEV_LEVER:
			if (loc->flags & BRIGHTON_REVERSE)
				value = value / to;
			else if (to != 1.0)
				value = (to - value) / to;
			else
				value = 1.0 - value;
			if (value > 1.0)
				value = 1.0;
			else if (value < 0)
				value = 0;
			value = (loc->flags & BRIGHTON_REVERSE) ? value : 1.0 - value;
			if (to != 1.0)
				value = guiStep(value * to);
			callback(guiWindow, panel, index, value);
			break;
		case DEV_BUTTON:
			if ((loc->flags & BRIGHTON_CHECKBUTTON) == 0)
				callback(guiWindow, panel, index, value);
			break;
		case DEV_DISPLAY:
		case DEV_PIC:
		case DEV_VUMETER:
		case DEV_LEDBLOCK:
			break;
		default:
			callback(guiWindow, panel, index, value);
			break;
	}

	return(0);
}

static const TBristolMemory *
guiFindMemory(const char *algo, int location)
{
	int i;

	for (i = 0; i < BristolMemoryCount; i++)
		if ((BristolMemories[i].nLocation == location)
			&& (strcmp(BristolMemories[i].pAlgo, algo) == 0))
			return(&BristolMemories[i]);
	return(NULL);
}

/*
 * from brightonRoutines.c. ACRSynth: the memory comes from the compiled in
 * table instead of $BRISTOL/memory/<algo>/<algo><location>.mem, no sequencer
 * memories.
 */
int
loadMemory(guiSynth *synth, char *algo, char *name, int location,
	int active, int skip, int flags)
{
	brightonEvent event;
	int i, panel = 0, index = 0;
	const TBristolMemory *mem;

	memset(&event, 0, sizeof(brightonEvent));

	if (active == 0)
		active = synth->mem.active;

	synth->lmem = synth->cmem;
	synth->cmem = location;

	location += synth->mbi;

	if (location >= 0)
	{
		if ((mem = guiFindMemory(algo, location)) == NULL)
			return(-1);

		if (flags & BRISTOL_STAT)
			return(0);

		snprintf(&synth->mem.algo[0], sizeof(synth->mem.algo), "%s", algo);
		snprintf(&synth->mem.name[0], sizeof(synth->mem.name), "no name");
		synth->mem.vers = 0;

		/* ACRSynth: a short file leaves the remaining values (read() at EOF) */
		for (i = 0; (i < active) && (i < mem->nCount); i++)
			synth->mem.param[skip + i] = mem->pParams[i];

		if (flags & BRISTOL_NOCALLS)
			return(0);
	} else
		memset(synth->mem.param, 0, active * sizeof(float));

	synth->flags |= MEM_LOADING;

	for (i = 0; i < active; i++)
	{
		event.type = BRIGHTON_FLOAT;
		event.value = synth->mem.param[i];

		if (synth->resources->nresources == 1)
			brightonParamChange(synth->win, synth->panel, i, &event);
		else {
			index = i;

			for (panel = 0; panel < synth->resources->nresources; panel++)
			{
				if ((index - synth->resources->resources[panel].ndevices) < 0)
				{
					if (synth->resources->resources[panel].devlocn[index].device
						== 3)
						continue;
					if ((synth->resources->resources[panel].devlocn[index].from
						< synth->resources->resources[panel].devlocn[index].to)
						&&
						((synth->resources->resources[panel].devlocn[index].from
							> event.value) ||
						(synth->resources->resources[panel].devlocn[index].to
							< event.value)))
						continue;
					brightonParamChange(synth->win, panel, index, &event);
					break;
				} else
					index -= synth->resources->resources[panel].ndevices;
			}
		}
	}

	synth->flags &= ~MEM_LOADING;

	return(0);
}

/*
 * ACRSynth: start one emulation as the brighton main() and brightonInit() do:
 * the emulation defaults (brightonEmulation), the init routine (dispatch table,
 * connection, base parameters) and the configure routine (globals, memory).
 * The engine must have this emulation selected.
 */
int
BristolGuiInit(int nEmulation)
{
	guiSynth *synth;
	brightonApp *app;

	if ((nEmulation < 0) || (nEmulation >= BristolEmulationCount))
		return(-1);

	if (guiWindow == NULL)
	{
		guiWindow = (brightonWindow *) brightonmalloc(sizeof(brightonWindow));
		if (guiWindow == NULL)
			return(-1);
	}

	app = guiApps[nEmulation];
	synth = &guiSynths[nEmulation];
	guiCurrent = synth;

	if (synth->win == NULL)
	{
		memset(synth, 0, sizeof(guiSynth));
		synth->resources = app;
		synth->sid = nEmulation + 1;
		synth->midichannel = 0;
		synth->voices = app->emulate.voices;
		synth->detune = app->emulate.detune;
		synth->gain = app->emulate.gain * 16;
		synth->pwd = app->emulate.pwd;
		synth->glide = app->emulate.glide;
		synth->velocity = app->emulate.velocity;
		synth->lowkey = 0;
		synth->highkey = 127;
		synth->keypanel = -1;
		synth->keypanel2 = -1;

		/* brighton.c: monophonic emulations */
		if (synth->voices == 1)
		{
			synth->lwf = 2;
			synth->legatovelocity = 1;
			synth->notepref = BRIGHTON_HNP;
			synth->notetrig = 1;
		}

		if (app->init(guiWindow) < 0)
			return(-1);
	}

	synth->flags &= ~OPERATIONAL;
	app->configure(guiWindow);
	return(0);
}

int
BristolGuiGetPresetCount(int nEmulation)
{
	int i, count = 0;

	if ((nEmulation < 0) || (nEmulation >= BristolEmulationCount))
		return(0);

	for (i = 0; i < BristolMemoryCount; i++)
		if (strcmp(BristolMemories[i].pAlgo, guiApps[nEmulation]->name) == 0)
			count++;
	return(count);
}

int
BristolGuiGetPresetLocation(int nEmulation, int nPreset)
{
	int i;

	if ((nEmulation < 0) || (nEmulation >= BristolEmulationCount))
		return(-1);

	for (i = 0; i < BristolMemoryCount; i++)
		if ((strcmp(BristolMemories[i].pAlgo, guiApps[nEmulation]->name) == 0)
			&& (nPreset-- == 0))
			return(BristolMemories[i].nLocation);
	return(-1);
}

int
BristolGuiLoadPreset(int nEmulation, int nPreset)
{
	int location = BristolGuiGetPresetLocation(nEmulation, nPreset);
	guiSynth *synth;

	if (location < 0)
		return(-1);

	synth = &guiSynths[nEmulation];
	guiCurrent = synth;
	synth->bank = 0;

	/*
	 * ACRSynth: as a MIDI program change in brighton, the emulation's own MIDI
	 * callback loads the memory (OB-X then also sends the pulse widths that
	 * are not sent while loading). The Explorer callback only checks that the
	 * memory exists (BRISTOL_STAT), its memory is loaded directly.
	 */
	if ((nEmulation != BristolEmulationExplorer)
		&& (synth->resources->callback != NULL))
	{
		synth->resources->callback(guiWindow, MIDI_PROGRAM, location, 0.0f);
		return(0);
	}

	synth->location = location;
	return(loadMemory(synth, synth->resources->name, 0, location,
		synth->mem.active, 0, 0));
}

/* ACRSynth: memory index -> panel and device, as in loadMemory() */
static brightonLocations *
guiLocate(guiSynth *synth, int nIndex, int *pPanel, int *pDevice)
{
	int panel, index = nIndex;

	for (panel = 0; panel < synth->resources->nresources; panel++)
	{
		if ((index - synth->resources->resources[panel].ndevices) < 0)
		{
			*pPanel = panel;
			*pDevice = index;
			return(&synth->resources->resources[panel].devlocn[index]);
		}
		index -= synth->resources->resources[panel].ndevices;
	}
	return(NULL);
}

void
BristolGuiSetControl(int nEmulation, int nIndex, float nValue)
{
	guiSynth *synth;
	brightonLocations *loc;
	brightonEvent event;
	int panel, device;

	if ((nEmulation < 0) || (nEmulation >= BristolEmulationCount))
		return;

	synth = &guiSynths[nEmulation];
	if ((synth->mem.param == NULL) || (nIndex < 0)
		|| (nIndex >= synth->mem.count))
		return;
	if ((loc = guiLocate(synth, nIndex, &panel, &device)) == NULL)
		return;

	guiCurrent = synth;
	memset(&event, 0, sizeof(brightonEvent));
	event.type = BRIGHTON_FLOAT;
	event.value = loc->to != 1.0 ? nValue * loc->to : nValue;
	brightonParamChange(guiWindow, panel, device, &event);
}

float
BristolGuiGetControl(int nEmulation, int nIndex)
{
	guiSynth *synth;

	if ((nEmulation < 0) || (nEmulation >= BristolEmulationCount))
		return(0);

	synth = &guiSynths[nEmulation];
	if ((synth->mem.param == NULL) || (nIndex < 0)
		|| (nIndex >= synth->mem.count))
		return(0);
	return(synth->mem.param[nIndex]);
}

float
BristolGuiGetControlRange(int nEmulation, int nIndex)
{
	brightonLocations *loc;
	int panel, device;

	if ((nEmulation < 0) || (nEmulation >= BristolEmulationCount)
		|| (guiSynths[nEmulation].resources == NULL))
		return(0);
	if ((loc = guiLocate(&guiSynths[nEmulation], nIndex, &panel, &device))
		== NULL)
		return(0);
	return(loc->to);
}

const char *
BristolGuiGetControlName(int nEmulation, int nIndex)
{
	brightonLocations *loc;
	int panel, device;

	if ((nEmulation < 0) || (nEmulation >= BristolEmulationCount)
		|| (guiSynths[nEmulation].resources == NULL))
		return("");
	if ((loc = guiLocate(&guiSynths[nEmulation], nIndex, &panel, &device))
		== NULL)
		return("");
	return(loc->name != NULL ? loc->name : "");
}

int
BristolGuiGetControlCount(int nEmulation)
{
	if ((nEmulation < 0) || (nEmulation >= BristolEmulationCount))
		return(0);
	return(guiSynths[nEmulation].mem.active);
}

const char *
BristolGuiGetAlgoName(int nEmulation)
{
	if ((nEmulation < 0) || (nEmulation >= BristolEmulationCount))
		return("");
	return(guiApps[nEmulation]->name);
}
