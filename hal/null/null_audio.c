/* HAL audio without sound: everything takes as long as if it were played. */
#include <string.h>

#include "hal/audio.h"
#include "null_internal.h"

typedef struct Stream {
	int open;
	int rate;
	int paused;
	int faded;
	uint64_t fade_end;		/* 0 = not fading */
	uint64_t queued;		/* microseconds */
	uint64_t played;
	uint64_t updated;		/* time of the last update */
} Stream;

static int Rate;
static Stream Streams[HAL_STREAM_COUNT];
static uint64_t VoiceEnd[HAL_AUDIO_VOICES];

static Stream *Update(HalStream id)
{
	Stream *stream = &Streams[id];
	uint64_t now = null_now_us();
	uint64_t passed = now - stream->updated;

	stream->updated = now;
	if (stream->open && !stream->paused) {
		if (passed > stream->queued) {
			passed = stream->queued;
		}
		stream->queued -= passed;
		stream->played += passed;
	}
	if (stream->fade_end && now >= stream->fade_end) {
		stream->faded = 1;
		stream->queued = 0;
	}
	return stream;
}

int hal_audio_open(int rate)
{
	Rate = rate;
	return 1;
}

void hal_audio_close(void)
{
	Rate = 0;
	memset(Streams, 0, sizeof(Streams));
	memset(VoiceEnd, 0, sizeof(VoiceEnd));
}

void hal_audio_pause(int pause)
{
	(void)pause;
}

int hal_voice_play(int voice, const int16_t *pcm, uint32_t frames, int volume, int pan)
{
	(void)pcm; (void)volume; (void)pan;
	if (!Rate || voice < 0 || voice >= HAL_AUDIO_VOICES) {
		return 0;
	}
	VoiceEnd[voice] = null_now_us() + (uint64_t)frames * 1000000 / (uint64_t)Rate;
	return 1;
}

void hal_voice_stop(int voice)
{
	if (voice >= 0 && voice < HAL_AUDIO_VOICES) {
		VoiceEnd[voice] = 0;
	}
}

int hal_voice_playing(int voice)
{
	return voice >= 0 && voice < HAL_AUDIO_VOICES && VoiceEnd[voice] > null_now_us();
}

void hal_voice_fade_out(int voice, uint32_t ms)
{
	if (hal_voice_playing(voice)) {
		uint64_t end = null_now_us() + (uint64_t)ms * 1000;

		if (end < VoiceEnd[voice]) {
			VoiceEnd[voice] = end;
		}
	}
}

int hal_stream_open(HalStream id, int rate, int channels)
{
	(void)channels;
	memset(&Streams[id], 0, sizeof(Streams[id]));
	Streams[id].open = 1;
	Streams[id].rate = rate;
	Streams[id].updated = null_now_us();
	return 1;
}

void hal_stream_close(HalStream id)
{
	memset(&Streams[id], 0, sizeof(Streams[id]));
}

int hal_stream_write(HalStream id, const int16_t *pcm, uint32_t frames)
{
	Stream *stream = Update(id);

	(void)pcm;
	if (!stream->open || stream->faded) {
		return 0;
	}
	stream->queued += (uint64_t)frames * 1000000 / (uint64_t)stream->rate;
	return 1;
}

void hal_stream_flush(HalStream id)
{
	(void)id;
}

uint32_t hal_stream_queued_ms(HalStream id)
{
	return (uint32_t)((Update(id)->queued + 999) / 1000);
}

uint32_t hal_stream_played_ms(HalStream id)
{
	return (uint32_t)(Update(id)->played / 1000);
}

void hal_stream_set_volume(HalStream id, int volume)
{
	(void)id; (void)volume;
}

void hal_stream_pause(HalStream id, int pause)
{
	Update(id)->paused = pause;
}

void hal_stream_fade_out(HalStream id, uint32_t ms)
{
	Update(id)->fade_end = null_now_us() + (uint64_t)ms * 1000 + 1;
}

int hal_stream_faded_out(HalStream id)
{
	return Update(id)->faded;
}
