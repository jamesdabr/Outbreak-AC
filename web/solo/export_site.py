"""Stage only the files exposed by the Solo server, including its web stamp."""
import argparse
from pathlib import Path
import re
import shutil
import tempfile

from .site_files import response_prefix, site_routes


def player_page(html):
    start, end = '<!-- local:start -->', '<!-- local:end -->'
    page, count = re.subn(start + '.*?' + end, '', html, flags=re.S)
    if not count or start in page or end in page or count != html.count(start):
        raise ValueError('Invalid local menu regions')
    return re.sub(r'^#menu\.desert:before\{[^}]*\}\n', '', page, flags=re.M)


def export_site(bundle, output):
    if output.exists() or output.is_symlink():
        raise FileExistsError(f'Refusing to replace {output}')
    profile = bundle / 'profile'
    if not profile.is_file() or profile.read_text() != 'player':
        raise ValueError('Export requires a completed player build')
    routes = site_routes(bundle)
    output.parent.mkdir(parents=True, exist_ok=True)
    # A failed copy must never leave a partially publishable site.
    with tempfile.TemporaryDirectory(dir=output.parent) as scratch:
        site = Path(scratch) / 'site'
        for url, (source, _) in routes.items():
            if source.is_symlink() or not source.is_file() or not source.stat().st_size:
                raise ValueError(f'Missing, empty or linked site input: {source}')
            target = site / (url[1:] or 'index.html')
            target.parent.mkdir(parents=True, exist_ok=True)
            with source.open('rb') as src, target.open('xb') as dst:
                dst.write(response_prefix(url))
                if url == '/':
                    dst.write(player_page(src.read().decode()).encode())
                else:
                    shutil.copyfileobj(src, dst)
        site.rename(output)
    print(f'Staged {len(routes)} Solo files in {output}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('bundle', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    export_site(args.bundle, args.output)
