"""Tests for the HTTP layer.

Most tests replace the C++ engine with a stand-in, so they check the API's own
behaviour (limits, status codes, error handling) without needing a build.
The tests in test_integration.py run the real engine.
"""

import pytest
from fastapi.testclient import TestClient

from logapi import engine
from logapi.main import app

client = TestClient(app)

FAKE_RESULT = {
    "total_lines": 1,
    "parsed_lines": 1,
    "malformed_lines": 0,
    "by_level": {"DEBUG": 0, "INFO": 1, "WARN": 0, "ERROR": 0},
    "by_service": {"web": {"total": 1, "errors": 0}},
    "first_timestamp": "2026-11-30T10:00:00Z",
    "last_timestamp": "2026-11-30T10:00:00Z",
    "malformed_line_numbers": [],
}

LOG_LINE = b"2026-11-30T10:00:00Z INFO web started\n"


def test_health_says_engine_is_missing(monkeypatch):
    monkeypatch.setenv(engine.ENGINE_ENV_VAR, "/definitely/not/here")
    response = client.get("/health")
    assert response.status_code == 200
    assert response.json() == {"status": "ok", "engine_available": False}


def test_analyze_returns_the_engine_result(monkeypatch):
    monkeypatch.setattr(engine, "run_logparse", lambda data: FAKE_RESULT)
    response = client.post("/analyze", content=LOG_LINE)
    assert response.status_code == 200
    assert response.json() == FAKE_RESULT


def test_analyze_passes_the_uploaded_bytes_to_the_engine(monkeypatch):
    seen = {}

    def fake(data):
        seen["data"] = data
        return FAKE_RESULT

    monkeypatch.setattr(engine, "run_logparse", fake)
    client.post("/analyze", content=LOG_LINE)
    assert seen["data"] == LOG_LINE


@pytest.mark.parametrize("body", [b"", b"   \n\n  "])
def test_analyze_rejects_an_empty_body(body):
    response = client.post("/analyze", content=body)
    assert response.status_code == 400


def test_analyze_rejects_too_large_upload_by_content_length(monkeypatch):
    monkeypatch.setenv("LOGAPI_MAX_BYTES", "10")
    response = client.post("/analyze", content=b"x" * 100)
    assert response.status_code == 413


def test_analyze_rejects_too_large_chunked_upload(monkeypatch):
    # A generator body is sent with chunked transfer encoding: no Content-Length
    # header, so the limit has to be enforced while the body is being read.
    monkeypatch.setenv("LOGAPI_MAX_BYTES", "10")

    def chunks():
        for _ in range(10):
            yield b"0123456789"

    response = client.post("/analyze", content=chunks())
    assert response.status_code == 413


def test_analyze_accepts_an_upload_exactly_at_the_limit(monkeypatch):
    monkeypatch.setenv("LOGAPI_MAX_BYTES", str(len(LOG_LINE)))
    monkeypatch.setattr(engine, "run_logparse", lambda data: FAKE_RESULT)
    response = client.post("/analyze", content=LOG_LINE)
    assert response.status_code == 200


def test_analyze_gives_503_when_the_engine_is_missing(monkeypatch):
    monkeypatch.setenv(engine.ENGINE_ENV_VAR, "/definitely/not/here")
    response = client.post("/analyze", content=LOG_LINE)
    assert response.status_code == 503


def test_analyze_gives_504_on_timeout(monkeypatch):
    def slow(data):
        raise engine.EngineTimeout("took too long")

    monkeypatch.setattr(engine, "run_logparse", slow)
    response = client.post("/analyze", content=LOG_LINE)
    assert response.status_code == 504


def test_analyze_gives_502_and_hides_details_when_the_engine_fails(monkeypatch):
    def broken(data):
        raise engine.EngineFailed("logparse exited with code 2: secret internal detail")

    monkeypatch.setattr(engine, "run_logparse", broken)
    response = client.post("/analyze", content=LOG_LINE)
    assert response.status_code == 502
    assert "secret internal detail" not in response.text
