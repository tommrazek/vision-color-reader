"""Offline verification of externally supplied archives. Never extract or run inputs."""
import argparse
import os
from hashlib import file_digest
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]


def verify(cache, names):
    lock = json.loads((ROOT/'sources.lock.json').read_text())
    archives = lock['archives']
    cache = Path(os.path.abspath(cache))
    if cache.resolve() != cache or cache.is_relative_to(ROOT) or not cache.is_dir():
        raise ValueError('Supply a separate archive directory without symlinks')
    for name in names or sorted(archives):
        if name not in archives or name != Path(name).name or name in ('.','..'):
            raise ValueError('Unknown input')
        path = cache/name
        expected = archives[name]['sha256']
        if not re.fullmatch('[a-f0-9]{64}',expected) or path.is_symlink() or not path.is_file():
            raise ValueError('Missing or invalid input for '+name)
        with path.open('rb') as f:
            if file_digest(f,'sha256').hexdigest() != expected:
                raise ValueError('Content mismatch for '+name)
        print('Verified',name)


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('cache',type=Path)
    cli.add_argument('names',nargs='*')
    args=cli.parse_args()
    verify(args.cache,args.names)
