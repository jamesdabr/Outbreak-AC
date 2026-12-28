"""Deterministic lobby checks with no network, browser or real-time waits."""
import unittest
from concurrent.futures import ThreadPoolExecutor

from tools.local.lobby import Lobby


class LobbyTest(unittest.TestCase):
    def setUp(self):
        self.now = 0
        self.lobby = Lobby(lambda: self.now)

    def enter(self, action='quick', mode='squads', **fields):
        return self.lobby.request(dict(action=action, mode=mode, **fields))

    def update(self, room, action='poll'):
        return self.enter(action, token=room['token'], code=room['code'])

    def test_private_access_and_host_transfer(self):
        host = self.enter('create', 'rogues', name='A')
        guest = self.enter('join', code=host['code'], name='B')
        self.assertEqual(guest['mode'], 'rogues')
        self.assertEqual(guest['cpus'], 30)
        self.assertNotEqual(host['code'], self.enter(mode='rogues')['code'])
        with self.assertRaises(ValueError):
            self.update(guest, 'lock')
        self.update(host, 'leave')
        self.assertTrue(self.update(guest)['host'])
        self.enter('join', code=host['code'])
        self.assertTrue(self.update(guest, 'lock')['locked'])
        with self.assertRaises(ValueError):
            self.enter('join', code=host['code'])

    def test_last_rogue_seat(self):
        host = self.enter('create', 'rogues')
        for i in range(31):
            state = self.enter('join', code=host['code'])
            self.assertEqual(state['cpus'], 30-i)
        with self.assertRaises(ValueError):
            self.enter('join', code=host['code'])

    def test_queue_and_countdown(self):
        first = self.enter()
        self.assertNotEqual(first['code'], self.enter(mode='rogues')['code'])
        with self.assertRaises(ValueError):
            self.enter('join', code=first['code'])
        second = self.enter()
        self.assertEqual(first['code'], second['code'])
        self.assertEqual(second['countdown'], 30)
        for self.now in (10, 20, 29):
            for player in (first, second):
                self.assertEqual(self.update(player)['countdown'], 30 - self.now)
        self.now = 30
        self.assertNotEqual(first['code'], self.enter()['code'])
        self.assertTrue(self.update(first)['locked'])

    def test_disconnect_cancels_then_offers_practice(self):
        first = self.enter()
        second = self.enter()
        self.now = 10
        self.update(first)
        self.now = 16
        self.assertIsNone(self.update(first)['countdown'])
        with self.assertRaises(ValueError):
            self.update(second)
        self.now = 30
        self.assertTrue(self.update(first)['practice'])
        replacement = self.enter()
        self.assertEqual(replacement['countdown'], 30)
        self.update(replacement, 'leave')
        self.assertIsNone(self.update(first)['countdown'])
        self.now = 50
        self.assertNotEqual(self.enter()['code'], first['code'])

    def test_concurrent_join_limit(self):
        with ThreadPoolExecutor(max_workers=8) as pool:
            rooms = list(pool.map(lambda _: self.enter(), range(17)))
        self.assertEqual(sorted({len(self.update(r)['members']) for r in rooms}), [1, 16])
        self.assertEqual(len({r['token'] for r in rooms}), 17)

    def test_invalid_requests(self):
        for data in ([], {'action': []}, {'action':'quick', 'mode':'desert'},
                     {'action':'join'}, {'action':'poll', 'token':'wrong'}):
            with self.assertRaises(ValueError):
                self.lobby.request(data)


if __name__ == '__main__':
    unittest.main()
