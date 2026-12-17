# Memory Usage Benchmark

Compares peak memory usage (Max RSS) and minor page faults across five C/C++
subprocess libraries executing the same task: spawn `echo Hello, subprocess!`,
capture its stdout, and print it.

## Setup

- **Base image:** `debian:stable-slim` (GCC 14.2.0, 4 KB page size)
- **Compiler flags:** `-std=c++20 -O3 -DNDEBUG -ffunction-sections -fdata-sections -Wl,--gc-sections -Wl,--as-needed -Wl,-O1 -s`
- **Measurement:** `/usr/bin/time -v`

## Run

```bash
docker compose -f benchmark/compose.yml up --build
```

## Results

| Service | Library | Max RSS (KB) | Minor Page Faults |
| --- | --- | ---: | ---: |
| `sheredom` | [sheredom/subprocess.h](https://github.com/sheredom/subprocess.h) | 3296 | 211 |
| `subprocess-hpp` | this library (`include/subprocess/subprocess.hpp`) | 3308 | 213 |
| `rajatjain1997` | [rajatjain1997/subprocess](https://github.com/rajatjain1997/subprocess) | 3484 | 215 |
| `arun11299` | [arun11299/cpp-subprocess](https://github.com/arun11299/cpp-subprocess) | 3540 | 267 |
| `benman64` | [benman64/subprocess](https://github.com/benman64/subprocess) | 3664 | 221 |
