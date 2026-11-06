FROM ubuntu:18.04@sha256:152dc042452c496007f07ca9127571cb9c29697f42acbfad72324b2bb2e43c98

RUN apt-get update \
    && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        ca-certificates curl make python2.7 bzip2 \
    && ln -s /usr/bin/python2.7 /usr/local/bin/python \
    && rm -rf /var/lib/apt/lists/*

ARG TOOLCHAIN_URL=https://downloads.arduino.cc/gcc-arm-none-eabi-4.8.3-2014q1-linux64.tar.gz
ARG TOOLCHAIN_SHA256=d23f6626148396d6ec42a5b4d928955a703e0757829195fa71a939e5b86eecf6

RUN curl --fail --location --show-error --silent "$TOOLCHAIN_URL" -o /tmp/arm-toolchain.tar.gz \
    && echo "$TOOLCHAIN_SHA256  /tmp/arm-toolchain.tar.gz" | sha256sum --check \
    && mkdir -p /opt/arm-4.8.3 \
    && tar -xzf /tmp/arm-toolchain.tar.gz -C /opt/arm-4.8.3 --strip-components=1 \
    && rm /tmp/arm-toolchain.tar.gz \
    && /opt/arm-4.8.3/bin/arm-none-eabi-gcc --version

WORKDIR /src
