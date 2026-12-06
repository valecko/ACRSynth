# Build environment for mt32-pi (Raspberry Pi bare-metal, Circle)
# Toolchain version matches mt32-pi CI (.github/workflows/ci.yml): 11.3.rel1
FROM ubuntu:22.04

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential make cmake git patch xz-utils wget ca-certificates python3 pkg-config libglib2.0-dev \
    && rm -rf /var/lib/apt/lists/*

ARG TC_VER=11.3.rel1
RUN set -e; for t in aarch64-none-elf; do \
        wget -q https://developer.arm.com/-/media/Files/downloads/gnu/${TC_VER}/binrel/arm-gnu-toolchain-${TC_VER}-x86_64-$t.tar.xz -O /tmp/tc.tar.xz; \
        tar -xf /tmp/tc.tar.xz -C /opt; rm /tmp/tc.tar.xz; \
    done

ENV PATH=/opt/arm-gnu-toolchain-11.3.rel1-x86_64-aarch64-none-elf/bin:$PATH
RUN git config --global core.autocrlf false && git config --global advice.detachedHead false
WORKDIR /work
