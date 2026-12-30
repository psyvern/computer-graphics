#include "sound.hpp"

#include <AL/al.h>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <istream>
#include <print>
#include <spanstream>

using istream = std::basic_istream<u8>;

u16 read_u16(istream& stream, bool little_endian = true) {
    u8 b[2];
    stream.read(b, 2);

    if (little_endian)
        return (b[1] << 8) | b[0];
    else
        return (b[0] << 8) | b[1];
}

u32 read_u32(istream& stream, bool little_endian = true) {
    u8 b[4];
    stream.read(b, 4);

    if (little_endian)
        return (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | b[0];
    else
        return (b[0] << 24) | (b[1] << 16) | (b[2] << 8) | b[3];
}

template <std::size_t N> std::array<u8, N> read_array(istream& stream) {
    std::array<u8, N> b;
    stream.read(b.data(), N);

    return b;
}

std::optional<WAV> load_wav(istream& stream) {
    // https://en.wikipedia.org/wiki/WAV
    auto type = read_array<4>(stream);
    if (type != std::array<u8, 4>({ 'R', 'I', 'F', 'F' })) {
        std::println("Invalid WAVE file");
        return std::nullopt;
    }

    stream.ignore(4); // FileSize
    stream.ignore(4); // "WAVE"
    stream.ignore(4); // "fmt "
    stream.ignore(4); // 16

    auto format = read_u16(stream);
    if (format != 1) {
        std::println("Unsupported format: {}", format);
        return std::nullopt;
    }

    auto channels = read_u16(stream);
    auto sample_rate = read_u32(stream);
    stream.ignore(4); // BytePerSec
    stream.ignore(2); // BytePerBloc
    auto sample_size = read_u16(stream);

    u32 size;
    while (true) {
        auto identifier = read_array<4>(stream);
        size = read_u32(stream);

        if (identifier == std::array<u8, 4>({ 'd', 'a', 't', 'a' }))
            break;

        // Skip section if it's not data
        stream.ignore(size);
    }

    std::vector<u8> data = {};
    data.resize(size);
    stream.read(data.data(), size);

    return std::optional(WAV(channels, sample_rate, sample_size, data));
}

std::optional<WAV> WAV::load(std::span<const u8> data) {
    auto stream = std::basic_ispanstream<u8>(data);
    return load_wav(stream);
}

std::optional<WAV> WAV::load(std::filesystem::path path) {
    auto stream = std::basic_ifstream<u8>(path, std::ios::binary);
    return load_wav(stream);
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
