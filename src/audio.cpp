#include "audio.hpp"
#include <AL/al.h>
#include <AL/alc.h>
#include <AL/alext.h>
#include <cstring>
#include <print>
#include <utility>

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

AudioBuffer AudioBuffer::load(std::span<const u8> data) {
    auto result = create();
    if (auto wav = WAV::load(data))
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
void AudioSource::relative(bool value) {
    alSourcei(id, AL_SOURCE_RELATIVE, value);
}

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

audio::Device::Device() {
    inner = alcOpenDevice(nullptr);
    if (!inner) {
        std::println("Failed to open device");
    }
}

audio::Device::~Device() {
    if (inner != nullptr) {
        alcCloseDevice((ALCdevice*) inner);
        inner = nullptr;
    }
}

audio::Context::Context(const audio::Device& device) {
    auto context = alcCreateContext((ALCdevice*) device.inner, nullptr);
    if (!alcMakeContextCurrent(context)) {
        std::println("Failed to make context current");
    }

    inner = context;
}

audio::Context::~Context() {
    if (inner != nullptr) {
        alcMakeContextCurrent(nullptr);
        alcDestroyContext((ALCcontext*) inner);
        inner = nullptr;
    }
}

AudioSource& audio::Sources::find() {
    for (auto i = index; i < MAX_DYNAMIC_SOURCES; i++) {
        auto& source = dynamic[i];
        if (source.state() != AudioSourceState::PLAYING) {
            index = i;
            return source;
        }
    }

    for (std::size_t i = 0; i < index; i++) {
        auto& source = dynamic[i];
        if (source.state() != AudioSourceState::PLAYING) {
            index = i;
            return source;
        }
    }

    index += 1;
    index %= MAX_DYNAMIC_SOURCES;

    return dynamic[index];
}

AudioManager::AudioManager()
    : device(audio::Device()), context(audio::Context(device)),
      sounds(assets::Sounds::create()) {

    sources.car.gain(0);
    sources.car.loop(true);
    sources.car.buffer(sounds.engine);
    sources.car.play();

    sources.music.gain(0.15);
    sources.music.loop(true);
    sources.music.relative(true);
    sources.music.buffer(sounds.song1);
    sources.music.play();
}

void AudioManager::position(glm::vec3 value) {
    alListener3f(AL_POSITION, value.x, value.y, value.z);
}

void AudioManager::orientation(glm::vec3 forward, glm::vec3 up) {
    std::array buffer = { forward.x, forward.y, forward.z, up.x, up.y, up.z };
    alListenerfv(AL_ORIENTATION, buffer.data());
}
