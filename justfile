set dotenv-load

install:
    -git clone https://github.com/assimp/assimp
    -git clone https://github.com/nothings/stb
    -git clone https://github.com/munich-data-engineering/reflect-cpp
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
        stb \
        reflect-cpp \
        build
