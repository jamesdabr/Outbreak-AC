"""Validate matched trials and summarize the observable decisions."""

from collections import Counter
import csv
from hashlib import sha256
from io import StringIO
from itertools import combinations, product

STYLES = ("Aggressive", "Cautious", "Opportunistic", "Objective")
GROUPS = dict(S="Survival", I="Interaction in Rogues", T="Teamwork", E="Extraction")
CASES = [f"{group}{i:02}" for group in GROUPS for i in range(1, 11)]
SEEDS = range(100)
CONTROLS = {
    "S01": "Reduce three pursuers to two",
    "S07": "Remove the eight Walkers to the west",
    "S08": "Remove the standing ally",
    "S09": "Move the pursuing Walker from 18 to 15.5 units",
    "I02": "Remove the gunshot and dead Walker",
    "I03": "Keep the human stationary for all five observations",
    "I04": "Turn the human away from the bot",
    "I05": "Move the rifle from eight units to three",
    "I07": "Age the attack from 30 to 61 seconds",
    "I09": "Omit the human pact request",
    "T02": "Remove one of two idle Walkers",
    "T04": "Swap the two patients’ client slots",
    "T06": "Reduce bot health from 80 to 79",
    "T08": "Shift the teammate five units off the firing line",
    "E01": "Reduce three pursuers to two",
    "E02": "Increase two pursuers to three",
    "E03": "Make the bot the existing helper",
    "E04": "Move the rival from six to nine units",
    "E09": "Omit the two pursuers on the previous tick",
    "E10": "Require five seconds of defense instead of 60",
}
TACTICS = ("action", "fire", "aimed_at", "gun_id", "weapon", "destination_gun",
           "patient", "revive_intent", "loot", "pact_offer", "partner",
           "retreat_ms", "regroup_end_ms")
MOVEMENT = ("goal_x", "goal_y", "step_x", "step_y")


def summarize_encounters(path):
    models = ('standard', 'fast_walkers', 'low_accuracy', 'slow_survivors', 'six_rounds')
    areas = dict(C='Combat', H='Horde clearance', L='Looting', T='Teamwork', E='Boarding')
    expected = {(model, area+str(case), style, seed)
                for model, area, case, style in product(models, areas, range(1, 9), STYLES)
                for seed in range(100 if model == 'standard' else 25)}
    wins = Counter()
    with path.open(newline='') as stream:
        for row in csv.DictReader(stream):
            key = row['model'], row['id'], row['style'], int(row['seed'])
            if key not in expected or row['success'] not in ('0', '1'):
                raise ValueError(f'Invalid or duplicate encounter {key}')
            expected.remove(key)
            wins[key[0], key[1][0]] += int(row['success'])
    if expected:
        raise ValueError(f'Missing encounter {next(iter(expected))}')
    lines = ['32,000 simulated encounters. Success rates by condition',
             'Condition          ' + ''.join(f'{label:>17}' for label in areas.values())]
    for model in models:
        count = 3200 if model == 'standard' else 800
        lines.append(f'{model:<19}' + ''.join(f'{wins[model, area]/count:>17.1%}' for area in areas))
    return '\n'.join(lines)


def read_trials(raw):
    trials = {}
    for row in csv.DictReader(StringIO(raw)):
        case = row["id"]
        key = case, row["style"], int(row["seed"]), int(row["variant"])
        if None in row or not all(row.values()) or key in trials:
            raise ValueError(f"Malformed or duplicate trial {key}")
        if row["mode"] != ("Rogues" if case.startswith("I") else "Squads"):
            raise ValueError(f"Unexpected mode for {key}")
        trials[key] = row
    expected = set(product(CASES, STYLES, SEEDS, [0])) | set(product(CONTROLS, STYLES, SEEDS, [1]))
    if trials.keys() != expected:
        raise ValueError(f"Missing or unexpected trial, e.g. {next(iter(expected ^ trials.keys()))}")
    return trials


def describe(row):
    parts = [row["action"]]
    if row["fire"] != "none":
        parts.append("fire at " + row["fire"])
    if row["weapon"] == "draw":
        gun = row["destination_gun"]
        parts.append("draw " + {"1": "pistol", "6": "rifle"}.get(gun, gun))
    elif row["weapon"] != "ready":
        parts.append(row["weapon"])
    if row["patient"] != "-1":
        parts.append("client " + row["patient"])
    if row["pact_offer"] != "-1":
        parts.append("prompt")
    if row["partner"] != "-1":
        parts.append("pact with " + ("human" if row["partner"] == "0" else "CPU"))
    if int(row["regroup_end_ms"]):
        parts.append(f'{int(row["retreat_ms"]) / 1000:g}s retreat')
    return " + ".join(parts)


def signature(row, fields):
    return tuple(row[k] for k in fields)


def summarize(raw):
    trials = read_trials(raw)

    def cell(case, style, variant):
        counts = Counter(describe(trials[case, style, seed, variant]) for seed in SEEDS)
        if len(counts) == 1:
            return next(iter(counts))
        return " / ".join(f"{count}× {text}" for text, count in counts.most_common())

    def agree(case, seed, fields, styles=STYLES):
        return len({signature(trials[case, s, seed, 0], fields) for s in styles}) == 1

    def unanimous(fields):
        return sum(all(agree(case, seed, fields) for seed in SEEDS) for case in CASES)

    lines = [
        "# Blackwood Solo decision observations", "",
        f"All four styles chose the same action for every matched seed in **{unanimous(('action',))} of 40** cases. "
        f"With firing, equipment, rescue, pacts and timers included, they agreed in **{unanimous(TACTICS)} of 40**.", "",
        "Each cell covers 100 seeds. A single entry applies to all 100. "
        "Fire means a shot was requested. A prompt is the human’s pact option. "
        "A pact identifies an existing or newly formed partnership. "
        "Retreat times exclude the four-second regroup window used before extraction.", "",
        "## Agreement across the 4,000 matched decisions per pair", "",
        "| Personality pair | Same tactical decision | Also same goal and movement input |",
        "| --- | ---: | ---: |",
    ]
    for pair in combinations(STYLES, 2):
        rates = []
        for fields in (TACTICS, TACTICS + MOVEMENT):
            n = sum(agree(c, seed, fields, pair) for c, seed in product(CASES, SEEDS))
            rates.append(f"{n:,} ({n / (len(CASES) * len(SEEDS)):.2%})")
        lines.append(f"| {' and '.join(pair)} | {' | '.join(rates)} |")

    def table(title, cases, variant):
        heading = "Changed condition" if variant else "Situation"
        lines.extend(["", "## " + title, "",
                      f"| ID | {heading} | " + " | ".join(STYLES) + " |", "| --- " * 6 + "|"])
        for case in cases:
            name = CONTROLS[case] if variant else trials[case, STYLES[0], 0, 0]["scene"]
            cells = [cell(case, style, variant) for style in STYLES]
            lines.append(f"| {case} | {name} | " + " | ".join(cells) + " |")

    for group, title in GROUPS.items():
        table(title, [c for c in CASES if c[0] == group], 0)
    table("Paired controls excluded from the agreement rates", CONTROLS, 1)
    lines.extend(["", f"Full CSV digest for {len(trials):,} trials (SHA-256) "
                  f"`{sha256(raw.encode()).hexdigest()}`", ""])
    return "\n".join(lines)
