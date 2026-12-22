#pragma once

#include "types.h"
#include <filesystem>
#include <glm/ext/vector_float3.hpp>
#include <optional>
#include <vector>

struct WAV {
    u16 channels;
    u32 sample_rate;
    u16 sample_size;
    std::vector<u8> data;

    static std::optional<WAV> load(std::filesystem::path path);

    u32 openal_format();
};

class AudioBuffer {
  private:
    u32 id;
    AudioBuffer(u32 id);

  public:
    f32 volume = 1;

    AudioBuffer() = delete;
    ~AudioBuffer();

    AudioBuffer(const AudioBuffer&) = delete;
    AudioBuffer& operator=(const AudioBuffer&) = delete;
    AudioBuffer(AudioBuffer&& other);
    AudioBuffer& operator=(AudioBuffer&& other);

    static AudioBuffer empty();
    static AudioBuffer create();
    static AudioBuffer load(std::filesystem::path path);

    void data(WAV& wav);

    u32 handle() const;
};

enum class AudioSourceState {
    INITIAL,
    PLAYING,
    PAUSED,
    STOPPED,
};

class AudioSource {
  private:
    u32 id = 0;

    AudioSource(u32 id);

  public:
    AudioSource() = delete;
    ~AudioSource();

    AudioSource(const AudioSource&) = delete;
    AudioSource& operator=(const AudioSource&) = delete;
    AudioSource(AudioSource&& other);
    AudioSource& operator=(AudioSource&& other);

    static AudioSource empty();
    static AudioSource create();

    void pitch(f32 value);
    void gain(f32 value);
    void loop(bool value);
    void position(glm::vec3 value);
    void speed(glm::vec3 value);
    void buffer(AudioBuffer const& value);

    void play();
    void play(AudioBuffer const& sound, f32 volume = 1);
    void pause();
    void stop();

    AudioSourceState state();
};

#ifdef _WIN32
#include "audio1.hpp"
#elif defined(__linux__)
#include "path_utils.hpp"
#include "../build/audio1.hpp"
#endif

struct AudioManagerSources {
    AudioSource car = AudioSource::empty();
    AudioSource other = AudioSource::empty();
};

class AudioManager {
  private:
    void* device;
    void* context;

  public:
    AudioManagerBuffers buffers;
    AudioManagerSources sources;

    AudioManager();
    ~AudioManager();
};
