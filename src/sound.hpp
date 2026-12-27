#pragma once

#include "types.h"
#include <filesystem>
#include <glm/ext/vector_float3.hpp>
#include <optional>
#include <span>
#include <vector>

struct WAV {
    u16 channels;
    u32 sample_rate;
    u16 sample_size;
    std::vector<u8> data;

    static std::optional<WAV> load(std::filesystem::path path);
    static std::optional<WAV> load(std::span<const u8> data);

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
    static AudioBuffer load(std::span<const u8> data);
    static AudioBuffer load(std::filesystem::path path);

    void data(WAV& wav);

    u32 handle() const;
};
