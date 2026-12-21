#include "types.h"
#include <AL/al.h>
#include <AL/alc.h>
#include <AL/alext.h>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <print>
#include <vector>

u16 read_u16(std::ifstream& stream, bool little_endian = true) {
    u8 b[2];
    stream.read((char*) b, 2);

    if (little_endian)
        return (b[1] << 8) | b[0];
    else
        return (b[0] << 8) | b[1];
}

u32 read_u32(std::ifstream& stream, bool little_endian = true) {
    u8 b[4];
    stream.read((char*) b, 4);

    if (little_endian)
        return (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
    else
        return (b[0] << 24) | (b[1] << 16) | (b[2] << 8) | b[3];
}

template <std::size_t N> std::array<u8, N> read_array(std::ifstream& stream) {
    std::array<u8, N> b;
    stream.read((char*) b.data(), N);

    return b;
}

struct WAV {
    u16 channels;
    u32 sample_rate;
    u16 sample_size;
    std::vector<u8> data;

    static std::optional<WAV> load(std::filesystem::path path) {
        // https://en.wikipedia.org/wiki/WAV

        std::ifstream in(path, std::ios::binary);
        auto type = read_array<4>(in);
        if (type != std::array<u8, 4>({ 'R', 'I', 'F', 'F' })) {
            std::println("Invalid WAVE file");
            return std::nullopt;
        }

        in.ignore(4); // FileSize
        in.ignore(4); // "WAVE"
        in.ignore(4); // "fmt "
        in.ignore(4); // 16

        auto format = read_u16(in);
        if (format != 1) {
            std::println("Unsupported format: {}", format);
            return std::nullopt;
        }

        auto channels = read_u16(in);
        auto sample_rate = read_u32(in);
        in.ignore(4); // BytePerSec
        in.ignore(2); // BytePerBloc
        auto sample_size = read_u16(in);

        u32 size;
        while (true) {
            auto identifier = read_array<4>(in);
            size = read_u32(in);

            if (identifier == std::array<u8, 4>({ 'd', 'a', 't', 'a' }))
                break;

            // Skip section if it's not data
            in.ignore(size);
        }

        u8* data = new u8[size];
        in.read((char*) data, size);

        return std::optional(
            WAV(channels, sample_rate, sample_size, { data, data + size })
        );
    }

    ALenum openal_format() {
        auto stereo = channels > 1;
        switch (sample_size) {
        case 16:
            if (stereo)
                return AL_FORMAT_STEREO16;
            else
                return AL_FORMAT_MONO16;
        case 8:
            if (stereo)
                return AL_FORMAT_STEREO8;
            else
                return AL_FORMAT_MONO8;
        default:
            return -1;
        }
    }
};

static void list_audio_devices(const ALCchar* devices) {
    const ALCchar* device = devices;
    const ALCchar* next = devices + 1;
    size_t len = 0;

    std::println("Devices list:");
    std::println("----------");
    while (device && *device != '\0' && next && *next != '\0') {
        std::println("{}", device);
        len = strlen(device);
        device += (len + 1);
        next += (len + 2);
    }
    std::println("----------");
}

class AudioSource {
  public:
    u32 id;

    int state() {
        int res;
        alGetSourcei(id, AL_SOURCE_STATE, &res);
        return res;
    }
};

void audio_init() {
    ALCdevice* device = alcOpenDevice(nullptr);
    if (!device) {
        std::println("Failed to open device");
    }

    ALCcontext* context = alcCreateContext(device, NULL);
    if (!alcMakeContextCurrent(context)) {
        std::println("Failed to make context current");
    }

    ALfloat listenerOri[] = { 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f };

    alListener3f(AL_POSITION, 0, 0, 1.0f);
    alListener3f(AL_VELOCITY, 0, 0, 0);
    alListenerfv(AL_ORIENTATION, listenerOri);

    ALuint source;
    alGenSources(1, &source);

    alSourcef(source, AL_PITCH, 1);
    alSourcef(source, AL_GAIN, 1);
    alSource3f(source, AL_POSITION, 0, 0, 0);
    alSource3f(source, AL_VELOCITY, 0, 0, 0);
    alSourcei(source, AL_LOOPING, AL_FALSE);

    ALuint buffer;
    alGenBuffers(1, &buffer);

    auto wav = WAV::load("assets/rocket.wav");
    if (wav) {
        alBufferData(
            buffer,
            wav->openal_format(),
            wav->data.data(),
            wav->data.size(),
            wav->sample_rate
        );

        alSourcei(source, AL_BUFFER, buffer);

        alSourcePlay(source);

        ALint source_state;
        alGetSourcei(source, AL_SOURCE_STATE, &source_state);
        while (source_state == AL_PLAYING) {
            alGetSourcei(source, AL_SOURCE_STATE, &source_state);
        }

        // Cleanup
        alDeleteSources(1, &source);
        alDeleteBuffers(1, &buffer);
        device = alcGetContextsDevice(context);
        alcMakeContextCurrent(NULL);
        alcDestroyContext(context);
        alcCloseDevice(device);
    }
}
