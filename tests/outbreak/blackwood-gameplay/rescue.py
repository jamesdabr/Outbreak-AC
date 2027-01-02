"""Use server arbitration, accepted hold time and completion in the native fixture."""


def configure(tmp, emit):
    # The lab controls deaths and has no packets. Keep the intervening live code.
    emit('revive', 'server.cpp',
         ('        int helper = t.life.helper;', '        packetbuf p(64, ENET_PACKET_FLAG_RELIABLE);'))
