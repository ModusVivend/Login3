"""Run after dotnet build. Requires a free local port 5187."""
import concurrent.futures
import json
import os
from pathlib import Path
import secrets
import socket
import sqlite3
import subprocess
import tempfile
import time
import urllib.request
import urllib.error
from contextlib import contextmanager

ROOT = Path(__file__).resolve().parents[1]
password = secrets.token_urlsafe(24)
opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))


def call(path, body=None, token='', expected=200):
    headers = {'Content-Type': 'application/json', 'Authorization': 'Bearer ' + token}
    data = json.dumps(body).encode() if body is not None else None
    request = urllib.request.Request('http://127.0.0.1:5187/' + path, data, headers)
    try:
        response = opener.open(request, timeout=10)
    except urllib.error.HTTPError as exc:
        response = exc
    with response:
        if expected is None:
            return response.status
        assert response.status == expected, (path, response.status, expected)
        return json.loads(response.read() or b'null')


@contextmanager
def server(folder):
    with socket.socket() as probe:
        probe.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        probe.bind(('127.0.0.1', 5187))
    proc = subprocess.Popen(['dotnet', ROOT / 'Api/bin/Debug/net10.0/Login3.Api.dll'],
                            env=dict(os.environ, LOGIN3_DATA=folder, LOGIN3_ADMIN_PASSWORD=password,
                                     Logging__LogLevel__Default='Warning'))
    try:
        for _ in range(120):
            if proc.poll() is not None:
                raise RuntimeError('API stopped')
            try:
                call('admin/pending', expected=401)
                break
            except urllib.error.URLError:
                time.sleep(.1)
        else:
            raise TimeoutError()
        yield
    finally:
        proc.terminate()
        proc.wait(timeout=10)


def credentials(name):
    return dict(username=name, password=password)


with tempfile.TemporaryDirectory() as folder:
    with server(folder):
        for name in ('alice', 'bob'):
            call('register', credentials(name), expected=204)
        call('register', credentials('Alice'), expected=409)
        call('login', credentials('alice'), expected=401)
        admin = call('login', credentials('admin'))['token']
        alice, bob = call('admin/pending', token=admin)
        decision = dict(version=0, approve=True)
        path = 'admin/review/' + str(alice['id'])
        with concurrent.futures.ThreadPoolExecutor(2) as pool:
            codes = list(pool.map(lambda _: call(path, decision, admin, None), range(2)))
        assert sorted(codes) == [204, 409]
        member = call('login', credentials('alice'))['token']
        call('admin/history', token=member, expected=403)
        call('logout', {}, admin, 204)
        call('admin/history', token=admin, expected=401)
        admin = call('login', credentials('admin'))['token']
        path = 'admin/review/' + str(bob['id'])
        reject = dict(version=0, approve=False)
        db = sqlite3.connect(Path(folder) / 'login3.db')
        db.execute("CREATE TRIGGER fail BEFORE INSERT ON Reviews BEGIN SELECT RAISE(ABORT,'test rollback'); END")
        call(path, reject, admin, 500)
        assert call('admin/pending', token=admin) == [bob]
        db.execute('DROP TRIGGER fail')
        db.close()
        call(path, reject, admin, 204)
        call('login', credentials('bob'), expected=401)
    with server(folder):
        call('admin/history', token=admin, expected=401)
        token = call('login', credentials('admin'))['token']
        assert call('admin/pending', token=token) == []
        assert [x['action'] for x in call('admin/history', token=token)] == ['rejected', 'approved']
        call('login', credentials('alice'))
print('PASS: registration, login, roles, concurrent review, logout, rollback, rejection, restart, history')
