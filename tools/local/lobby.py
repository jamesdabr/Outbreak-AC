"""Loopback lobby prototype. A locked roster has no gameplay transport yet."""
from dataclasses import dataclass, field
from math import ceil
from secrets import token_urlsafe
from threading import Lock
from time import monotonic

from tools.content.catalog import ROSTERS as CAPACITY

COUNTDOWN = 30
LEASE = 15


@dataclass
class Room:
    mode: str
    private: bool
    members: dict = field(default_factory=dict)
    deadline: float | None = None
    locked: bool = False

    def update(self, now):
        if self.private or self.locked:
            return
        if len(self.members) < 2:
            self.deadline = None
        elif self.deadline is None:
            self.deadline = now + COUNTDOWN
        elif now >= self.deadline:
            self.locked = True

    @property
    def open(self):
        return not self.locked and len(self.members) < CAPACITY[self.mode]


class Lobby:
    def __init__(self, clock=monotonic):
        self.clock = clock
        self.rooms = {}
        self.mutex = Lock()

    def request(self, data):
        if not isinstance(data, dict) or not all(isinstance(v, str) for v in data.values()):
            raise ValueError('Expected text fields.')
        with self.mutex:
            now = self.clock()
            for code, room in list(self.rooms.items()):
                for token, (_, _, seen) in list(room.members.items()):
                    if now - seen >= LEASE:
                        del room.members[token]
                if not room.members:
                    del self.rooms[code]
                else:
                    room.update(now)
            return self._apply(data, now)

    def _apply(self, data, now):
        action = data.get('action')
        code, token = data.get('code'), data.get('token')
        room = self.rooms.get(code)
        if action in ('quick', 'create', 'join'):
            name = data.get('name', '').strip()[:20] or 'Survivor'
            if action == 'join':
                if not room or not room.private or not room.open:
                    raise ValueError('Invite expired, full or locked.')
            else:
                mode = data.get('mode')
                if mode not in CAPACITY:
                    raise ValueError('Unknown mode.')
                for code, room in self.rooms.items():
                    if action == 'quick' and not room.private and room.mode == mode and room.open:
                        break
                else:
                    code = token_urlsafe(12)
                    room = self.rooms[code] = Room(mode, action == 'create')
            token = token_urlsafe(18)
            room.members[token] = (name, now, now)
        else:
            if not room or token not in room.members:
                raise ValueError('Session expired. Rejoin the lobby.')
            name, joined, _ = room.members[token]
            if action == 'leave':
                del room.members[token]
                if not room.members:
                    del self.rooms[code]
                else:
                    room.update(now)
                return {}
            if action == 'lock':
                if not room.private or token != next(iter(room.members)) or len(room.members) < 2:
                    raise ValueError('Only the host can lock a room with two or more players.')
                room.locked = True
            elif action != 'poll':
                raise ValueError('Unknown action.')
            room.members[token] = (name, joined, now)

        room.update(now)
        return dict(code=code, token=token, mode=room.mode, private=room.private,
                    members=[m[0] for m in room.members.values()], host=token == next(iter(room.members)),
                    locked=room.locked, cpus=CAPACITY[room.mode] - len(room.members),
                    countdown=None if room.deadline is None else max(0, ceil(room.deadline - now)),
                    practice=not room.private and not room.locked and len(room.members) == 1
                    and now - room.members[token][1] >= COUNTDOWN)
