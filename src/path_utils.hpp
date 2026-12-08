#pragma once

#include <filesystem>
#include <system_error>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

#ifdef _WIN32
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <Windows.h>
#endif

namespace path_utils {

    inline std::filesystem::path executableDir() {
        namespace fs = std::filesystem;

#ifdef _WIN32

        std::wstring buffer(MAX_PATH, L'\0');
        DWORD length = 0;

        while (true) {
            length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));

            if (length == 0) {
                throw std::system_error(
                    GetLastError(),
                    std::system_category(),
                    "GetModuleFileNameW failed"
                );
            }
            if (length < buffer.size()) {
                buffer.resize(length);
                break;
            }

            buffer.resize(buffer.size() * 2);
        }

        return fs::path(buffer).parent_path();

#elif defined(__linux__)

        std::error_code ec;
        fs::path exe = fs::read_symlink("/proc/self/exe", ec);

        if (ec) {
            throw fs::filesystem_error(
                "Cannot resolve executable path", "/proc/self/exe", ec
            );
        }
        return exe.parent_path();

#else

        // How Did We Get Here?
        throw std::runtime_error(
            "Executable-directory lookup is unsupported on this platform"
        );

#endif

    }

    inline std::filesystem::path assetPath(const std::filesystem::path& relative) {
        return (executableDir() / relative).lexically_normal();
    }

    inline std::string loadTextFile(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::in | std::ios::binary);
        if (!file.is_open()) 
            throw std::runtime_error("Impossibile aprire il file: " + path.string());
        
        std::ostringstream ss;
        ss << file.rdbuf();
        return ss.str();
    }
}