"""Summarize matched room JSONL files without treating ticks as independent games."""
from collections import Counter
import json
import math
from pathlib import Path
from statistics import median
import sys


def read(path):
    rooms = {}
    for line in Path(path).read_text().splitlines():
        r = json.loads(line)
        key = (r['town'], r['density'], r['seed'])
        if key in rooms:
            raise ValueError(f'Duplicate room {key}')
        rooms[key] = r
    if not rooms:
        raise ValueError(f'No rooms in {path}')
    return rooms


def summarize(rooms):
    rows = list(rooms.values())
    def total(k):
        return sum(r[k] for r in rows)

    def ratio(n, d):
        return f'{n}/{d} ({100*n/d:.1f}%)' if d else '–'

    def sample(time):
        counts = [s[1]+s[2] for r in rows for s in r['snapshots'] if s[0]==time]
        return f'{sum(counts)/len(rows):.2f}'

    def aggregate(key):
        return sum((Counter(r[key]) for r in rows), Counter())

    stats = {'Rooms':len(rows)}
    if 'openingMs' in rows[0]:
        stats['First-minute wipe'] = ratio(sum(bool(r['wipes']) for r in rows),len(rows))
        stats['Squads eliminated'] = sum(len(r['wipes']) for r in rows)
        stats['Loaded by 10 s'] = ratio(sum(t<=10000 for r in rows for t in r['armed']),16*len(rows))
        stats['Downs'] = total('down')
        stats['Deaths'] = total('death')
        stats['Mean standing + down at 60 s'] = sample(60000)
        return stats
    for name, key in [('Follower-seconds >42','fixed'), ('Gather >42','early'), ('Director samples >42','formation')]:
        f = aggregate(key)
        stats[name] = ratio(f['far'], f['samples'])
    f = aggregate('fixed')
    stats['Mean follower distance'] = f"{f['sum']/f['samples']:.1f}" if f['samples'] else '–'
    stats['Max follower distance'] = round(max(r['fixed']['max'] for r in rows))
    stats['Separation on fallback before exit'] = ratio(aggregate('splits')['horde fallback'],sum(aggregate('splits').values()))
    stats['Downs with a standing teammate within 65'] = ratio(total('near'), total('down'))
    stats['Within 6'] = ratio(total('withinReach'), total('down'))
    for k in ('assign','cancel','cover','channels','revives','death'):
        stats[k] = total(k)
    stats['Finishes within 2 s'] = ratio(total('fast'), total('finishes'))
    stats['Initial loaded gun'] = ratio(sum(len(r['armed']) for r in rows),16*len(rows))
    times = sorted(t for r in rows for t in r['rearmed'])
    stats['Loaded after return'] = ratio(len(times), total('returns'))
    stats['Rearmed in 15 s'] = ratio(sum(t<=15000 for t in times), total('returns'))
    if times:
        stats['Median / p90 / max seconds, observed returns'] = (
            f'{median(times)/1000:.1f} / {times[math.ceil(.9*len(times))-1]/1000:.1f} / {times[-1]/1000:.1f}')
    for k in ('shots','kills','pvp','teamDamage'):
        stats[k] = total(k)
    hp = sum(v['hp'] for r in rows for v in r['byKind'].values())
    stats['Walker share of infected damage'] = ratio(sum(r['byKind']['Walker']['hp'] for r in rows),hp)
    for k in ('Stalker','Screamer','Brute','Apex'):
        s = sum((Counter(r['byKind'][k]) for r in rows),Counter())
        stats[k+' spawns / attempts / damage / redirects'] = ' / '.join(str(s[n]) for n in ('spawns','attempts','hp','redirects'))
    stats['First-minute wipe'] = ratio(sum(bool(r['wipes']) and r['wipes'][0][0]<=60000 for r in rows),len(rows))
    stats['Mean standing + down at 1 / 4 / 8 min'] = ' / '.join(sample(t*60000) for t in (1,4,8))
    stats['Exit deaths by cause'] = dict(sorted(aggregate('exitDeaths').items()))
    stats['Max deaths within 5 s on exit'] = max(r['peakLoss5s'] for r in rows)
    stats['Ring entrants'] = total('entrants')
    stats['Rooms with extraction'] = ratio(sum(r['winners']>0 for r in rows),len(rows))
    stats['Seats filled'] = ratio(total('winners'),total('seats'))
    for i,name in enumerate(('Think deadlines','Route goal changes')):
        stats[name+' per simulated second'] = round(1000*sum(r['work'][i] for r in rows)/total('end'),2)
    stats['Maximum Walkers'] = max(r['peak'] for r in rows)
    for key in ('ticks','spawn'):
        s = aggregate(key)
        stats[key+' mean ms'] = round(s['ms']/s['n'],3) if s['n'] else '–'
        p99 = [r[key]['p99'] for r in rows if r[key]['n']]
        stats[key+' median room p99 ms'] = round(median(p99),2) if p99 else '–'
        stats[key+' >50 ms'] = ratio(s['over50'],s['n'])
    return stats


if __name__=='__main__':
    if len(sys.argv)!=3:
        raise SystemExit('usage: compare.py BEFORE/match.jsonl AFTER/match.jsonl')
    before, after = map(read, sys.argv[1:])
    if before.keys()!=after.keys() or any(before[k][f]!=after[k][f] for k in before for f in ('rolls','starts')):
        raise ValueError('Room keys, Director seeds and starting positions must match')
    if len({'openingMs' in r for r in [*before.values(),*after.values()]}) != 1:
        raise ValueError('Cannot compare truncated openings with complete rooms')
    a,b = summarize(before), summarize(after)
    print('| Measure | Before | After |\n|---|---:|---:|')
    for label in dict.fromkeys([*a,*b]):
        print(f"| {label} | {a.get(label,'–')} | {b.get(label,'–')} |")
