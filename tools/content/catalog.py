"""Source order is also the engine's Walker variant index and local preview order."""
import json
import math
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
MANIFESTS = ROOT / 'assets/manifests'


def read_walkers(catalog):
    # Predators have corresponding behavior IDs in the engine. A skin alone
    # cannot add a new behavior or change that ordering.
    if catalog['predators'] != ['stalker', 'screamer', 'brute', 'apex']:
        raise ValueError('Predator IDs must match the engine')
    walkers = {}
    for spec in catalog['walkers']:
        name, label, scale = spec['id'], spec['label'], spec['scale']
        if (not re.fullmatch(r'[a-z][a-z0-9_]{0,27}', name) or name in walkers
                or name in (*catalog['predators'], 'crawler') or not label.strip()
                or spec['uv'] not in ('farmhand', 'civic', 'industrial')
                or len(scale) != 3 or not all(math.isfinite(v) and v > 0 for v in scale)):
            raise ValueError(f'Invalid or duplicate Walker definition: {name}')
        walkers[name] = spec
    # The Screamer encounter renders the second and third models as escorts.
    if len(walkers) < 3:
        raise ValueError('The Screamer preview needs at least three Walker models')
    if catalog['crawlerSkin'] not in walkers:
        raise ValueError('Crawler skin must reference a registered Walker')
    return walkers


INFECTED = json.loads((MANIFESTS / 'infected.json').read_text())
WALKERS = read_walkers(INFECTED)
PREDATORS = tuple(INFECTED['predators'])
ROSTERS = json.loads((MANIFESTS / 'rosters.json').read_text())


def sprite_paths():
    names = json.loads((MANIFESTS / 'sprites.json').read_text())
    if not isinstance(names, list) or len(set(names)) != len(names):
        raise ValueError('Expected a list of unique sprite filenames')
    for name in names:
        if not re.fullmatch(r'[a-z0-9_-]+\.png', name):
            raise ValueError(f'Invalid sprite name: {name}')
        yield ROOT / 'assets/sprites' / name
