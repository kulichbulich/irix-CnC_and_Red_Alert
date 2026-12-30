#include <stdio.h>

#include <list>
#include <vector>

#include "hal/audio.h"
#include "hal/endian.h"
#include "hal/video.h"

#include "auddecode.h"
#include "audio.h"
#include "file.h"
#include "memflag.h"

// original code has 5 for windows, 4 for dos
// effectively one less as one is used to track streaming from disk
#define	MAX_SFX	4

SFX_Type SoundType;
Sample_Type SampleType;

int StreamLowImpact;

static bool AudioOpen;
static int DeviceRate;
static int ScoreVolume = 255;

// A sample that is ready for the HAL: stereo with the rate of the device.
// Decoded samples are kept, because the same few effects are played all the time.
struct Effect
{
    const void *sample;
    uint32_t check;     // the memory of a sample may be reused for another one
    std::vector<int16_t> pcm;

    uint32_t Frames() const {return (uint32_t)(pcm.size() / 2);}
};

static std::list<Effect> Effects; // most recently used first
static size_t EffectBytes;
static const size_t MaxEffectBytes = 4 * 1024 * 1024;

struct ChannelState
{
    const void *sample = NULL;
    const Effect *effect = NULL;
    int priority = 0;
    bool is_stream = false;

    // file stream
    int volume = 0; // before ScoreVolume
    int file_handle = -1;
    AdpcmState adpcm;
} Channels[MAX_SFX];

static bool Valid_Channel(int handle)
{
    return handle >= 0 && handle < MAX_SFX;
}

static bool Is_Playing(const ChannelState &chan)
{
    if(chan.is_stream)
        return !hal_stream_faded_out(HAL_STREAM_MUSIC) && (chan.file_handle != -1 || hal_stream_queued_ms(HAL_STREAM_MUSIC) > 0);

    return chan.effect && hal_voice_playing((int)(&chan - Channels));
}

static int Music_Volume(const ChannelState &chan)
{
    return chan.volume * ScoreVolume / 255;
}

static void Print_Unsupported(const AUDHeaderType &header)
{
    printf("Unsupported sample: rate %i size %i/%i flags %i compression %i\n", (int)header.Rate, (int)header.Size, (int)header.UncompSize, header.Flags, header.Compression);
}

// only the formats that the games use
static bool Is_Supported(const AUDHeaderType &header)
{
    if(header.Flags & AUD_FLAG_STEREO || header.Rate == 0)
        return false;

    bool is_16_bit = (header.Flags & AUD_FLAG_16BIT) != 0;
    return (header.Compression == AUD_COMP_SOS && is_16_bit) || (header.Compression == AUD_COMP_WESTWOOD && !is_16_bit);
}

static uint32_t Checksum(const uint8_t *data, size_t size)
{
    uint32_t sum = (uint32_t)size;
    size_t i = 0;
    for(; i + 4 <= size; i += 4)
        sum = (sum << 5 | sum >> 27) + hal_get_le32(data + i);
    for(; i < size; i++)
        sum = (sum << 5 | sum >> 27) + data[i];
    return sum;
}

static void Decode_Sample(const AUDHeaderType &header, const uint8_t *data, std::vector<int16_t> &mono)
{
    size_t total = (uint32_t)header.UncompSize / (header.Flags & AUD_FLAG_16BIT ? 2 : 1);
    size_t remaining = (uint32_t)header.Size;
    size_t done = 0;
    AdpcmState state;

    mono.resize(total);

    while(done < total && remaining >= AUD_BLOCK_HEADER_SIZE)
    {
        size_t in_size = hal_get_le16(data);
        size_t out_size = hal_get_le16(data + 2);
        data += AUD_BLOCK_HEADER_SIZE;
        remaining -= AUD_BLOCK_HEADER_SIZE;

        if(in_size > remaining)
            in_size = remaining;

        done += Decode_AUD_Block(header.Compression, state, data, in_size, out_size, &mono[done], total - done);
        data += in_size;
        remaining -= in_size;
    }

    mono.resize(done);
}

// linear interpolation to the rate of the device
static void Convert_Sample(const std::vector<int16_t> &mono, int rate, std::vector<int16_t> &stereo)
{
    if(rate == DeviceRate)
    {
        stereo.resize(mono.size() * 2);
        for(size_t i = 0; i < mono.size(); i++)
            stereo[i * 2] = stereo[i * 2 + 1] = mono[i];
        return;
    }

    size_t frames = (size_t)((uint64_t)mono.size() * DeviceRate / rate);
    stereo.resize(frames * 2);

    for(size_t i = 0; i < frames; i++)
    {
        uint64_t position = (uint64_t)i * rate * 256 / DeviceRate;
        size_t index = (size_t)(position >> 8);
        int fraction = (int)(position & 0xFF);
        int a = mono[index];
        int b = index + 1 < mono.size() ? mono[index + 1] : a;
        stereo[i * 2] = stereo[i * 2 + 1] = (int16_t)(a + (b - a) * fraction / 256);
    }
}

static bool Is_Used(const Effect &effect)
{
    for(auto &chan : Channels)
    {
        if(chan.effect == &effect && Is_Playing(chan))
            return true;
    }
    return false;
}

static const Effect *Get_Effect(const AUDHeaderType &header, const void *sample)
{
    auto data = (const uint8_t *)sample + sizeof(AUDHeaderType);
    uint32_t check = Checksum((const uint8_t *)sample, sizeof(AUDHeaderType) + (uint32_t)header.Size);

    for(auto it = Effects.begin(); it != Effects.end(); ++it)
    {
        if(it->sample == sample && it->check == check)
        {
            Effects.splice(Effects.begin(), Effects, it);
            return &Effects.front();
        }
    }

    std::vector<int16_t> mono;
    Decode_Sample(header, data, mono);

    Effects.push_front(Effect());
    auto &effect = Effects.front();
    effect.sample = sample;
    effect.check = check;
    Convert_Sample(mono, header.Rate, effect.pcm);
    EffectBytes += effect.pcm.size() * sizeof(int16_t);

    // forget what was not used for the longest time
    auto it = Effects.end();
    while(EffectBytes > MaxEffectBytes && --it != Effects.begin())
    {
        if(Is_Used(*it))
            continue;

        for(auto &chan : Channels)
        {
            if(chan.effect == &*it)
                chan.effect = NULL;
        }
        EffectBytes -= it->pcm.size() * sizeof(int16_t);
        it = Effects.erase(it);
    }

    return &effect;
}

int File_Stream_Sample_Vol(char const *filename, int volume, bool real_time_start)
{
    int id = Get_Free_Sample_Handle(0xFF);

    if(id == -1 || !AudioOpen)
        return -1;

    // there is only one music stream
    for(int i = 0; i < MAX_SFX; i++)
    {
        if(Channels[i].is_stream)
            Stop_Sample(i);
    }

    // try to open file and get header
    int handle = Open_File(filename, READ);

    if(handle < 0)
        return -1;

    AUDHeaderType header;

    if(Read_File(handle, &header, sizeof(header)) != sizeof(header))
    {
        Close_File(handle);
        return -1;
    }

    if(!Is_Supported(header) || header.Compression != AUD_COMP_SOS || !hal_stream_open(HAL_STREAM_MUSIC, header.Rate, 1))
    {
        Close_File(handle);
        Print_Unsupported(header);
        return -1;
    }

    auto &chan = Channels[id];
    chan.sample = NULL;
    chan.effect = NULL;
    chan.is_stream = true;
    chan.priority = 0xFF;
    chan.volume = volume;
    chan.file_handle = handle;
    chan.adpcm = AdpcmState();

    hal_stream_set_volume(HAL_STREAM_MUSIC, Music_Volume(chan));

    Sound_Callback();

    return id;
}

static void Close_Stream_File(ChannelState &chan)
{
    if(chan.file_handle != -1)
    {
        Close_File(chan.file_handle);
        chan.file_handle = -1;
    }
}

// Read and decode one block of the music. Returns false at the end of the file.
static bool Read_Stream_Block(ChannelState &chan)
{
    static uint8_t in[0x10000];
    static int16_t out[0x20000];

    if(Read_File(chan.file_handle, in, AUD_BLOCK_HEADER_SIZE) != (long)AUD_BLOCK_HEADER_SIZE)
        return false;

    long in_size = hal_get_le16(in);
    size_t out_size = hal_get_le16(in + 2);

    in_size = Read_File(chan.file_handle, in, in_size);
    if(in_size <= 0)
        return false;

    size_t samples = Decode_AUD_Block(AUD_COMP_SOS, chan.adpcm, in, in_size, out_size, out, sizeof(out) / sizeof(out[0]));
    hal_stream_write(HAL_STREAM_MUSIC, out, (uint32_t)samples);
    return true;
}

void Sound_Callback(void)
{
    // keep that much music in memory, in case the game is busy for a while
    const uint32_t wanted_ms = 1000;
    const int max_blocks = 8;

    // update file stream
    for(auto &chan : Channels)
    {
        if(!chan.is_stream || chan.file_handle == -1)
            continue;

        if(hal_stream_faded_out(HAL_STREAM_MUSIC))
        {
            Close_Stream_File(chan);
            continue;
        }

        for(int i = 0; i < max_blocks && hal_stream_queued_ms(HAL_STREAM_MUSIC) < wanted_ms; i++)
        {
            if(!Read_Stream_Block(chan))
            {
                hal_stream_flush(HAL_STREAM_MUSIC);
                Close_Stream_File(chan);
                break;
            }
        }
    }
}

bool Audio_Init(void * window, int bits_per_sample, bool stereo, int rate, int reverse_channels)
{
    if(!hal_audio_open(rate))
    {
        printf("Audio_Init: %s\n", hal_last_error());
        return false;
    }

    AudioOpen = true;
    DeviceRate = rate;

    SoundType = SFX_HAL;
    SampleType = SAMPLE_HAL;
    return true;
}

void Sound_End(void)
{
    if(!AudioOpen)
        return;

    for(int i = 0; i < MAX_SFX; i++)
        Stop_Sample(i);

    hal_audio_close();
    AudioOpen = false;

    for(auto &chan : Channels)
        chan.effect = NULL;
    Effects.clear();
    EffectBytes = 0;
}

void Stop_Sample(int handle)
{
    if(!Valid_Channel(handle))
        return;

    auto &chan = Channels[handle];

    if(chan.is_stream)
    {
        Close_Stream_File(chan);
        hal_stream_close(HAL_STREAM_MUSIC);
        chan.is_stream = false;
    }
    else if(chan.effect)
    {
        hal_voice_stop(handle);
        chan.effect = NULL;
    }
}

bool Sample_Status(int handle)
{
    return Valid_Channel(handle) && Is_Playing(Channels[handle]);
}

bool Is_Sample_Playing(void const * sample)
{
    for(int i = 0; i < MAX_SFX; i++)
    {
        if(Channels[i].sample == sample && Sample_Status(i))
            return true;
    }

    return false;
}

void Stop_Sample_Playing(void const * sample)
{
    for(int i = 0; i < MAX_SFX; i++)
    {
        if(!Channels[i].is_stream && Channels[i].sample == sample)
            Stop_Sample(i);
    }
}

int Play_Sample(void const *sample, int priority, int volume, signed short panloc)
{
    return Play_Sample_Handle(sample, priority, volume, panloc, Get_Free_Sample_Handle(priority));
}

int Play_Sample_Handle(void const *sample, int priority, int volume, signed short panloc, int id)
{
    if(!AudioOpen || !Valid_Channel(id) || !sample)
        return -1;

    auto &header = *(const AUDHeaderType *)sample;

    if(!Is_Supported(header))
    {
        Print_Unsupported(header);
        return -1;
    }

    Stop_Sample(id);

    auto effect = Get_Effect(header, sample);

    if(!hal_voice_play(id, effect->pcm.data(), effect->Frames(), volume, panloc))
        return -1;

    auto &chan = Channels[id];
    chan.sample = sample;
    chan.effect = effect;
    chan.priority = priority;

    return id;
}

int Set_Score_Vol(int volume)
{
    int old = ScoreVolume;
    ScoreVolume = volume;

    for(int i = 0; i < MAX_SFX; i++)
    {
        auto &chan = Channels[i];

        if(!chan.is_stream)
            continue;

        if(ScoreVolume)
            hal_stream_set_volume(HAL_STREAM_MUSIC, Music_Volume(chan));
        else
            Stop_Sample(i);
    }

    return old;
}

void Fade_Sample(int handle, int ticks)
{
    if(!Sample_Status(handle))
        return;

    uint32_t ms = ticks > 0 ? ticks * 1000 / 60 : 0;

    if(Channels[handle].is_stream)
        hal_stream_fade_out(HAL_STREAM_MUSIC, ms);
    else
        hal_voice_fade_out(handle, ms);
}

int Get_Free_Sample_Handle(int priority)
{
    // find free channel
    int id;
    for(id = MAX_SFX - 1; id >= 0; id--)
    {
        if(!Is_Playing(Channels[id]))
            break;
    }

    if(id < 0)
    {
        // look for lower priority channel instead
        for(id = 0; id < MAX_SFX; id++)
        {
            if(Channels[id].priority < priority)
                break;
        }

        // no channel found, give up
        if(id == MAX_SFX)
            return -1;
    }

    // also closes the file of a stream that has ended
    Stop_Sample(id);

    return id;
}

int Get_Digi_Handle(void)
{
    // used to check if audio is initialised
    return AudioOpen ? 1 : -1;
}

bool Start_Primary_Sound_Buffer(bool forced)
{
    hal_audio_pause(0);
    return true;
}

void Stop_Primary_Sound_Buffer(void)
{
    hal_audio_pause(1);
}

// TD
// used for nod ending
static long Sample_Read(int fh, void *buffer, long size)
{
	AUDHeaderType RawHeader;
	void *outbuffer;				// Pointer to start of raw data.
	long actual_bytes_read;	// Actual bytes read in, including header

	if (!buffer || fh == WW_ERROR || size <= sizeof(RawHeader))
        return 0;

	size -= sizeof(RawHeader);
	outbuffer = Add_Long_To_Pointer(buffer, sizeof(RawHeader));
  	actual_bytes_read = Read_File(fh, &RawHeader, sizeof(RawHeader));
	actual_bytes_read += Read_File(fh, outbuffer, MIN(size, RawHeader.Size));
	Mem_Copy(&RawHeader, buffer, sizeof(RawHeader));
	return actual_bytes_read;
}

void *Load_Sample(char const *filename)
{
	void *buffer = NULL;
	long size;
	int fh;

	if(!filename || !Find_File(filename))
		return NULL;

	fh = Open_File(filename, READ);
	if(fh != WW_ERROR) {
		size = File_Size(fh) + sizeof(AUDHeaderType);
		buffer = Alloc(size, MEM_NORMAL);

		if(buffer)
			Sample_Read(fh, buffer, size);

		Close_File(fh);
	}
	return buffer;
}

void Free_Sample(void const *sample)
{
    if(sample)
    {
        Stop_Sample_Playing(sample);
        Free(sample);
    }    
}
