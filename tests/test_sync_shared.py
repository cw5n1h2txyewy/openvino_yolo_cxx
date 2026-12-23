"""Behavioral tests for the shared C/C++ source synchronization CLI."""

from collections.abc import Callable
from pathlib import Path
from typing import Never

import pytest

from scripts.sync_shared import ProjectName, main


def _write(path: Path, content: bytes = b"// common\n") -> Path:
    """Create a fixture file and return its path."""
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(content)
    return path


@pytest.fixture
def projects(tmp_path: Path) -> tuple[Path, Path]:
    """Create two small projects with the production directory layouts."""
    openvino = tmp_path / "openvino_yolo_cxx"
    rknn = tmp_path / "rknn_yolo11_standalone"
    _write(openvino / "CMakeLists.txt", b"OpenVINO build")
    _write(rknn / "cpp/CMakeLists.txt", b"RKNN build")
    _write(openvino / "main.cpp")
    _write(rknn / "cpp/main.cpp")
    _write(openvino / "src/global_vars.hpp")
    _write(rknn / "cpp/global_vars.hpp")
    return openvino, rknn


def _args(projects: tuple[Path, Path], *options: str) -> list[str]:
    """Build a CLI invocation targeting the temporary projects."""
    openvino, rknn = projects
    return [*options, "--openvino-dir", str(openvino), "--rknn-dir", str(rknn)]


def test_check_ignores_platform_and_non_source_files(
    projects: tuple[Path, Path], capsys: pytest.CaptureFixture[str]
) -> None:
    """Compare the entry point and common files while ignoring unrelated assets."""
    openvino, rknn = projects
    _write(openvino / "src/utils/drawing.hpp")
    _write(rknn / "cpp/utils/drawing.hpp")
    _write(openvino / "src/yolo/demo_backend.hpp", b"OpenVINO")
    _write(rknn / "cpp/yolo/demo_backend.hpp", b"RKNN")
    _write(rknn / "cpp/yolo/rknpu2/yolo11.cpp")
    _write(openvino / "src/utils/notes.md")
    _write(rknn / "models/metadata.json")

    assert main(_args(projects)) == 0
    assert "Shared files: 3, identical: 3, differences: 0" in capsys.readouterr().out


def test_check_reports_changes_and_missing_files(
    projects: tuple[Path, Path], capsys: pytest.CaptureFixture[str]
) -> None:
    """Detect byte-level changes and files present in just one project."""
    openvino, rknn = projects
    _write(openvino / "main.cpp", b"// common\r\n")
    _write(openvino / "src/tailgating/new.hpp")
    _write(rknn / "cpp/utils/old.hpp")

    assert main(_args(projects, "check")) == 1
    output = capsys.readouterr().out
    assert "[different] main.cpp" in output
    assert "[missing in RKNN] tailgating/new.hpp" in output
    assert "[missing in OpenVINO] utils/old.hpp" in output
    assert (rknn / "cpp/main.cpp").read_bytes() == b"// common\n"
    assert not (rknn / "cpp/tailgating/new.hpp").exists()


@pytest.mark.parametrize("direction", ["openvino", "rknn"])
def test_sync_both_directions(
    projects: tuple[Path, Path],
    direction: ProjectName,
    capsys: pytest.CaptureFixture[str],
) -> None:
    """Preview, copy updates and additions, and explicitly remove stale files."""
    openvino, rknn = projects
    source, destination = (
        (openvino / "src", rknn / "cpp")
        if direction == "openvino"
        else (rknn / "cpp", openvino / "src")
    )
    _write(source / "global_vars.hpp", b"updated")
    _write(source / "tailgating/new.hpp", b"new file")
    stale = _write(destination / "utils/stale.hpp", b"stale file")
    backend = _write(destination / "yolo/demo_backend.hpp", b"destination platform")
    _write(source / "yolo/demo_backend.hpp", b"source platform")
    args = _args(projects, "sync", "--from", direction)

    assert main([*args, "--dry-run"]) == 1
    assert main([*args, "--dry-run", "--delete"]) == 0
    output = capsys.readouterr().out
    assert "[update] global_vars.hpp" in output
    assert "[add] tailgating/new.hpp" in output
    assert "[delete] utils/stale.hpp" in output
    assert (destination / "global_vars.hpp").read_bytes() == b"// common\n"
    assert not (destination / "tailgating/new.hpp").exists()
    assert stale.is_file()

    assert main(args) == 1
    assert (destination / "global_vars.hpp").read_bytes() == b"updated"
    assert (destination / "tailgating/new.hpp").read_bytes() == b"new file"
    assert stale.is_file()
    assert main([*args, "--delete"]) == 0
    assert not stale.exists()
    assert backend.read_bytes() == b"destination platform"
    assert main(_args(projects, "check")) == 0


def test_entry_point_is_synced_to_correct_location(projects: tuple[Path, Path]) -> None:
    """Map the root-level OpenVINO entry point to RKNN's cpp/main.cpp."""
    openvino, rknn = projects
    _write(openvino / "main.cpp", b"updated OpenVINO entry point")
    assert main(_args(projects, "sync", "--from", "openvino")) == 0
    assert (rknn / "cpp/main.cpp").read_bytes() == b"updated OpenVINO entry point"
    _write(rknn / "cpp/main.cpp", b"updated RKNN entry point")
    assert main(_args(projects, "sync", "--from", "rknn")) == 0
    assert (openvino / "main.cpp").read_bytes() == b"updated RKNN entry point"


def test_missing_entry_point_is_not_deleted(projects: tuple[Path, Path]) -> None:
    """Never propagate deletion of a mandatory main.cpp; allow recovery."""
    openvino, rknn = projects
    (openvino / "main.cpp").unlink()
    assert main(_args(projects, "sync", "--from", "openvino", "--delete")) == 1
    assert (rknn / "cpp/main.cpp").is_file()
    assert not (openvino / "main.cpp").exists()
    assert main(_args(projects, "sync", "--from", "rknn")) == 0
    assert (openvino / "main.cpp").is_file()


def test_invalid_arguments(projects: tuple[Path, Path]) -> None:
    """Require an explicit direction for sync and reject write flags in check."""
    with pytest.raises(SystemExit) as missing_direction:
        main(_args(projects, "sync"))
    assert missing_direction.value.code == 2
    with pytest.raises(SystemExit) as invalid_check:
        main(_args(projects, "check", "--delete"))
    assert invalid_check.value.code == 2


def test_missing_project_is_an_error(
    projects: tuple[Path, Path], capsys: pytest.CaptureFixture[str]
) -> None:
    """Reject accidental paths that lack the expected CMake and source layout."""
    openvino, _ = projects
    assert main(_args((openvino, openvino / "missing"), "check")) == 2
    assert "expected source directory and CMakeLists.txt" in capsys.readouterr().err


def test_case_only_conflicts_do_not_write(
    projects: tuple[Path, Path], capsys: pytest.CaptureFixture[str]
) -> None:
    """Avoid ambiguous copies and deletes of differently cased filenames."""
    openvino, rknn = projects
    source = _write(openvino / "src/utils/Name.hpp", b"source")
    destination = _write(rknn / "cpp/utils/name.hpp", b"destination")
    assert main(_args(projects, "sync", "--from", "openvino", "--delete")) == 2
    assert "Case-only shared path conflict" in capsys.readouterr().err
    assert source.read_bytes() == b"source"
    assert destination.read_bytes() == b"destination"


def test_non_file_destination_fails_before_writing(
    projects: tuple[Path, Path], capsys: pytest.CaptureFixture[str]
) -> None:
    """Detect a directory occupying a shared file path before making changes."""
    openvino, rknn = projects
    _write(openvino / "src/global_vars.hpp", b"updated")
    _write(openvino / "src/utils/new.hpp")
    conflict = rknn / "cpp/utils/new.hpp"
    conflict.mkdir(parents=True)
    assert main(_args(projects, "sync", "--from", "openvino")) == 2
    assert "shared path is not a file" in capsys.readouterr().err
    assert (rknn / "cpp/global_vars.hpp").read_bytes() == b"// common\n"
    assert conflict.is_dir()


def test_unreadable_directory_does_not_delete_files(
    projects: tuple[Path, Path],
    monkeypatch: pytest.MonkeyPatch,
    capsys: pytest.CaptureFixture[str],
) -> None:
    """A traversal failure must abort sync before any optional deletion."""
    _, rknn = projects
    stale = _write(rknn / "cpp/utils/stale.hpp", b"keep this file")

    def fail_scan(path: Path, *, on_error: Callable[[OSError], None]) -> Never:
        """Simulate a source directory traversal failure."""
        on_error(PermissionError(f"Cannot scan {path}"))
        raise AssertionError("Traversal errors must be propagated")

    monkeypatch.setattr(Path, "walk", fail_scan)
    assert main(_args(projects, "sync", "--from", "openvino", "--delete")) == 2
    assert "Cannot scan" in capsys.readouterr().err
    assert stale.read_bytes() == b"keep this file"


def test_redirected_destination_is_rejected(
    projects: tuple[Path, Path], tmp_path: Path, capsys: pytest.CaptureFixture[str]
) -> None:
    """Do not overwrite files reached through symlinks outside the project."""
    openvino, rknn = projects
    _write(openvino / "src/utils/redirect.hpp", b"source")
    external = _write(tmp_path / "external.hpp", b"external")
    link = rknn / "cpp/utils/redirect.hpp"
    link.parent.mkdir(parents=True)
    try:
        link.symlink_to(external)
    except OSError as exc:
        pytest.skip(f"Symlink creation is unavailable: {exc}")
    assert main(_args(projects, "sync", "--from", "openvino")) == 2
    assert "redirected shared path" in capsys.readouterr().err
    assert external.read_bytes() == b"external"
