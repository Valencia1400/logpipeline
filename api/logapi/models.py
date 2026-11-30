"""Response models. They mirror the JSON printed by the C++ `logparse` tool."""

from pydantic import BaseModel


class ServiceStats(BaseModel):
    total: int
    errors: int


class Analysis(BaseModel):
    total_lines: int
    parsed_lines: int
    malformed_lines: int
    by_level: dict[str, int]
    by_service: dict[str, ServiceStats]
    first_timestamp: str | None
    last_timestamp: str | None
    malformed_line_numbers: list[int]
