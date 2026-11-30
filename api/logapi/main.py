"""The HTTP API: upload a log, get statistics back."""

import logging
import os

from fastapi import FastAPI, HTTPException, Request
from starlette.concurrency import run_in_threadpool

from logapi import engine
from logapi.models import Analysis

logger = logging.getLogger(__name__)

# Largest upload accepted, in bytes. Override with LOGAPI_MAX_BYTES.
DEFAULT_MAX_BYTES = 10 * 1024 * 1024

app = FastAPI(
    title="logpipeline API",
    version="0.1.0",
    description="Upload a log and get statistics from the C++ logparse engine.",
)


def max_upload_bytes() -> int:
    return int(os.environ.get("LOGAPI_MAX_BYTES", DEFAULT_MAX_BYTES))


async def read_body_with_limit(request: Request, limit: int) -> bytes:
    """Read the request body but stop as soon as it grows past `limit` bytes.

    Checking Content-Length first rejects honest oversize uploads immediately.
    Counting while streaming also protects against clients that lie about it
    or use chunked encoding, so a huge upload never has to fit in memory.
    """
    declared = request.headers.get("content-length")
    if declared is not None and declared.isdigit() and int(declared) > limit:
        raise HTTPException(status_code=413, detail=f"upload larger than {limit} bytes")

    chunks: list[bytes] = []
    received = 0
    async for chunk in request.stream():
        received += len(chunk)
        if received > limit:
            raise HTTPException(status_code=413, detail=f"upload larger than {limit} bytes")
        chunks.append(chunk)
    return b"".join(chunks)


@app.get("/health")
def health() -> dict:
    """Is the API up, and can it find the C++ engine?"""
    return {"status": "ok", "engine_available": engine.find_engine() is not None}


@app.post("/analyze", response_model=Analysis)
async def analyze(request: Request) -> dict:
    """Analyse a log sent as the raw request body (plain text).

    Line format: `<UTC timestamp> <LEVEL> <service> <message>`.
    Malformed lines are counted and reported, they do not fail the request.
    """
    body = await read_body_with_limit(request, max_upload_bytes())
    if not body.strip():
        raise HTTPException(status_code=400, detail="request body is empty")

    try:
        # The engine call blocks, so run it in a worker thread instead of
        # freezing the whole server while it works.
        return await run_in_threadpool(engine.run_logparse, body)
    except engine.EngineUnavailable as error:
        logger.error("engine unavailable: %s", error)
        raise HTTPException(status_code=503, detail="analysis engine is not available") from error
    except engine.EngineTimeout as error:
        logger.error("engine timeout: %s", error)
        raise HTTPException(status_code=504, detail="analysis took too long") from error
    except engine.EngineFailed as error:
        # Details go to the server log, not to the client.
        logger.error("engine failed: %s", error)
        raise HTTPException(status_code=502, detail="analysis engine failed") from error
