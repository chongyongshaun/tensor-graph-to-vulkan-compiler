from __future__ import annotations

import json
import os
import subprocess
from pathlib import Path

import numpy as np
import pytest

SOURCE_ROOT = Path(__file__).resolve().parents[2]
UNSUPPORTED_HOST_MARKERS = (
    "no Vulkan loader found",
    "the Vulkan loader does not export",
    "the Vulkan instance does not expose",
    "vkCreateInstance failed",
    "no Vulkan devices were enumerated",
    "vkEnumeratePhysicalDevices failed",
    "no device satisfies the requirements",
    "the Vulkan loader is present but no device",
)


def runner() -> str:
    path = os.environ.get("TGVC_RUN")
    if not path:
        pytest.skip("TGVC_RUN is not set: the end-to-end runner is not built here")
    return path


def run_graph(tmp_path: Path, graph: dict, inputs: dict[str, list[float]]) -> tuple[np.ndarray, dict]:
    path = tmp_path / "graph.json"
    path.write_text(json.dumps(graph))
    inputs_path = tmp_path / "inputs.json"
    inputs_path.write_text(json.dumps(inputs))
    artifacts = tmp_path / "artifacts"
    process = subprocess.run(
        [
            runner(),
            "--graph",
            str(path),
            "--inputs",
            str(inputs_path),
            "--artifacts",
            str(artifacts),
        ],
        capture_output=True,
        text=True,
    )
    if process.returncode != 0:
        if any(marker in process.stderr for marker in UNSUPPORTED_HOST_MARKERS):
            pytest.skip(f"no usable Vulkan device on this host: {process.stderr.strip()}")
        pytest.fail(f"tgvc-run failed with code {process.returncode}:\n{process.stderr}")

    manifest_path = artifacts / "manifest.json"
    assert manifest_path.is_file(), "the runner must leave a manifest next to the SPIR-V"
    manifest = json.loads(manifest_path.read_text())
    spirv_path = artifacts / manifest["spirv"]["file"]
    assert spirv_path.is_file(), "the runner must leave the SPIR-V module next to the manifest"
    assert spirv_path.stat().st_size > 0
    assert spirv_path.stat().st_size % 4 == 0

    output = json.loads(process.stdout)
    output_name = next(buffer["name"] for buffer in manifest["buffers"] if buffer["role"] == "output")
    return np.asarray(output[output_name], dtype=np.float32), manifest


def add_graph(name: str, shape: list[int]) -> dict:
    return {
        "schema_version": "1.0.0",
        "seed": 20260101,
        "name": name,
        "inputs": {
            "a": {"shape": shape, "dtype": "float32"},
            "b": {"shape": shape, "dtype": "float32"},
        },
        "ops": [{"op": "Add", "inputs": ["a", "b"], "output": "sum"}],
        "outputs": ["sum"],
    }


def test_add_2x2_through_the_demo_runner(tmp_path: Path) -> None:
    graph = json.loads((SOURCE_ROOT / "tests/fixtures/add_2x2.json").read_text())
    actual, manifest = run_graph(
        tmp_path, graph, {"in0": [1.0, 2.0, 3.0, 4.0], "in1": [10.0, 20.0, 30.0, 40.0]}
    )
    assert actual.tolist() == [11.0, 22.0, 33.0, 44.0]
    assert manifest["entry_point"] == "main"
    assert manifest["name"] == "add_2x2"
    assert manifest["element_count"] == 4


@pytest.mark.parametrize("element_count", [1, 2, 63, 64, 65, 128, 129])
def test_add_at_workgroup_boundaries(tmp_path: Path, element_count: int) -> None:
    seed = 20260101 + element_count
    generator = np.random.default_rng(seed)
    left = generator.integers(-1000, 1000, size=element_count).astype(np.float32) / 100.0
    right = generator.integers(-1000, 1000, size=element_count).astype(np.float32) / 100.0
    graph = add_graph(f"add_{element_count}", [element_count])
    actual, manifest = run_graph(
        tmp_path, graph, {"in0": left.tolist(), "in1": right.tolist()}
    )
    assert manifest["element_count"] == element_count
    np.testing.assert_allclose(actual, left + right, rtol=1e-6, atol=1e-5)


@pytest.mark.parametrize("seed", [7, 20260101, 424242])
def test_add_random_cases_use_recorded_seeds(tmp_path: Path, seed: int) -> None:
    element_count = 257
    generator = np.random.default_rng(seed)
    left = generator.standard_normal(element_count).astype(np.float32)
    right = generator.standard_normal(element_count).astype(np.float32)
    graph = add_graph(f"add_seed_{seed}", [element_count])
    actual, _ = run_graph(tmp_path, graph, {"in0": left.tolist(), "in1": right.tolist()})
    np.testing.assert_allclose(actual, left + right, rtol=1e-6, atol=1e-5)


def test_missing_vulkan_driver_is_skipped(tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> None:
    monkeypatch.setenv("VK_ICD_FILENAMES", "/nonexistent/vk_icd.json")
    monkeypatch.setenv("VK_DRIVER_FILES", "/nonexistent/vk_icd.json")
    graph = json.loads((SOURCE_ROOT / "tests/fixtures/add_2x2.json").read_text())
    with pytest.raises(pytest.skip.Exception):
        run_graph(tmp_path, graph, {"in0": [1.0, 2.0, 3.0, 4.0], "in1": [10.0, 20.0, 30.0, 40.0]})
