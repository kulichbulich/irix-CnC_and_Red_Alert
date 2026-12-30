/*
** Audio: a few voices for effects and two streams for music and movie sound.
**
** All samples are signed 16-bit in native byte order.
*/
#ifndef HAL_AUDIO_H
#define HAL_AUDIO_H

#include "platform.h"

HAL_BEGIN_C

#define HAL_AUDIO_VOICES 8

typedef enum HalStream {
	HAL_STREAM_MUSIC,
	HAL_STREAM_MOVIE,
	HAL_STREAM_COUNT
} HalStream;

/*
** Open the device: 16-bit stereo with the wanted rate. The device keeps this
** format; the backend converts if the hardware cannot do it.
** Returns 0 on failure.
*/
int hal_audio_open(int rate);
void hal_audio_close(void);

/* Pause or continue everything. */
void hal_audio_pause(int pause);

/*
** Voices. The PCM block is stereo, has the rate of the device and must stay
** valid until the voice has stopped. Volume is 0 to 255, pan -32768 (left) to
** 32767 (right).
*/
int hal_voice_play(int voice, const int16_t *pcm, uint32_t frames, int volume, int pan);
void hal_voice_stop(int voice);
int hal_voice_playing(int voice);
void hal_voice_fade_out(int voice, uint32_t ms);

/*
** Streams. Data of any rate and channel count is queued and converted.
** Opening a stream again discards the old contents.
*/
int hal_stream_open(HalStream stream, int rate, int channels);
void hal_stream_close(HalStream stream);
int hal_stream_write(HalStream stream, const int16_t *pcm, uint32_t frames);

/* No more data will follow; the converter may play its remaining samples. */
void hal_stream_flush(HalStream stream);

/* Milliseconds of sound that are queued and not yet handed to the device. */
uint32_t hal_stream_queued_ms(HalStream stream);

/*
** Milliseconds of sound played since the stream was opened. Advances evenly
** between two buffers of the device, never runs backwards and stands still
** while there is no data or the stream is paused.
*/
uint32_t hal_stream_played_ms(HalStream stream);

void hal_stream_set_volume(HalStream stream, int volume);
void hal_stream_pause(HalStream stream, int pause);

/* Reduce the volume to 0 in the given time; the stream then counts as empty. */
void hal_stream_fade_out(HalStream stream, uint32_t ms);
int hal_stream_faded_out(HalStream stream);

HAL_END_C

#endif
