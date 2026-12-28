// Loaded only by the loopback launcher.
(() => {
  const el = id => document.getElementById(id);
  const dialog = el('lobby');
  let invite = location.hash.match(/^#join\/([\w-]{16})$/)?.[1];
  let session, timer, pending, generation = 0;
  const mode = () => el('rogues').getAttribute('aria-pressed') === 'true' ? 'rogues' : 'squads';
  const title = value => value === 'rogues' ? 'Rogues' : 'Squads';

  function send(data) {
    return fetch('/lobby', {
      method: 'POST', headers: {'Content-Type':'application/json'},
      body: JSON.stringify(data), keepalive: data.action === 'leave'
    }).then(response => response.json());
  }

  function leave() {
    generation++;
    pending = null;
    clearTimeout(timer);
    if (session) send({...session, action:'leave'}).catch(() => {});
    session = null;
  }

  function show(room) {
    el('roomSetup').hidden = true;
    el('roomState').hidden = false;
    el('roomTitle').textContent = title(room.mode) + (room.private ? ' · Private' : ' · Quick Play');
    el('inviteLabel').hidden = !room.private || room.locked || !room.cpus;
    const url = location.origin + '/#join/' + room.code;
    if (el('invite').value !== url) el('invite').value = url;
    el('members').replaceChildren(...room.members.map((name, i) => {
      const item = document.createElement('li');
      item.textContent = name + (room.private && !i ? ' (host)' : '');
      return item;
    }));
    el('lock').hidden = !room.private || !room.host || room.locked || room.members.length < 2;
    el('practice').hidden = !room.practice;
    const status = room.locked ? 'Roster locked. Shared matches are unavailable.'
      : room.members.length < 2 ? 'Waiting for another player.'
      : room.private ? 'Waiting for the host to lock the roster.'
      : 'Roster locks in ' + room.countdown + 's.';
    el('roomStatus').textContent = status + ' ' + room.cpus + ' CPU slots.';
  }

  async function request(action) {
    const current = generation;
    if (pending) {
      // A host can click Lock while a roster poll is in flight.
      if (action !== 'lock') return;
      await pending.catch(() => {});
      if (generation !== current || !session) return;
    }
    clearTimeout(timer);
    try {
      pending = send({action, mode:mode(), name:el('nickname').value, code:invite, ...session});
      const room = await pending;
      if (generation !== current) {
        if (room.token) send({action:'leave', code:room.code, token:room.token}).catch(() => {});
        return;
      }
      if (room.error) throw new Error(room.error);
      session = {code:room.code, token:room.token};
      if (!dialog.open) return leave();
      if (mode() !== room.mode) el(room.mode).click();
      show(room);
    } catch (error) {
      if (generation !== current) return;
      el('roomStatus').textContent = error.message;
      if (action === 'poll') {
        leave();
        el('roomSetup').hidden = false;
        el('roomState').hidden = true;
      }
    } finally {
      if (generation === current) {
        pending = null;
        if (session) timer = setTimeout(() => request('poll'), 1000);
      }
    }
  }

  function open() {
    el('cpu').setAttribute('aria-pressed', 'false');
    el('online').setAttribute('aria-pressed', 'true');
    el('roomTitle').textContent = invite ? 'Private invitation' : title(mode()) + ' · Online';
    el('roomSetup').hidden = false;
    el('roomState').hidden = true;
    el('quick').hidden = el('create').hidden = !!invite;
    el('join').hidden = !invite;
    el('roomStatus').textContent = '';
    dialog.showModal();
  }
  for (const action of ['create','join','quick','lock']) el(action).onclick = () => request(action);
  el('copyInvite').onclick = async () => {
    el('invite').select();
    try {
      await navigator.clipboard.writeText(el('invite').value);
      el('copyInvite').textContent = 'Copied';
      setTimeout(() => { el('copyInvite').textContent = 'Copy'; }, 1500);
    } catch { el('copyInvite').textContent = 'Select and copy'; }
  };
  el('online').onclick = open;
  el('cpu').onclick = () => el('start').focus();
  el('leave').onclick = () => dialog.close();
  el('practice').onclick = () => { dialog.close(); el('start').click(); };
  dialog.onclose = () => {
    leave();
    el('cpu').setAttribute('aria-pressed', 'true');
    el('online').setAttribute('aria-pressed', 'false');
    if (invite) {
      history.replaceState(null, '', '/');
      invite = undefined;
    }
  };
  window.addEventListener('pagehide', leave);
  if (invite) open();
})();
