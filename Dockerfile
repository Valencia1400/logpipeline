# syntax=docker/dockerfile:1

# ---------------------------------------------------------------------------
# Stage 1: build the C++ engine.
# This stage has a compiler and CMake. None of it ends up in the final image.
# ---------------------------------------------------------------------------
FROM debian:bookworm-slim AS build

RUN apt-get update \
    && apt-get install -y --no-install-recommends build-essential cmake \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
# Only what the build needs. Copying just these keeps the layer cache valid
# when, for example, only the Python code changes.
COPY CMakeLists.txt ./
COPY core ./core

# Tests are off: they would download GoogleTest and are not needed in the image.
# libstdc++ and libgcc are linked statically so the program does not depend on
# the exact C++ runtime installed in the final image.
RUN cmake -S . -B build \
        -DCMAKE_BUILD_TYPE=Release \
        -DLOGPIPELINE_BUILD_TESTS=OFF \
        -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc" \
    && cmake --build build --target logparse

# ---------------------------------------------------------------------------
# Stage 2: the image that actually runs.
# Same Debian release as the build stage, so the system C library matches.
# ---------------------------------------------------------------------------
FROM python:3.12-slim-bookworm

ENV PYTHONUNBUFFERED=1 \
    PYTHONDONTWRITEBYTECODE=1 \
    UV_LINK_MODE=copy \
    PATH="/app/.venv/bin:$PATH" \
    LOGPARSE_BIN=/usr/local/bin/logparse

# uv installs the exact versions pinned in api/uv.lock.
RUN pip install --no-cache-dir uv==0.13.7

WORKDIR /app

# Dependencies first, application code second: the dependency layer is only
# rebuilt when pyproject.toml or uv.lock change, not on every code edit.
COPY api/pyproject.toml api/uv.lock ./
RUN uv sync --frozen --no-dev --no-install-project

COPY api/logapi ./logapi
COPY --from=build /src/build/core/logparse /usr/local/bin/logparse

# Fail the build now, not at runtime, if the engine cannot start.
RUN logparse --version

# Run as an unprivileged user.
RUN useradd --system --no-create-home --shell /usr/sbin/nologin app
USER app

EXPOSE 8000

# 0.0.0.0 so the port is reachable from outside the container.
CMD ["uvicorn", "logapi.main:app", "--host", "0.0.0.0", "--port", "8000"]

HEALTHCHECK --interval=30s --timeout=3s --start-period=5s --retries=3 \
    CMD python -c "import urllib.request; urllib.request.urlopen('http://127.0.0.1:8000/health', timeout=2)"
