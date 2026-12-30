# Pin the base image and Debian package snapshot together when updating tools.
FROM python:3.15-slim-bookworm@sha256:d774b04182cb28e408cc2857045ca7de23fcd4e813e901ea7c7038c0f43c8017 AS toolchain

ARG TARGETARCH
RUN test "$TARGETARCH" = arm64

RUN rm /etc/apt/sources.list.d/debian.sources \
    && printf '%s\n' \
      'deb [check-valid-until=no] http://snapshot.debian.org/archive/debian/20261229T000000Z bookworm main' \
      'deb [check-valid-until=no] http://snapshot.debian.org/archive/debian-security/20261229T000000Z bookworm-security main' \
      > /etc/apt/sources.list \
    && apt-get update \
    && apt-get install -y --no-install-recommends \
      ca-certificates curl git g++ librsvg2-bin imagemagick \
      xz-utils \
    && rm -rf /var/lib/apt/lists/*

RUN curl -fsSL --retry 3 \
      https://github.com/arduino/arduino-cli/releases/download/v1.6.1/arduino-cli_1.6.1_Linux_ARM64.tar.gz \
      -o /tmp/arduino-cli.tar.gz \
    && printf '%s\n' '99d1399218d0ff6979356c922a90758829537ca69835dc0cd85244cf6bb985c6  /tmp/arduino-cli.tar.gz' | sha256sum -c - \
    && tar -xzf /tmp/arduino-cli.tar.gz -C /usr/local/bin arduino-cli \
    && rm /tmp/arduino-cli.tar.gz

# Fixed paths and compiler timestamps keep host paths and wall-clock time out.
ENV ARDUINO_DIRECTORIES_USER=/workspace/sky_overhead/.arduino-sketchbook \
    ARDUINO_DIRECTORIES_DATA=/opt/arduino/data \
    ARDUINO_DIRECTORIES_DOWNLOADS=/opt/arduino/downloads \
    SOURCE_DATE_EPOCH=1704067200 \
    TZ=UTC \
    LANG=C.UTF-8 \
    LC_ALL=C.UTF-8
WORKDIR /workspace/sky_overhead
COPY tools/setup_arduino_dependencies.sh tools/setup_arduino_dependencies.sh
RUN sh tools/setup_arduino_dependencies.sh

COPY sketch.yaml ./
# Resolve profile dependencies before copying application code.
RUN touch sky_overhead.ino \
    && arduino-cli compile --show-properties > /dev/null \
    && rm sky_overhead.ino

COPY tools/generate_icon_font.py tools/generate_icon_font.py
RUN python3 tools/generate_icon_font.py

FROM toolchain AS source
COPY *.h *.ino config.example.txt ./
COPY tools/ tools/

FROM source AS tests
RUN sh tools/run_unit_tests.sh

# Building firmware also requires the tests to pass.
FROM tests AS firmware-build
RUN sh tools/build_firmware.sh --clean --jobs 2 \
      --build-path /tmp/sky-overhead-build --output-dir /out/firmware

FROM firmware-build AS release-build
COPY README.md FLASHING.md THIRD_PARTY_NOTICES.md LICENSE ./
ARG RELEASE_VERSION=v0.0.0
RUN python3 tools/package_release.py "$RELEASE_VERSION" /out/firmware /out/release \
    && cd /out/release && sha256sum -c SHA256SUMS

FROM scratch AS firmware
COPY --from=firmware-build /out/firmware/ /

FROM scratch AS release
COPY --from=release-build /out/release/ /
