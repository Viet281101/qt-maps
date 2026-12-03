FROM ubuntu:26.04

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake ninja-build pkg-config ca-certificates binutils \
    libcurl4-openssl-dev libzmq3-dev libczmq-dev zlib1g-dev libboost-dev \
    libprotobuf-dev protobuf-compiler liblz4-dev libsqlite3-dev \
    && rm -rf /var/lib/apt/lists/*
COPY prime_server /src/prime_server
RUN cmake -S /src/prime_server -B /build/prime -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DENABLE_WERROR=OFF && \
    cmake --build /build/prime --parallel 4 && cmake --install /build/prime
COPY valhalla /src/valhalla
RUN cmake -S /src/valhalla -B /build/valhalla -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DENABLE_DATA_TOOLS=OFF \
    -DENABLE_TOOLS=ON -DENABLE_SERVICES=ON -DENABLE_HTTP=ON \
    -DENABLE_PYTHON_BINDINGS=OFF -DENABLE_TESTS=OFF \
    -DENABLE_GEOTIFF=OFF -DENABLE_SINGLE_FILES_WERROR=OFF && \
    cmake --build /build/valhalla --target valhalla_service --parallel 4
