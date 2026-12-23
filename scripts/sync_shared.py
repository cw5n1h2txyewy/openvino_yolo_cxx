#!/usr/bin/env python3
# /// script
# requires-python = ">=3.12"
# dependencies = []
# ///
"""Check and synchronize common C/C++ sources in the OpenVINO and RKNN demos."""

from __future__ import annotations

import argparse
import shutil
import sys
import tempfile
from collections.abc import Sequence
from dataclasses import dataclass
from pathlib import Path
from typing import Literal

ProjectName = Literal["openvino", "rknn"]
CPP_SUFFIXES = frozenset(
    {
        ".c",
        ".cc",
        ".cpp",
        ".cxx",
        ".h",
        ".hh",
        ".hpp",
        ".hxx",
        ".inl",
        ".ipp",
        ".tpp",
        ".ixx",
        ".cppm",
    }
)


def _raise_scan_error(error: OSError) -> None:
    """Abort traversal rather than treating an unreadable directory as empty."""
    raise error


@dataclass(frozen=True)
class Project:
    """Describe the location of one project's shared sources and entry point."""

    name: ProjectName
    root: Path
    source: Path
    main: Path

    def path_for(self, relative: str) -> Path:
        """Resolve a shared file without following a symlink or junction."""
        path = self.main if relative == "main.cpp" else self.source / relative
        if path.resolve() != path:
            raise ValueError(f"{self.name}: redirected shared path: {path}")
        if path.exists() and not path.is_file():
            raise ValueError(f"{self.name}: shared path is not a file: {path}")
        return path

    def shared_files(self) -> set[str]:
        """List shared C/C++ paths; omit the backend-specific yolo directory."""
        paths: set[str] = set()
        for directory, subdirs, files in self.source.walk(on_error=_raise_scan_error):
            if directory == self.source and "yolo" in subdirs:
                subdirs.remove("yolo")
            for name in subdirs + files:
                path = directory / name
                relative = path.relative_to(self.source)
                if relative.parts[0] == "yolo":
                    continue
                if path.is_symlink() or path.is_junction():
                    raise ValueError(f"{self.name}: redirected shared path: {path}")
                if name in files and path.suffix.lower() in CPP_SUFFIXES:
                    if not path.is_file():
                        raise ValueError(
                            f"{self.name}: shared path is not a file: {path}"
                        )
                    if relative.as_posix() == "main.cpp" and path != self.main:
                        raise ValueError(f"{self.name}: ambiguous entry point: {path}")
                    paths.add(relative.as_posix())
        if self.main.is_file() or self.main.is_symlink():
            paths.add("main.cpp")
        return paths


@dataclass(frozen=True)
class Difference:
    """Describe one unequal or missing common file in the two projects."""

    relative: str
    openvino: Path
    rknn: Path
    openvino_present: bool
    rknn_present: bool

    def description(self) -> str:
        """Return a concise human-readable difference description."""
        if self.openvino_present and self.rknn_present:
            return "different"
        if self.openvino_present:
            return "missing in RKNN"
        if self.rknn_present:
            return "missing in OpenVINO"
        return "missing in both projects"


def _load_project(name: ProjectName, root: Path) -> Project:
    """Validate a project layout and return its absolute source paths."""
    root = root.resolve()
    source = root / ("src" if name == "openvino" else "cpp")
    build_file = (root if name == "openvino" else source) / "CMakeLists.txt"
    if not source.is_dir() or not build_file.is_file():
        raise ValueError(
            f"{name}: expected source directory and CMakeLists.txt under {root}"
        )
    if source.resolve() != source:
        raise ValueError(f"{name}: source directory is redirected: {source}")
    main = (root if name == "openvino" else source) / "main.cpp"
    return Project(name, root, source, main)


def _compare(openvino: Project, rknn: Project) -> tuple[int, list[Difference]]:
    """Compare the union of shared file paths byte for byte.

    Entries with different filename casing are rejected because they are
    ambiguous on Windows and can otherwise overwrite each other during sync.

    Returns:
        Total number of shared paths and the unequal or missing entries.
    """
    openvino_files = openvino.shared_files()
    rknn_files = rknn.shared_files()
    paths = sorted(openvino_files | rknn_files | {"main.cpp"})
    if len({path.casefold() for path in paths}) != len(paths):
        raise ValueError(
            "Case-only shared path conflict; align the filenames before syncing"
        )

    differences: list[Difference] = []
    for relative in paths:
        ov_path = openvino.path_for(relative)
        rk_path = rknn.path_for(relative)
        ov_present = relative in openvino_files
        rk_present = relative in rknn_files
        if ov_present and rk_present and ov_path.read_bytes() == rk_path.read_bytes():
            continue
        differences.append(
            Difference(relative, ov_path, rk_path, ov_present, rk_present)
        )
    return len(paths), differences


def _report(count: int, differences: list[Difference]) -> int:
    """Print the comparison and return 1 when any shared file differs."""
    for difference in differences:
        print(f"[{difference.description()}] {difference.relative}")
    print(
        f"Shared files: {count}, identical: {count - len(differences)}, differences: {len(differences)}"
    )
    return int(bool(differences))


def _copy_file(source: Path, destination: Path) -> None:
    """Replace a destination atomically after copying into a sibling temporary file."""
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=destination.parent, delete=False) as temporary:
        temporary_path = Path(temporary.name)
    try:
        shutil.copyfile(source, temporary_path)
        shutil.copymode(source, temporary_path)
        temporary_path.replace(destination)
    finally:
        temporary_path.unlink(missing_ok=True)


def _sync(
    differences: list[Difference],
    source: ProjectName,
    *,
    dry_run: bool,
    delete: bool,
) -> int:
    """Copy unequal files from the chosen source and optionally remove stale files.

    A missing source entry point is never removed. Other destination-only files
    are retained unless the caller explicitly enables deletion. A dry run
    reports every planned action without changing either project.

    Args:
        differences: Differences found before synchronization.
        source: Authoritative project whose files should be copied.
        dry_run: Preview the actions without writing or deleting any file.
        delete: Remove common destination files absent from the source.

    Returns:
        Zero if all differences are addressed, one if any are retained.
    """
    destination = "rknn" if source == "openvino" else "openvino"
    print(f"{'Dry run' if dry_run else 'Sync'}: {source} -> {destination}")
    copied = removed = retained = 0
    for difference in differences:
        if source == "openvino":
            src, dst = difference.openvino, difference.rknn
            src_present, dst_present = (
                difference.openvino_present,
                difference.rknn_present,
            )
        else:
            src, dst = difference.rknn, difference.openvino
            src_present, dst_present = (
                difference.rknn_present,
                difference.openvino_present,
            )

        if src_present:
            print(f"[{'update' if dst_present else 'add'}] {difference.relative}")
            if not dry_run:
                _copy_file(src, dst)
            copied += 1
        elif delete and dst_present and difference.relative != "main.cpp":
            print(f"[delete] {difference.relative}")
            if not dry_run:
                dst.unlink()
            removed += 1
        else:
            print(f"[retained; missing in source] {difference.relative}")
            retained += 1

    print(
        f"{'Planned' if dry_run else 'Applied'} copies: {copied}, deletions: {removed}, unresolved: {retained}"
    )
    return int(retained != 0)


def _parse_args(argv: Sequence[str] | None) -> argparse.Namespace:
    """Parse and validate direction and mode before touching source files."""
    default_openvino = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("check", "sync"), nargs="?", default="check")
    parser.add_argument("--openvino-dir", type=Path, default=default_openvino)
    parser.add_argument(
        "--rknn-dir",
        type=Path,
        help="Defaults to the sibling rknn_yolo11_standalone directory",
    )
    parser.add_argument(
        "--from",
        dest="source",
        choices=("openvino", "rknn"),
        help="Authoritative source project for sync",
    )
    parser.add_argument(
        "--dry-run", action="store_true", help="Preview sync without writing files"
    )
    parser.add_argument(
        "--delete",
        action="store_true",
        help="Also delete destination-only common files",
    )
    args = parser.parse_args(argv)
    if args.action == "sync" and args.source is None:
        parser.error("sync requires --from openvino or --from rknn")
    if args.action == "check" and (args.source or args.dry_run or args.delete):
        parser.error("--from, --dry-run and --delete require sync")
    return args


def main(argv: Sequence[str] | None = None) -> int:
    """Run the CLI and return 0 for success, 1 for differences, or 2 for errors."""
    args = _parse_args(argv)
    try:
        openvino = _load_project("openvino", args.openvino_dir)
        rknn_root = args.rknn_dir or openvino.root.parent / "rknn_yolo11_standalone"
        rknn = _load_project("rknn", rknn_root)
        if openvino.root == rknn.root:
            raise ValueError("OpenVINO and RKNN must be different project directories")

        count, differences = _compare(openvino, rknn)
        if args.action == "check":
            return _report(count, differences)

        result = _sync(
            differences, args.source, dry_run=args.dry_run, delete=args.delete
        )
        if args.dry_run:
            return result
        return _report(*_compare(openvino, rknn))
    except (OSError, ValueError, RuntimeError) as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
