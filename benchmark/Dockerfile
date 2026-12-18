FROM debian:stable-slim AS base

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    git \
    ca-certificates \
    time \
  && rm -rf /var/lib/apt/lists/*

ENV CFLAGS="-std=c17 -O3 -DNDEBUG -ffunction-sections -fdata-sections" \
    CXXFLAGS="-std=c++20 -O3 -DNDEBUG -ffunction-sections -fdata-sections" \
    LDFLAGS="-Wl,--gc-sections -Wl,--as-needed -Wl,-O1 -s"

WORKDIR /build

FROM base AS sheredom
COPY external/subprocess.h/subprocess.h /deps/sheredom/subprocess.h
COPY benchmark/src/sheredom.c /src/main.c
RUN gcc ${CFLAGS} -I/deps/sheredom /src/main.c ${LDFLAGS} -o /build/bench_sheredom
CMD ["/usr/bin/time", "-v", "/build/bench_sheredom"]

FROM base AS this-lib
COPY external/subprocess.h/subprocess.h /deps/sheredom/subprocess.h
COPY include/subprocess/subprocess.hpp /src/include/subprocess/subprocess.hpp
COPY benchmark/src/this_lib.cpp /src/main.cpp
RUN g++ ${CXXFLAGS} -I/src/include -isystem /deps/sheredom /src/main.cpp ${LDFLAGS} -o /build/bench_this_lib
CMD ["/usr/bin/time", "-v", "/build/bench_this_lib"]

FROM base AS benman64
RUN git clone --depth 1 https://github.com/benman64/subprocess.git /deps/benman64
COPY benchmark/src/benman64.cpp /src/main.cpp
RUN g++ ${CXXFLAGS} -isystem /deps/benman64/src/cpp \
    /deps/benman64/src/cpp/subprocess/*.cpp /src/main.cpp \
    ${LDFLAGS} -pthread -ldl -o /build/bench_benman64
CMD ["/usr/bin/time", "-v", "/build/bench_benman64"]

FROM base AS arun11299
RUN git clone --depth 1 https://github.com/arun11299/cpp-subprocess.git /deps/arun11299
COPY benchmark/src/arun11299.cpp /src/main.cpp
RUN g++ ${CXXFLAGS} -isystem /deps/arun11299 /src/main.cpp ${LDFLAGS} -o /build/bench_arun11299
CMD ["/usr/bin/time", "-v", "/build/bench_arun11299"]

FROM base AS rajatjain1997
RUN git clone --depth 1 https://github.com/rajatjain1997/subprocess.git /deps/rajatjain1997
COPY benchmark/src/rajatjain1997.cpp /src/main.cpp
RUN g++ ${CXXFLAGS} -isystem /deps/rajatjain1997/include /src/main.cpp ${LDFLAGS} -o /build/bench_rajatjain1997
CMD ["/usr/bin/time", "-v", "/build/bench_rajatjain1997"]
