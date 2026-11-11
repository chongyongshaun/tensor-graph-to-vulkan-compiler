"""Shared fixtures for the Python test layer.

The layer exists for the work the backlog assigns to Python: differential
oracles over NumPy (TF-025) and harness scripts. Today it covers the driver's
observable contract, which is the part a shell-level test can pin cheaply.

The binary under test comes from the environment so the same suite works under
CTest (which sets TGVC_BIN) and from a plain `pytest` run.
"""

from __future__ import annotations

import os
import subprocess
from typing import Callable

import pytest


@pytest.fixture(scope="session")
def tgvc_binary() -> str:
    path = os.environ.get("TGVC_BIN", "")
    if not path or not os.path.isfile(path):
        pytest.skip("TGVC_BIN is not set to a built tgvc binary")
    return path


@pytest.fixture
def run_tool(tgvc_binary: str) -> Callable[..., subprocess.CompletedProcess[str]]:
    """Run the driver and return the completed process, never raising on exit codes."""

    def run(*args: str) -> subprocess.CompletedProcess[str]:
        return subprocess.run(
            [tgvc_binary, *args],
            capture_output=True,
            text=True,
            timeout=60,
            check=False,
        )

    return run
