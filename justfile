set dotenv-load

install:
    -git clone --depth 1 https://github.com/assimp/assimp
    -git clone --depth 1 https://github.com/nothings/stb
    -git clone --depth 1 https://github.com/munich-data-engineering/reflect-cpp
    -git clone --depth 1 https://github.com/kcat/openal-soft
    mkdir -p build
    cd build && cmake .. -DCMAKE_EXPORT_COMPILE_COMMANDS=1

[working-directory: "build"]
build:
    make

run: build
    ./build/main

clean:
    rm -rf \
        assimp \
        openal-soft \
        stb \
        reflect-cpp \
        build
