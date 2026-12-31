/*
** HAL audio on SDL3_mixer.
**
** Effects are tracks of the mixer. The two streams are added to the finished
** mix in its post-mix callback; an SDL_AudioStream converts each of them to the
** format of the mixer. They are not tracks, because a track that reads from an
** SDL_AudioStream stops as soon as the stream is empty, and the games fill
** their streams while they play.
*/
#include <string.h>

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

#include "hal/audio.h"
#include "hal/time.h"

#define VOICE_CHANNELS 2

typedef struct Stream {
	SDL_AudioStream *converter;	/* to the format of the mixer */
	int channels;			/* of the data written */
	int volume;				/* 0 to 255 */
	int paused;

	/* Fading: the gain falls from 1 to 0 while fade_left falls to 0. */
	uint32_t fade_frames;	/* 0 = not fading */
	uint32_t fade_left;
	int faded;

	/* Position */
	uint64_t frames_before;	/* played before the last callback */
	uint32_t frames_last;	/* taken by the last callback */
	uint64_t callback_us;	/* time of the last callback */
	uint32_t reported_ms;	/* highest value returned so far */
} Stream;

static int Rate;			/* 0 = closed */
static int Paused;
static MIX_Mixer *Mixer;
static SDL_AudioSpec MixSpec;	/* what the mixer calculates with: float samples */
static SDL_Mutex *Mutex;	/* protects Streams, Paused and MixBuffer */
static Stream Streams[HAL_STREAM_COUNT];
static MIX_Track *Tracks[HAL_AUDIO_VOICES];
static MIX_Audio *Sounds[HAL_AUDIO_VOICES];
static float *MixBuffer;
static int MixBufferSamples;

/* The games use 0 to 255, but sometimes pass 256. */
static int Clamp_Volume(int volume)
{
	return volume < 0 ? 0 : volume > 255 ? 255 : volume;
}

static void Mix_Stream(Stream *stream, float *out, int samples)
{
	uint32_t frames = (uint32_t)(samples / MixSpec.channels);
	float gain;
	int got;

	stream->frames_before += stream->frames_last;
	stream->frames_last = 0;
	stream->callback_us = hal_ticks_us();

	if (!stream->converter || stream->paused || stream->faded) {
		return;
	}
	gain = (float)stream->volume / 255.0f;
	if (stream->fade_frames) {
		if (!stream->fade_left) {
			stream->faded = 1;
			SDL_ClearAudioStream(stream->converter);
			return;
		}
		gain = gain * (float)stream->fade_left / (float)stream->fade_frames;
		stream->fade_left -= SDL_min(stream->fade_left, frames);
	}
	got = SDL_GetAudioStreamData(stream->converter, MixBuffer, samples * (int)sizeof(float));
	if (got <= 0) {
		return;
	}
	stream->frames_last = (uint32_t)got / (uint32_t)SDL_AUDIO_FRAMESIZE(MixSpec);
	SDL_MixAudio((Uint8 *)out, (const Uint8 *)MixBuffer, SDL_AUDIO_F32, (Uint32)got, gain);
}

/* Runs in the audio thread, whenever the mixer has calculated a block. */
static void SDLCALL Post_Mix(void *user, MIX_Mixer *mixer, const SDL_AudioSpec *spec, float *pcm, int samples)
{
	int i;

	(void)user;
	(void)mixer;

	SDL_LockMutex(Mutex);
	if (spec->channels != MixSpec.channels || spec->freq != MixSpec.freq) {
		/* Not expected: the mixer works with the format that was asked for. */
		MixSpec.channels = spec->channels;
		MixSpec.freq = spec->freq;
		for (i = 0; i < HAL_STREAM_COUNT; i++) {
			if (Streams[i].converter) {
				SDL_SetAudioStreamFormat(Streams[i].converter, NULL, &MixSpec);
			}
		}
	}
	if (samples > MixBufferSamples) {
		float *larger = (float *)SDL_realloc(MixBuffer, (size_t)samples * sizeof(float));

		if (larger) {
			MixBuffer = larger;
			MixBufferSamples = samples;
		} else {
			samples = MixBufferSamples;
		}
	}
	if (!Paused && samples > 0) {
		for (i = 0; i < HAL_STREAM_COUNT; i++) {
			Mix_Stream(&Streams[i], pcm, samples);
		}
	}
	SDL_UnlockMutex(Mutex);
}

int hal_audio_open(int rate)
{
	SDL_AudioSpec wanted;
	int i;

	if (Rate) {
		return 1;
	}
	if (!Mutex) {
		Mutex = SDL_CreateMutex();
	}
#ifdef __sgi
	/*
	** On an O2 the game can keep the only processor busy for more than the
	** 46 ms that SDL has in store with its 512 samples at 22050 Hz, for example
	** at the start of a mission. The environment variable of the same name wins.
	*/
	SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "2048");
#endif
	if (!Mutex || !MIX_Init()) {
		return 0;
	}

	/*
	** This is the format that the mixer works with, apart from float samples.
	** SDL converts it if the hardware needs another one.
	*/
	wanted.format = SDL_AUDIO_S16;
	wanted.channels = VOICE_CHANNELS;
	wanted.freq = rate;
	Mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &wanted);
	if (!Mixer) {
		MIX_Quit();
		return 0;
	}
	/* MIX_GetMixerFormat() tells the format of the device, not this one. */
	MixSpec = wanted;
	MixSpec.format = SDL_AUDIO_F32;
	for (i = 0; i < HAL_AUDIO_VOICES; i++) {
		Tracks[i] = MIX_CreateTrack(Mixer);
		if (!Tracks[i]) {
			Rate = rate;
			hal_audio_close();
			return 0;
		}
	}
	Rate = rate;
	Paused = 0;
	MIX_SetPostMixCallback(Mixer, Post_Mix, NULL);
	return 1;
}

void hal_audio_close(void)
{
	int i;

	if (!Rate) {
		return;
	}
	MIX_SetPostMixCallback(Mixer, NULL, NULL);
	for (i = 0; i < HAL_AUDIO_VOICES; i++) {
		if (Tracks[i]) {
			MIX_DestroyTrack(Tracks[i]);
			Tracks[i] = NULL;
		}
		if (Sounds[i]) {
			MIX_DestroyAudio(Sounds[i]);
			Sounds[i] = NULL;
		}
	}
	for (i = 0; i < HAL_STREAM_COUNT; i++) {
		hal_stream_close((HalStream)i);
	}
	MIX_DestroyMixer(Mixer);
	Mixer = NULL;
	MIX_Quit();

	SDL_free(MixBuffer);
	MixBuffer = NULL;
	MixBufferSamples = 0;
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
		MIX_PauseAllTracks(Mixer);
	} else {
		MIX_ResumeAllTracks(Mixer);
	}
}

int hal_voice_play(int voice, const int16_t *pcm, uint32_t frames, int volume, int pan)
{
	SDL_AudioSpec spec;
	MIX_StereoGains gains;
	MIX_Audio *sound, *old;
	MIX_Track *track;

	if (!Rate || voice < 0 || voice >= HAL_AUDIO_VOICES || !frames) {
		return 0;
	}
	track = Tracks[voice];
	MIX_StopTrack(track, 0);

	spec.format = SDL_AUDIO_S16;
	spec.channels = VOICE_CHANNELS;
	spec.freq = Rate;
	sound = MIX_LoadRawAudioNoCopy(Mixer, pcm, (size_t)frames * VOICE_CHANNELS * sizeof(int16_t), &spec, false);
	if (!sound) {
		return 0;
	}
	if (!MIX_SetTrackAudio(track, sound)) {
		MIX_DestroyAudio(sound);
		return 0;
	}
	old = Sounds[voice];
	Sounds[voice] = sound;
	if (old) {
		MIX_DestroyAudio(old);
	}

	gains.left = 1.0f;
	gains.right = 1.0f;
	if (pan > 0) {
		gains.left = 1.0f - (float)pan / 32767.0f;
	} else if (pan < 0) {
		gains.right = 1.0f + (float)pan / 32768.0f;
	}
	MIX_SetTrackStereo(track, pan ? &gains : NULL);
	MIX_SetTrackGain(track, (float)Clamp_Volume(volume) / 255.0f);
	return MIX_PlayTrack(track, 0);
}

void hal_voice_stop(int voice)
{
	if (Rate && voice >= 0 && voice < HAL_AUDIO_VOICES) {
		MIX_StopTrack(Tracks[voice], 0);
	}
}

int hal_voice_playing(int voice)
{
	/* A voice that hal_audio_pause() has stopped for a while is not finished. */
	return Rate && voice >= 0 && voice < HAL_AUDIO_VOICES
		&& (MIX_TrackPlaying(Tracks[voice]) || MIX_TrackPaused(Tracks[voice]));
}

void hal_voice_fade_out(int voice, uint32_t ms)
{
	if (Rate && voice >= 0 && voice < HAL_AUDIO_VOICES) {
		Sint64 frames = ms ? MIX_TrackMSToFrames(Tracks[voice], (Sint64)ms) : 0;

		MIX_StopTrack(Tracks[voice], frames > 0 ? frames : 0);
	}
}

int hal_stream_open(HalStream id, int rate, int channels)
{
	Stream *stream = &Streams[id];
	SDL_AudioStream *converter, *old;
	SDL_AudioSpec spec;

	if (!Rate) {
		return 0;
	}
	spec.format = SDL_AUDIO_S16;
	spec.channels = channels;
	spec.freq = rate;
	converter = SDL_CreateAudioStream(&spec, &MixSpec);

	SDL_LockMutex(Mutex);
	old = stream->converter;
	memset(stream, 0, sizeof(*stream));
	stream->converter = converter;
	stream->channels = channels;
	stream->volume = 255;
	SDL_UnlockMutex(Mutex);

	if (old) {
		SDL_DestroyAudioStream(old);
	}
	return converter != NULL;
}

void hal_stream_close(HalStream id)
{
	Stream *stream = &Streams[id];
	SDL_AudioStream *old;

	if (!Rate) {
		return;
	}
	SDL_LockMutex(Mutex);
	old = stream->converter;
	memset(stream, 0, sizeof(*stream));
	SDL_UnlockMutex(Mutex);

	if (old) {
		SDL_DestroyAudioStream(old);
	}
}

int hal_stream_write(HalStream id, const int16_t *pcm, uint32_t frames)
{
	Stream *stream = &Streams[id];
	int result = 0;

	if (!Rate) {
		return 0;
	}
	SDL_LockMutex(Mutex);
	if (stream->converter && !stream->faded) {
		result = SDL_PutAudioStreamData(stream->converter, pcm, (int)(frames * (uint32_t)stream->channels * sizeof(int16_t)));
	}
	SDL_UnlockMutex(Mutex);
	return result;
}

void hal_stream_flush(HalStream id)
{
	if (!Rate) {
		return;
	}
	SDL_LockMutex(Mutex);
	if (Streams[id].converter) {
		SDL_FlushAudioStream(Streams[id].converter);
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
		int bytes = SDL_GetAudioStreamAvailable(Streams[id].converter);
		uint64_t frames = bytes > 0 ? (uint64_t)bytes / SDL_AUDIO_FRAMESIZE(MixSpec) : 0;
		/* Round up, so that 0 really means empty. */
		result = (uint32_t)((frames * 1000 + (uint64_t)MixSpec.freq - 1) / (uint64_t)MixSpec.freq);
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
	since = (hal_ticks_us() - stream->callback_us) * (uint64_t)MixSpec.freq / 1000000;
	if (since > stream->frames_last) {
		since = stream->frames_last;
	}
	frames = stream->frames_before + since;
	result = (uint32_t)(frames * 1000 / (uint64_t)MixSpec.freq);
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
		uint32_t frames = (uint32_t)((uint64_t)ms * (uint64_t)MixSpec.freq / 1000);

		stream->fade_frames = frames ? frames : 1;
		stream->fade_left = frames;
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
