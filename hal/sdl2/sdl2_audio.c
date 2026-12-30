/*
** HAL audio on SDL2_mixer.
**
** Effects are channels of SDL_mixer. The two streams are mixed in its music
** callback; SDL_AudioStream converts them to the format of the device.
*/
#include <string.h>

#include <SDL.h>
#include <SDL_mixer.h>

#include "hal/audio.h"
#include "hal/time.h"

#define DEVICE_FORMAT AUDIO_S16SYS
#define DEVICE_CHANNELS 2
#define FRAME_BYTES (DEVICE_CHANNELS * (int)sizeof(int16_t))
#define CHUNK_FRAMES 1024

typedef struct Stream {
	SDL_AudioStream *converter;
	int channels;			/* of the data written */
	int volume;				/* 0 to 255 */
	int paused;

	/* Fading: the gain falls from 65536 to 0. */
	int gain;
	int gain_step;			/* per callback, 0 = not fading */
	int faded;

	/* Position */
	uint64_t frames_before;	/* played before the last callback */
	uint32_t frames_last;	/* taken by the last callback */
	uint64_t callback_us;	/* time of the last callback */
	uint32_t reported_ms;	/* highest value returned so far */
} Stream;

static int Rate;			/* 0 = closed */
static int Paused;
static SDL_mutex *Mutex;	/* protects Streams */
static Stream Streams[HAL_STREAM_COUNT];
static Mix_Chunk Chunks[HAL_AUDIO_VOICES];
static Uint8 MixBuffer[CHUNK_FRAMES * FRAME_BYTES];

/* The games use 0 to 255, but sometimes pass 256. */
static int Clamp_Volume(int volume)
{
	return volume < 0 ? 0 : volume > 255 ? 255 : volume;
}

static void Mix_Stream(Stream *stream, Uint8 *out, int length)
{
	int got, volume;

	stream->frames_before += stream->frames_last;
	stream->frames_last = 0;
	stream->callback_us = hal_ticks_us();

	if (!stream->converter || stream->paused || stream->faded) {
		return;
	}
	if (stream->gain_step) {
		stream->gain -= stream->gain_step;
		if (stream->gain <= 0) {
			stream->faded = 1;
			SDL_AudioStreamClear(stream->converter);
			return;
		}
	}
	got = SDL_AudioStreamGet(stream->converter, MixBuffer, length);
	if (got <= 0) {
		return;
	}
	stream->frames_last = (uint32_t)(got / FRAME_BYTES);
	volume = (int)((int64_t)stream->volume * SDL_MIX_MAXVOLUME / 255 * stream->gain / 65536);
	SDL_MixAudioFormat(out, MixBuffer, DEVICE_FORMAT, (Uint32)got, volume);
}

static void SDLCALL Callback(void *user, Uint8 *out, int length)
{
	(void)user;

	SDL_LockMutex(Mutex);
	while (length > 0 && !Paused) {
		int part = length > (int)sizeof(MixBuffer) ? (int)sizeof(MixBuffer) : length;
		int i;

		for (i = 0; i < HAL_STREAM_COUNT; i++) {
			Mix_Stream(&Streams[i], out, part);
		}
		out += part;
		length -= part;
	}
	SDL_UnlockMutex(Mutex);
}

int hal_audio_open(int rate)
{
	if (Rate) {
		return 1;
	}
	if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
		return 0;
	}
	if (!Mutex) {
		Mutex = SDL_CreateMutex();
	}
	/* 0: no changes allowed, SDL converts if the hardware needs another format. */
	if (!Mutex || Mix_OpenAudioDevice(rate, DEVICE_FORMAT, DEVICE_CHANNELS, CHUNK_FRAMES, NULL, 0) != 0) {
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
		return 0;
	}
	Rate = rate;
	Paused = 0;
	Mix_AllocateChannels(HAL_AUDIO_VOICES);
	Mix_HookMusic(Callback, NULL);
	return 1;
}

void hal_audio_close(void)
{
	int i;

	if (!Rate) {
		return;
	}
	Mix_HaltChannel(-1);
	Mix_HookMusic(NULL, NULL);
	for (i = 0; i < HAL_STREAM_COUNT; i++) {
		hal_stream_close((HalStream)i);
	}
	Mix_CloseAudio();
	SDL_QuitSubSystem(SDL_INIT_AUDIO);
	Rate = 0;
}

void hal_audio_pause(int pause)
{
	if (!Rate) {
		return;
	}
	SDL_LockMutex(Mutex);
	Paused = pause;
	SDL_UnlockMutex(Mutex);
	if (pause) {
		Mix_Pause(-1);
	} else {
		Mix_Resume(-1);
	}
}

int hal_voice_play(int voice, const int16_t *pcm, uint32_t frames, int volume, int pan)
{
	Mix_Chunk *chunk;
	int left = 255, right = 255;

	if (!Rate || voice < 0 || voice >= HAL_AUDIO_VOICES || !frames) {
		return 0;
	}
	Mix_HaltChannel(voice);

	chunk = &Chunks[voice];
	chunk->allocated = 0;
	chunk->abuf = (Uint8 *)pcm;
	chunk->alen = frames * FRAME_BYTES;
	chunk->volume = MIX_MAX_VOLUME;

	if (pan > 0) {
		left = 255 - pan * 255 / 32767;
	} else if (pan < 0) {
		right = 255 + pan * 255 / 32768;
	}
	Mix_SetPanning(voice, (Uint8)left, (Uint8)right);
	Mix_Volume(voice, Clamp_Volume(volume) * MIX_MAX_VOLUME / 255);
	return Mix_PlayChannel(voice, chunk, 0) == voice;
}

void hal_voice_stop(int voice)
{
	if (Rate && voice >= 0 && voice < HAL_AUDIO_VOICES) {
		Mix_HaltChannel(voice);
	}
}

int hal_voice_playing(int voice)
{
	return Rate && voice >= 0 && voice < HAL_AUDIO_VOICES && Mix_Playing(voice);
}

void hal_voice_fade_out(int voice, uint32_t ms)
{
	if (Rate && voice >= 0 && voice < HAL_AUDIO_VOICES) {
		if (ms) {
			Mix_FadeOutChannel(voice, (int)ms);
		} else {
			Mix_HaltChannel(voice);
		}
	}
}

int hal_stream_open(HalStream id, int rate, int channels)
{
	Stream *stream = &Streams[id];
	SDL_AudioStream *converter;

	if (!Rate) {
		return 0;
	}
	converter = SDL_NewAudioStream(AUDIO_S16SYS, (Uint8)channels, rate, DEVICE_FORMAT, DEVICE_CHANNELS, Rate);

	SDL_LockMutex(Mutex);
	if (stream->converter) {
		SDL_FreeAudioStream(stream->converter);
	}
	memset(stream, 0, sizeof(*stream));
	stream->converter = converter;
	stream->channels = channels;
	stream->volume = 255;
	stream->gain = 65536;
	SDL_UnlockMutex(Mutex);

	return converter != NULL;
}

void hal_stream_close(HalStream id)
{
	Stream *stream = &Streams[id];

	if (!Rate) {
		return;
	}
	SDL_LockMutex(Mutex);
	if (stream->converter) {
		SDL_FreeAudioStream(stream->converter);
	}
	memset(stream, 0, sizeof(*stream));
	SDL_UnlockMutex(Mutex);
}

int hal_stream_write(HalStream id, const int16_t *pcm, uint32_t frames)
{
	Stream *stream = &Streams[id];
	int result = -1;

	if (!Rate) {
		return 0;
	}
	SDL_LockMutex(Mutex);
	if (stream->converter && !stream->faded) {
		result = SDL_AudioStreamPut(stream->converter, pcm, (int)(frames * (uint32_t)stream->channels * sizeof(int16_t)));
	}
	SDL_UnlockMutex(Mutex);
	return result == 0;
}

void hal_stream_flush(HalStream id)
{
	if (!Rate) {
		return;
	}
	SDL_LockMutex(Mutex);
	if (Streams[id].converter) {
		SDL_AudioStreamFlush(Streams[id].converter);
	}
	SDL_UnlockMutex(Mutex);
}

uint32_t hal_stream_queued_ms(HalStream id)
{
	uint32_t result = 0;

	if (!Rate) {
		return 0;
	}
	SDL_LockMutex(Mutex);
	if (Streams[id].converter) {
		uint64_t frames = (uint64_t)(SDL_AudioStreamAvailable(Streams[id].converter) / FRAME_BYTES);
		/* Round up, so that 0 really means empty. */
		result = (uint32_t)((frames * 1000 + (uint64_t)Rate - 1) / (uint64_t)Rate);
	}
	SDL_UnlockMutex(Mutex);
	return result;
}

uint32_t hal_stream_played_ms(HalStream id)
{
	Stream *stream = &Streams[id];
	uint64_t frames, since;
	uint32_t result;

	if (!Rate) {
		return 0;
	}
	SDL_LockMutex(Mutex);
	since = (hal_ticks_us() - stream->callback_us) * (uint64_t)Rate / 1000000;
	if (since > stream->frames_last) {
		since = stream->frames_last;
	}
	frames = stream->frames_before + since;
	result = (uint32_t)(frames * 1000 / (uint64_t)Rate);
	if (result < stream->reported_ms) {
		result = stream->reported_ms;
	}
	stream->reported_ms = result;
	SDL_UnlockMutex(Mutex);
	return result;
}

void hal_stream_set_volume(HalStream id, int volume)
{
	if (Rate) {
		SDL_LockMutex(Mutex);
		Streams[id].volume = Clamp_Volume(volume);
		SDL_UnlockMutex(Mutex);
	}
}

void hal_stream_pause(HalStream id, int pause)
{
	if (Rate) {
		SDL_LockMutex(Mutex);
		Streams[id].paused = pause;
		SDL_UnlockMutex(Mutex);
	}
}

void hal_stream_fade_out(HalStream id, uint32_t ms)
{
	Stream *stream = &Streams[id];

	if (!Rate) {
		return;
	}
	SDL_LockMutex(Mutex);
	if (stream->converter) {
		uint32_t callbacks = ms * (uint32_t)Rate / (1000 * CHUNK_FRAMES);
		stream->gain_step = callbacks ? (int)(65536 / callbacks) : 65536;
	}
	SDL_UnlockMutex(Mutex);
}

int hal_stream_faded_out(HalStream id)
{
	int result;

	if (!Rate) {
		return 1;
	}
	SDL_LockMutex(Mutex);
	result = Streams[id].faded;
	SDL_UnlockMutex(Mutex);
	return result;
}
