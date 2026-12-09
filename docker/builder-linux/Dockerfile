# The Daytona Builder for Linux (scripts/make-builder.sh): the builder itself
# and the static SDL 3 its source pack carries for the player's build, both
# compiled against these headers (X11, Wayland, ALSA, PulseAudio, udev,
# D-Bus) so the player's machine needs none of them. Ubuntu 22.04: what is
# built here runs on 22.04 (glibc 2.35) and everything newer. Tag:
# daytona-builder-linux.
FROM ubuntu:22.04
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        g++-12 gcc-12 cmake ninja-build python3 git pkg-config ca-certificates file \
        libasound2-dev libpulse-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev \
        libxfixes-dev libxi-dev libxss-dev libxtst-dev libxkbcommon-dev libdrm-dev libgbm-dev libegl-dev \
        libwayland-dev libdecor-0-dev libudev-dev libdbus-1-dev \
    && rm -rf /var/lib/apt/lists/*
ENV CC=gcc-12 CXX=g++-12
RUN git config --system --add safe.directory '*'
WORKDIR /src
