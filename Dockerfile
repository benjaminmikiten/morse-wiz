# Build environment for Morse Wiz: GBDK-2020, a host C compiler for the unit
# tests, and PyBoy for the headless smoke test. Used by `make docker-*` and
# by CI, so local and CI builds are the same.
FROM python:3.12-slim-bookworm

ARG TARGETARCH
ARG GBDK_VERSION=4.6.0
ARG GBDK_SHA256_AMD64=c033dac026b99c080f07c2a659eb25976f65ca114cb15d1570bbb23c99c27e35
ARG GBDK_SHA256_ARM64=003bdb93b4a46702ec04cb9758be5032431deab024dff5637171183a7cea6f5b

RUN apt-get update \
 && apt-get install -y --no-install-recommends make gcc libc6-dev curl ca-certificates \
 && rm -rf /var/lib/apt/lists/*

RUN set -eu; \
    case "$TARGETARCH" in \
      amd64) asset=gbdk-linux64.tar.gz;      sha="$GBDK_SHA256_AMD64" ;; \
      arm64) asset=gbdk-linux-arm64.tar.gz;  sha="$GBDK_SHA256_ARM64" ;; \
      *) echo "unsupported arch: $TARGETARCH" >&2; exit 1 ;; \
    esac; \
    curl -fsSL -o /tmp/gbdk.tar.gz \
      "https://github.com/gbdk-2020/gbdk-2020/releases/download/${GBDK_VERSION}/${asset}"; \
    echo "${sha}  /tmp/gbdk.tar.gz" | sha256sum -c -; \
    tar -xzf /tmp/gbdk.tar.gz -C /opt; \
    rm /tmp/gbdk.tar.gz; \
    /opt/gbdk/bin/lcc -v 2>&1 | head -1 || true

RUN pip install --no-cache-dir pyboy pillow

ENV GBDK_HOME=/opt/gbdk
WORKDIR /src
