"""Runs the C++ `logparse` program and returns its JSON output.

The API never builds a shell command from user input: the program is started
with a fixed argument list and the uploaded log goes in through standard
input, so a malicious upload cannot change what is executed.
"""

import json
import logging
import os
import shutil
import subprocess
from pathlib import Path

logger = logging.getLogger(__name__)

ENGINE_ENV_VAR = "LOGPARSE_BIN"


class EngineError(Exception):
    """Base class for problems with the C++ engine."""


class EngineUnavailable(EngineError):
    """The logparse program could not be found or started."""


class EngineTimeout(EngineError):
    """The logparse program took too long."""


class EngineFailed(EngineError):
    """The logparse program exited with an error or printed something unexpected."""


def find_engine() -> Path | None:
    """Path to logparse: $LOGPARSE_BIN if set, otherwise whatever is on PATH."""
    configured = os.environ.get(ENGINE_ENV_VAR)
    if configured:
        path = Path(configured)
        return path if path.is_file() else None
    found = shutil.which("logparse")
    return Path(found) if found else None


def run_logparse(data: bytes, timeout_seconds: float = 30.0) -> dict:
    """Analyse `data` (the text of a log) and return the parsed JSON result."""
    engine = find_engine()
    if engine is None:
        raise EngineUnavailable(f"logparse not found (set {ENGINE_ENV_VAR} or add it to PATH)")

    try:
        completed = subprocess.run(
            [str(engine), "-"],  # "-" means: read the log from standard input
            input=data,
            capture_output=True,
            timeout=timeout_seconds,
            check=False,
        )
    except subprocess.TimeoutExpired as error:
        raise EngineTimeout(f"logparse did not finish within {timeout_seconds} s") from error
    except OSError as error:
        raise EngineUnavailable(f"could not start logparse: {error}") from error

    if completed.returncode != 0:
        stderr = completed.stderr.decode("utf-8", errors="replace").strip()
        raise EngineFailed(f"logparse exited with code {completed.returncode}: {stderr[:200]}")

    try:
        return json.loads(completed.stdout)
    except json.JSONDecodeError as error:
        raise EngineFailed("logparse printed invalid JSON") from error
