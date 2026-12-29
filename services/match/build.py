"""Compile the embedded Blackwood simulation for a Node-hosted room."""
import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

from tools.content import checkpoint
from tools.content.pack import write_routes
from web.solo.build import CFG, PORTS, compile_objects


def build(out):
    out.mkdir(parents=True, exist_ok=True)
    objects = compile_objects(out, authority=True)
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        pack = Path(tmp) / 'pack'
        (pack / 'packages/textures').mkdir(parents=True)
        write_routes(pack / 'checkpoint.routes', *checkpoint.generate(pack / 'packages/maps', Path(tmp) / 'map.svg'))
        (pack / 'packages/maps/blackwood_checkpoint.cfg').unlink()
        shutil.rmtree(pack / 'packages/textures')
        subprocess.run(['em++', *map(str, objects), *PORTS, *CFG['link'],
                        '-sMODULARIZE=1', '-sENVIRONMENT=node', '-sINVOKE_RUN=0',
                        '--profiling-funcs', '--embed-file', str(pack) + '@/outbreak',
                        '-o', 'engine.cjs'], cwd=out, check=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    build(parser.parse_args().directory.resolve())
