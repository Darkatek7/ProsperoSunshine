FROM debian:trixie
RUN apt-get update -qq && apt-get install -y --no-install-recommends \
    bash ca-certificates clang-18 lld-18 llvm-18-dev cmake ninja-build git curl unzip python3 ffmpeg \
    && rm -rf /var/lib/apt/lists/*
ARG SDK_VERSION=v0.45
ARG SDK_SHA256=5fac64093d0e3e69f2584ce7935f24f703f622d9681f1495c85b9f00d1291a2c
RUN curl -fL "https://github.com/ps5-payload-dev/sdk/releases/download/${SDK_VERSION}/ps5-payload-sdk.zip" -o /tmp/sdk.zip \
    && echo "${SDK_SHA256}  /tmp/sdk.zip" | sha256sum -c - \
    && unzip -q /tmp/sdk.zip -d /opt && rm /tmp/sdk.zip
ENV PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
RUN apt-get update -qq && apt-get install -y --no-install-recommends libclang-rt-18-dev \
    && rm -rf /var/lib/apt/lists/*
# OpenSSL's Configure generates a Makefile; Boost ships as .tar.xz; patches/ is applied with patch.
RUN apt-get update -qq && apt-get install -y --no-install-recommends make xz-utils patch \
    && rm -rf /var/lib/apt/lists/*
# The start-up code linked into every payload (crt1.o), from a newer commit than the release: v0.45's knows firmware up to
# 14.10 and ends the payload before main() on anything else, v0.50's stops at 14.22 (issue 95), this commit's at 14.42. The rest
# stays v0.45. patches/sdk/ makes its kernel copies safe for a payload with several threads.
ARG SDK_CRT_COMMIT=dfcd88c5b30c6afd60a8ee771e46fef23e6a6aa0
ARG SDK_CRT_SHA256=f7c0c8f221c4634355576b4e12d83bda072df0f0614e77147828bc43c6cb1955
COPY patches/sdk/ /tmp/sdk-patches/
RUN curl -fL "https://github.com/ps5-payload-dev/sdk/archive/${SDK_CRT_COMMIT}.tar.gz" -o /tmp/crt.tar.gz \
    && echo "${SDK_CRT_SHA256}  /tmp/crt.tar.gz" | sha256sum -c - \
    && mkdir /tmp/crt && tar -xzf /tmp/crt.tar.gz -C /tmp/crt --strip-components=1 \
    && cat /tmp/sdk-patches/*.patch | patch -d /tmp/crt -p1 --fuzz=0 \
    && make -C /tmp/crt/crt LLVM_CONFIG=llvm-config-18 crt1.o \
    && install -m 644 /tmp/crt/crt/crt1.o "$PS5_PAYLOAD_SDK/target/lib/crt1.o" \
    && rm -rf /tmp/crt /tmp/crt.tar.gz /tmp/sdk-patches
WORKDIR /repo
