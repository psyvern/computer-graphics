#include "audio.hpp"
#include <AL/al.h>
#include <AL/alc.h>
#include <AL/alext.h>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <print>
#include <utility>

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

std::optional<WAV> WAV::load(std::filesystem::path path) {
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

u32 WAV::openal_format() {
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

AudioBuffer::AudioBuffer(u32 id) : id(id) {}

AudioBuffer::~AudioBuffer() {
    if (id != 0) {
        alDeleteBuffers(1, &id);
        id = 0;
    }
}

AudioBuffer::AudioBuffer(AudioBuffer&& other)
    : id(std::exchange(other.id, 0)) {}

AudioBuffer& AudioBuffer::operator=(AudioBuffer&& other) {
    if (this != &other) {
        if (id != 0) {
            alDeleteBuffers(1, &id);
            id = 0;
        }

        id = std::exchange(other.id, 0);
    }

    return *this;
}

AudioBuffer AudioBuffer::empty() { return { 0 }; }

AudioBuffer AudioBuffer::create() {
    u32 id;
    alGenBuffers(1, &id);
    return { id };
}

AudioBuffer AudioBuffer::load(std::filesystem::path path) {
    auto result = create();
    if (auto wav = WAV::load(path))
        result.data(*wav);

    return result;
}

void AudioBuffer::data(WAV& wav) {
    alBufferData(
        id,
        wav.openal_format(),
        wav.data.data(),
        wav.data.size(),
        wav.sample_rate
    );
}

u32 AudioBuffer::handle() const { return id; }

AudioSource::AudioSource(u32 id) : id(id) {}
AudioSource::~AudioSource() {
    if (id != 0) {
        alDeleteSources(1, &id);
        id = 0;
    }
}

AudioSource::AudioSource(AudioSource&& other)
    : id(std::exchange(other.id, 0)) {}

AudioSource& AudioSource::operator=(AudioSource&& other) {
    if (this != &other) {
        if (id != 0) {
            alDeleteSources(1, &id);
            id = 0;
        }

        id = std::exchange(other.id, 0);
    }

    return *this;
}

AudioSource AudioSource::empty() { return { 0 }; }

AudioSource AudioSource::create() {
    u32 id;
    alGenSources(1, &id);
    return { id };
}

void AudioSource::pitch(f32 value) { alSourcef(id, AL_PITCH, value); }
void AudioSource::gain(f32 value) { alSourcef(id, AL_GAIN, value); }
void AudioSource::loop(bool value) { alSourcei(id, AL_LOOPING, value); }

void AudioSource::position(glm::vec3 value) {
    alSource3f(id, AL_POSITION, value.x, value.y, value.z);
}

void AudioSource::speed(glm::vec3 value) {
    alSource3f(id, AL_VELOCITY, value.x, value.y, value.z);
}

void AudioSource::buffer(AudioBuffer const& value) {
    alSourcei(id, AL_BUFFER, value.handle());
}

void AudioSource::play() { alSourcePlay(id); }

void AudioSource::play(AudioBuffer const& sound, f32 volume) {
    stop();
    buffer(sound);
    gain(volume * sound.volume);
    play();
}
void AudioSource::pause() { alSourcePause(id); }
void AudioSource::stop() { alSourceStop(id); }

AudioSourceState AudioSource::state() {
    i32 result;
    alGetSourcei(id, AL_SOURCE_STATE, &result);
    switch (result) {
    case AL_INITIAL:
        return AudioSourceState::INITIAL;
    case AL_PLAYING:
        return AudioSourceState::PLAYING;
    case AL_PAUSED:
        return AudioSourceState::PAUSED;
    case AL_STOPPED:
        return AudioSourceState::STOPPED;
    default:
        std::unreachable();
    }
}

ALCcontext* init_context(ALCdevice* device) {
    auto context = alcCreateContext(device, nullptr);
    if (!alcMakeContextCurrent(context)) {
        std::println("Failed to make context current");
    }

    return context;
}

AudioManager::AudioManager()
    : device(alcOpenDevice(nullptr)),
      context(init_context((ALCdevice*) device)),
      buffers(AudioManagerBuffers::create()) {
    if (!device) {
        std::println("Failed to open device");
    }

    ALfloat listenerOri[] = { 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f };

    alListener3f(AL_POSITION, 0, 0, 1.0f);
    alListener3f(AL_VELOCITY, 0, 0, 0);
    alListenerfv(AL_ORIENTATION, listenerOri);

    sources.car = AudioSource::create();
    sources.car.gain(0);
    sources.car.loop(true);
    sources.car.buffer(buffers.engine);
    sources.car.play();

    sources.other = AudioSource::create();
    sources.other.buffer(buffers.bumper);
}

AudioManager::~AudioManager() {
    device = alcGetContextsDevice((ALCcontext*) context);
    alcMakeContextCurrent(nullptr);
    alcDestroyContext((ALCcontext*) context);
    alcCloseDevice((ALCdevice*) device);
}
