"""Identify local Solo code without including paths, branch names or user data."""
from pathlib import Path
import os
import re
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def revision(*paths):
    source = os.environ.get('OUTBREAK_REVISION', '')
    if re.fullmatch(r'[a-f0-9]{7,40}', source):
        return source[:12]

    def git(*args):
        return subprocess.check_output(['git', *args], cwd=ROOT, stderr=subprocess.DEVNULL,
                                       text=True).strip()
    try:
        head = git('rev-parse', '--short=12', 'HEAD')
        changes = git('status', '--porcelain', '--untracked-files=normal', '--', *paths)
        return head + ('+local' if changes else '')
    except (OSError, subprocess.CalledProcessError):
        return 'unknown'
