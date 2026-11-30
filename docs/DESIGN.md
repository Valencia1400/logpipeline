# Design notes

Why the project is built the way it is, and what it does not do yet.

## Two parts, one boundary

| Part | Language | Job |
|---|---|---|
| `core/` | C++17 | Parse log lines and count things, fast. Ships as a library (`logcore`), a command line tool (`logparse`) and unit tests. |
| `api/` | Python (FastAPI) | Accept uploads over HTTP, run `logparse`, return its JSON. Handles limits and errors. |

The boundary between them is deliberately simple: **a log goes into `logparse`'s standard input, JSON comes out of its standard output.** That keeps each part testable on its own (the API tests can use a stand-in engine, the C++ tests never touch HTTP) and makes the engine usable without the API.

The cost is one process start per request. That is fine at this stage and is the first thing to change if it becomes a bottleneck (see "Next steps").

## C++ core

**`std::string_view` instead of copies.** `parse_line` returns views into the line it was given, so parsing allocates nothing. The rule that comes with it is written next to `LogEntry`: an entry is only valid while its line buffer is. The aggregator copies only what it keeps (service names, the first and last timestamp).

**Heterogeneous lookup.** `by_service` is a `std::map<std::string, ServiceStats, std::less<>>`. The `std::less<>` lets `find()` accept a `string_view`, so counting a line for an already-known service builds no temporary `std::string`.

**Validate, do not trust.** A timestamp must be exactly `YYYY-MM-DDTHH:MM:SSZ` and a real date: month 1-12, day valid for the month, leap years handled (2100 is not one, 2000 is). Service names are limited to `[A-Za-z0-9._-]`, at most 64 characters. Besides rejecting garbage, this means service names can be written into JSON without escaping, so the JSON writer stays small.

**Timestamps compare as text.** Because the format is fixed-width UTC, the alphabetical order of two timestamps equals their time order, so finding the first and last timestamp needs no date arithmetic.

**Malformed lines are data, not failures.** They are counted and the first N line numbers are reported. Blank lines are skipped but still advance the line counter, so reported numbers match the file in an editor. The number of reported line numbers is capped so a huge broken file cannot grow the answer without limit.

**No exceptions in the parser.** `parse_line` returns `std::optional` and is `noexcept`. "This line is bad" is an expected outcome for log data, not an exceptional one.

## Python API

**The engine is started with a fixed argument list and no shell.** The upload travels over standard input, so nothing from the request can change what gets executed.

**Upload limit enforced while reading.** The `Content-Length` header is checked first to reject honest oversize uploads early, and the body is also counted as it streams in, which covers clients that lie or use chunked encoding. The default limit is 10 MiB (`LOGAPI_MAX_BYTES`).

**Failures map to distinct status codes**: 400 empty body, 413 too large, 502 the engine failed or printed something unexpected, 503 the engine is not installed, 504 the engine timed out. Internal details go to the server log, never to the client.

**The blocking call runs in a worker thread** (`run_in_threadpool`), so one slow analysis does not freeze the server for everyone else.

## Docker image

- **Two stages.** The first stage has the compiler and CMake and builds `logparse`; only the finished program is copied into the second stage, a plain Python image. The compiler never ships.
- **Same Debian release in both stages** (bookworm), so the system C library the program was built against is the one it runs on. `libstdc++` and `libgcc` are linked statically as an extra safeguard.
- **Layer order follows how often things change.** Dependency files are copied and installed before the application code, so editing a Python file does not reinstall the dependencies.
- **Exact dependency versions.** `uv sync --frozen` installs what `api/uv.lock` pins, and fails if the lock file is out of date.
- **Unprivileged user.** The server runs as a system user without a shell, not as root.
- **Fails early.** `RUN logparse --version` makes the build fail if the engine cannot start, instead of failing at the first request.
- **Health check.** Docker polls `/health`, which also reports whether the engine was found.
- CI builds the image, starts it and sends real requests to it.

## Testing approach

- C++: 22 GoogleTest cases covering the format rules (including leap years and out-of-range values), the counting logic and the exact JSON output.
- API: unit tests with a stand-in engine for limits and error mapping, plus integration tests that run the real `logparse`. CI fails if the engine is missing instead of silently skipping those.
- The C++ code is compiled with strict warnings as errors on GCC and MSVC.

## Known limitations

- One process per request; no persistent engine.
- Single-threaded parsing.
- No limit on the number of *distinct* service names, so a hostile upload of 10 MiB could create a large map.
- No authentication, rate limiting or storage. It is an analysis tool, not a service you would expose to the internet as is.
- Only UTC timestamps ending in `Z`.

## Next steps

See the roadmap in the [README](../README.md).
