"""End-to-end tests: HTTP request -> Python API -> real C++ logparse program.

They are skipped when the engine has not been built. Build it first, then set
LOGPARSE_BIN to the path of the logparse program (see the README).
"""

from pathlib import Path

import pytest
from fastapi.testclient import TestClient

from logapi import engine
from logapi.main import app

pytestmark = pytest.mark.skipif(engine.find_engine() is None, reason="C++ engine not built (set LOGPARSE_BIN)")

client = TestClient(app)
SAMPLE_LOG = Path(__file__).resolve().parents[2] / "samples" / "sample.log"


def test_health_finds_the_engine():
    assert client.get("/health").json() == {"status": "ok", "engine_available": True}


def test_analyze_the_sample_log():
    response = client.post("/analyze", content=SAMPLE_LOG.read_bytes())
    assert response.status_code == 200
    result = response.json()

    assert result["total_lines"] == 12
    assert result["parsed_lines"] == 10
    assert result["malformed_lines"] == 2
    assert result["malformed_line_numbers"] == [7, 12]
    assert result["by_level"] == {"DEBUG": 1, "INFO": 5, "WARN": 1, "ERROR": 3}
    assert result["by_service"]["db"] == {"total": 3, "errors": 1}
    assert result["first_timestamp"] == "2026-11-30T08:00:01Z"
    assert result["last_timestamp"] == "2026-11-30T08:05:31Z"


def test_analyze_handles_windows_line_endings():
    log = b"2026-11-30T10:00:00Z INFO web started\r\n2026-11-30T10:00:01Z ERROR web crashed\r\n"
    result = client.post("/analyze", content=log).json()
    assert result["parsed_lines"] == 2
    assert result["malformed_lines"] == 0


def test_a_log_with_only_garbage_is_reported_not_rejected():
    response = client.post("/analyze", content=b"hello\nworld\n")
    assert response.status_code == 200
    result = response.json()
    assert result["parsed_lines"] == 0
    assert result["malformed_lines"] == 2
    assert result["first_timestamp"] is None
