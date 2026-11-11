"""The driver's contract, checked the way a consumer sees it."""

from __future__ import annotations

import re


def test_version_is_one_line_with_a_semantic_version(run_tool) -> None:
    result = run_tool("--version")

    assert result.returncode == 0, result.stderr
    assert re.fullmatch(r"TGVC \d+\.\d+\.\d+\n", result.stdout), result.stdout
    assert result.stderr == ""


def test_help_lists_every_documented_verb(run_tool) -> None:
    result = run_tool("--help")

    assert result.returncode == 0, result.stderr
    assert "Usage: tgvc <command>" in result.stdout
    for verb in ("compile", "run", "inspect", "verify"):
        assert verb in result.stdout, f"usage text does not mention {verb}"


def test_unknown_option_is_a_usage_error(run_tool) -> None:
    result = run_tool("--definitely-not-an-option")

    assert result.returncode == 2, result.stdout
    assert "unknown option" in result.stderr
    assert "'--definitely-not-an-option'" in result.stderr
