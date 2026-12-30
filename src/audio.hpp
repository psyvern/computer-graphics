#pragma once

#include "assets.hpp"
#include "sound.hpp"
#include "types.h"
#include <glm/ext/vector_float3.hpp>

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

namespace audio {
    class Device {
      public:
        const void* inner;

      public:
        explicit Device();
        ~Device();
    };

    class Context {
        const void* inner;

      public:
        explicit Context(const audio::Device& device);
        ~Context();
    };

    struct Sources {
        AudioSource car = AudioSource::empty();
        AudioSource music = AudioSource::empty();
        AudioSource other = AudioSource::empty();
    };
};

class AudioManager {
  private:
    audio::Device device;
    audio::Context context;

  public:
    assets::Sounds sounds;
    audio::Sources sources;

    AudioManager();
};
