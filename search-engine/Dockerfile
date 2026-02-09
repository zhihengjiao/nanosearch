# Multi-stage build for C++ search-engine
FROM ubuntu:22.04 AS builder

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y \
    build-essential \
    curl \
    git \
    openjdk-11-jdk \
    python3 \
    zip \
    unzip \
    && rm -rf /var/lib/apt/lists/*

# Install Bazelisk
RUN curl -fSL https://github.com/bazelbuild/bazelisk/releases/download/v1.19.0/bazelisk-linux-amd64 \
    -o /usr/local/bin/bazel && chmod +x /usr/local/bin/bazel

WORKDIR /src
COPY WORKSPACE WORKSPACE
COPY proto/ proto/
COPY search-engine/ search-engine/

RUN bazel build //search-engine:search-engine --config=release 2>&1 || \
    bazel build //search-engine:search-engine 2>&1

# --- Runtime stage ---
FROM ubuntu:22.04

RUN apt-get update && apt-get install -y \
    ca-certificates \
    libstdc++6 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY --from=builder /src/bazel-bin/search-engine/search-engine /app/search-engine
COPY search-engine/config.yaml /app/config.yaml
COPY search-engine/static/ /app/static/

EXPOSE 8080 9090

CMD ["/app/search-engine", "/app/config.yaml"]
