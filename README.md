# logpipeline

![CI](https://github.com/Valencia1400/logpipeline/actions/workflows/ci.yml/badge.svg)
![C++17](https://img.shields.io/badge/C++-17-00599C?logo=cplusplus&logoColor=white)
![Python](https://img.shields.io/badge/Python-3.11+-3776AB?logo=python&logoColor=white)
![FastAPI](https://img.shields.io/badge/FastAPI-009688?logo=fastapi&logoColor=white)

**A fast C++ log analyser with a Python HTTP API in front of it.**
Upload a log, get back how many lines there were, how many of each level, which services produce the errors, and which lines were malformed.

```mermaid
flowchart LR
    CLIENT(["Client<br/>curl · browser · script"])
    API["<b>Python API</b><br/>FastAPI<br/>limits · error handling"]
    CORE["<b>logparse</b><br/>C++17<br/>parse · validate · count"]

    CLIENT -- "POST /analyze<br/>(raw log text)" --> API
    API -- "log on stdin" --> CORE
    CORE -- "JSON on stdout" --> API
    API -- "JSON response" --> CLIENT

    classDef py fill:#3776AB,stroke:#1e4d73,color:#fff;
    classDef cpp fill:#00599C,stroke:#003a66,color:#fff;
    classDef who fill:#22C55E,stroke:#15803D,color:#111;
    class API py;
    class CORE cpp;
    class CLIENT who;
```

## Try it

Build the C++ engine and run it on the included sample log:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
./build/core/logparse samples/sample.log
```

On Windows with Visual Studio the program ends up in `build\core\Release\logparse.exe`.

Output for [`samples/sample.log`](samples/sample.log), formatted for reading:

```json
{
  "total_lines": 12,
  "parsed_lines": 10,
  "malformed_lines": 2,
  "by_level": { "DEBUG": 1, "INFO": 5, "WARN": 1, "ERROR": 3 },
  "by_service": {
    "auth":     { "total": 2, "errors": 0 },
    "db":       { "total": 3, "errors": 1 },
    "gateway":  { "total": 2, "errors": 1 },
    "payments": { "total": 3, "errors": 1 }
  },
  "first_timestamp": "2026-11-30T08:00:01Z",
  "last_timestamp": "2026-11-30T08:05:31Z",
  "malformed_line_numbers": [7, 12]
}
```

Line numbers match the file in an editor: line 7 is plain text and line 12 has the impossible month `13`. Blank lines are skipped.

### Run with Docker

The quickest way: no compiler, CMake or Python needed, only [Docker](https://www.docker.com/).

```bash
docker build -t logpipeline .
docker run --rm -p 8000:8000 logpipeline
```

Then use the API as described below. The image is built in two stages (a compiler stage that is thrown away, and a small Python runtime), runs as a non-root user and has a health check.

### Run the API without Docker

Needs [uv](https://docs.astral.sh/uv/) and the engine built as above.

```bash
cd api
uv sync
LOGPARSE_BIN=../build/core/logparse uv run uvicorn logapi.main:app
```

In another terminal:

```bash
curl http://127.0.0.1:8000/health
curl -X POST --data-binary @samples/sample.log http://127.0.0.1:8000/analyze
```

Interactive documentation is at <http://127.0.0.1:8000/docs>.

| Endpoint | Purpose |
|---|---|
| `GET /health` | Is the API up, and can it find the engine? |
| `POST /analyze` | Body: the log as plain text (max 10 MiB). Returns the statistics above. |

Errors: `400` empty body, `413` upload too large, `502` engine failed, `503` engine not found, `504` engine timed out.

## Log format

```
<timestamp> <LEVEL> <service> <message>
2026-11-30T10:15:32Z INFO auth Login succeeded user=42
```

- **timestamp**: UTC, exactly `YYYY-MM-DDTHH:MM:SSZ`, and a real date and time (leap years are handled)
- **LEVEL**: `DEBUG`, `INFO`, `WARN` or `ERROR`
- **service**: 1-64 characters from `A-Z a-z 0-9 . _ -`
- **message**: the rest of the line, at least one character

## Tests

```bash
ctest --test-dir build --build-config Release --output-on-failure   # 22 C++ tests (GoogleTest)

cd api
LOGPARSE_BIN=../build/core/logparse uv run python -m pytest        # 11 API tests + 4 end-to-end tests
```

Without `LOGPARSE_BIN` the 4 end-to-end tests are skipped and the other 11 still run. GitHub Actions runs everything on Linux and Windows with strict compiler warnings treated as errors.

## Performance

Measured on one machine, so treat it as an indication and not a benchmark suite.

- File: 2,000,000 lines, 114 MB, made with `python tools/gen_logs.py 2000000 big.generated.log` (about 2 % malformed lines)
- Build: g++ 15 with `-O2`, Linux (WSL2), Intel Core Ultra 7 laptop, file on the Linux filesystem
- Result over five runs: **263-358 ms**, about **5.6-7.6 million lines per second**

For comparison, an unoptimised Debug build on Windows (MSVC) took about 13 seconds for the same file. That mixes two compilers and two operating systems, so it is not a like-for-like number, but it shows why the commands above ask for a Release build.

## Layout

```
core/       C++17 library (logcore), command line tool (logparse) and unit tests
api/        FastAPI application and its tests
samples/    a small example log
tools/      gen_logs.py, a generator for large test logs
docs/       design notes: why it is built this way and what it does not do
```

Design decisions and known limitations are in [docs/DESIGN.md](docs/DESIGN.md).

## Roadmap

- [x] C++ parser with strict validation, statistics and JSON output
- [x] Command line tool
- [x] Python API with upload limit and clear error codes
- [x] Unit and end-to-end tests, CI on Linux and Windows
- [x] Docker image so the whole thing starts with one command
- [ ] Multi-threaded parsing for very large files
- [ ] Keep the engine running instead of starting a process per request
- [ ] Store results in PostgreSQL and add a history endpoint
- [ ] Cap the number of distinct services per analysis
