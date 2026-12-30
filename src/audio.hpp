#pragma once

#include "assets.hpp"
#include "sound.hpp"
#include "types.h"
#include <glm/ext/vector_float3.hpp>
#include <utility>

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
    void relative(bool value);
    void position(glm::vec3 value);
    void speed(glm::vec3 value);
    void buffer(AudioBuffer const& value);

    void play();
    void play(AudioBuffer const& sound, f32 volume = 1);
    void pause();
    void stop();

    AudioSourceState state();
};

template <std::size_t N, typename Generator>
constexpr auto generate_array(Generator&& gen) noexcept(noexcept(gen(0uz))) {
    using T = std::remove_reference_t<decltype(gen(0uz))>;

    return [&gen]<auto... I>(std::index_sequence<I...>) {
        return std::array<T, N>{ gen(I)... };
    }(std::make_index_sequence<N>{});
}

constexpr size_t MAX_DYNAMIC_SOURCES = 16;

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

    class Sources {
        std::array<AudioSource, MAX_DYNAMIC_SOURCES> dynamic =
            generate_array<MAX_DYNAMIC_SOURCES>([](auto _) {
                return AudioSource::create();
            });
        std::size_t index = 0;

      public:
        AudioSource car = AudioSource::create();
        AudioSource music = AudioSource::create();

        /// Returns an idle source, or the oldest one
        AudioSource& find();
    };
};

class AudioManager {
    audio::Device device;
    audio::Context context;

  public:
    assets::Sounds sounds;
    audio::Sources sources;

    AudioManager();

    void position(glm::vec3 value);
    void orientation(glm::vec3 forward, glm::vec3 up);
};
