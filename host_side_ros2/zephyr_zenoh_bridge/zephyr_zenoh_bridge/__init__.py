"""ROS 2 to Zenoh prototype bridge package."""

from __future__ import annotations

import sys
from pathlib import Path


def _inject_local_host_venv() -> None:
	version_dir = f"python{sys.version_info.major}.{sys.version_info.minor}"

	for parent in Path(__file__).resolve().parents:
		candidate = parent / ".host_venv" / "lib" / version_dir / "site-packages"
		if candidate.is_dir():
			candidate_str = str(candidate)
			if candidate_str not in sys.path:
				sys.path.insert(0, candidate_str)
			return


_inject_local_host_venv()
