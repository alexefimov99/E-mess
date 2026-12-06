# syntax=docker/dockerfile:1

# E-protocol is a sibling repository, so it comes in as a separate build context:
#   docker build --build-context e-protocol=../E-protocol -t e-mess .
# compose.yaml passes it automatically.

FROM debian:trixie-slim AS toolchain
RUN apt-get update \
    && apt-get install -y --no-install-recommends cmake g++ make pkg-config \
           qt6-base-dev libboost-dev libsodium-dev libssl-dev \
    && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY --from=e-protocol . E-protocol
COPY . E-mess

FROM toolchain AS build
RUN cmake -S E-mess -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=OFF -DE_PROTOCOL_DIR=/src/E-protocol \
    && cmake --build build -j"$(nproc)"

# docker build --build-context e-protocol=../E-protocol --target test .
FROM toolchain AS test
RUN apt-get update \
    && apt-get install -y --no-install-recommends ca-certificates git qt6-qpa-plugins fonts-dejavu-core \
    && rm -rf /var/lib/apt/lists/*
RUN cmake -S E-mess -B build -DCMAKE_BUILD_TYPE=Debug -DE_PROTOCOL_DIR=/src/E-protocol \
    && cmake --build build -j"$(nproc)" \
    && cd build && ./E-mess_tests

FROM debian:trixie-slim
RUN apt-get update \
    && apt-get install -y --no-install-recommends \
           libqt6widgets6 libqt6network6 qt6-qpa-plugins qt6-wayland libxcb-cursor0 fonts-dejavu-core \
           libsodium23 libssl3t64 \
    && rm -rf /var/lib/apt/lists/* \
    && useradd --uid 1000 --create-home e-mess \
    && install -d -o e-mess -g e-mess /data \
    && install -d -m 700 -o e-mess -g e-mess /run/user/1000
COPY --from=build /src/build/E-mess /usr/local/bin/E-mess
ENV LANG=C.UTF-8 \
    XDG_RUNTIME_DIR=/run/user/1000
# uid 1000 is the usual desktop user: needed to use the host's Wayland or X11 socket
USER e-mess
# The settings, the key file and the logs are written to the working directory
WORKDIR /data
VOLUME /data
ENTRYPOINT ["E-mess"]
