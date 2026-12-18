# Memory Usage Benchmark

Compares peak memory usage (Max RSS) and minor page faults across five C/C++
subprocess libraries executing the same task: spawn `echo Hello, subprocess!`,
capture its stdout, and print it.

## Setup

- **Base image:** `debian:stable-slim` (GCC 14.2.0, 4 KB page size)
- **Compiler flags (C):** `-std=c17 -O3 -DNDEBUG -ffunction-sections -fdata-sections -Wl,--gc-sections -Wl,--as-needed -Wl,-O1 -s` (`sheredom`)
- **Compiler flags (C++):** `-std=c++20 -O3 -DNDEBUG -ffunction-sections -fdata-sections -Wl,--gc-sections -Wl,--as-needed -Wl,-O1 -s`
- **Measurement:** `/usr/bin/time -v`

## Run

```bash
docker compose -f benchmark/compose.yml up --build
```

## Results

Average across 3 runs:

| Service | Library | Max RSS (KB) | Minor Page Faults |
| --- | --- | ---: | ---: |
| `sheredom` | [sheredom/subprocess.h](https://github.com/sheredom/subprocess.h) (pure C) | 1362.7 | 146.7 |
| `subprocess-hpp` | this library (`include/subprocess/subprocess.hpp`) | 3358.7 | 213.7 |
| `rajatjain1997` | [rajatjain1997/subprocess](https://github.com/rajatjain1997/subprocess) | 3410.7 | 216.3 |
| `arun11299` | [arun11299/cpp-subprocess](https://github.com/arun11299/cpp-subprocess) | 3568.0 | 264.7 |
| `benman64` | [benman64/subprocess](https://github.com/benman64/subprocess) | 3705.3 | 222.3 |
