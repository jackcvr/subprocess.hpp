FROM debian:stable-slim AS base

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    ninja-build \
    libgtest-dev \
    clang-format \
    ca-certificates \
    time \
  && rm -rf /var/lib/apt/lists/*

WORKDIR /app

FROM base AS debug
COPY . .
RUN cmake -S /app -B /build -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  && cmake --build /build
CMD ["ctest", "--test-dir", "/build", "--output-on-failure"]

FROM base AS release
COPY . .
RUN cmake -S /app -B /build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  && cmake --build /build
CMD ["/build/subprocess"]
