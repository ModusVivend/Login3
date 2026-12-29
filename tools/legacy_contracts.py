"""Inventory literal legacy TCP commands without executing either application."""
import argparse
import re
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REPORT = ROOT / 'docs/legacy-commands.md'


def inventory():
    client = defaultdict(list)
    server = {}
    for path in sorted((ROOT / 'Login3').glob('*.cpp')):
        for n, line in enumerate(path.read_text('utf-8-sig').splitlines(), 1):
            code = line.split('//', 1)[0]
            match = re.search(r'"([A-Z][A-Z_0-9]+)(?:\||\\n|")', code)
            if match and re.search(r'(?i)(?:\w*request\s*[=(]|oss\s*<<)', code[:match.start()]):
                client[match[1]].append(f'{path.name}:{n}')
    path = ROOT / 'Login3ServerWinForm/NetworkServer.cs'
    dispatch = False
    for n, line in enumerate(path.read_text('utf-8-sig').splitlines(), 1):
        if 'private string ProcessCommand(' in line:
            dispatch = True
        if dispatch and 'public void Stop(' in line:
            break
        match = re.match(r'\s*if\s*\(op == "([A-Z_0-9]+)"', line)
        if dispatch and match:
            server[match[1]] = n
    if not server or not client:
        raise ValueError('未找到命令，请检查旧代码路径或解析规则')
    return client, server


def render():
    client, server = inventory()
    common = client.keys() & server.keys()
    lines = ['# 旧版 TCP 命令对照', '',
             f'客户端 {len(client)} 个请求名，服务端 {len(server)} 个分支，双方同名 {len(common)} 个。',
             '', '由 `python3 tools/legacy_contracts.py` 生成。行号对应 Login3 下的 cpp 和 Login3ServerWinForm/NetworkServer.cs。仅扫描常见单行请求字面量与分发条件，动态拼接、注释和未调用代码可能影响结果。同名不代表参数一致或可用。', '',
             '| 命令 | 客户端位置 | 服务端行 | 状态 |', '|---|---|---|---|']
    for name in sorted(client.keys() | server.keys()):
        state = '同名' if name in common else ('仅客户端' if name in client else '仅服务端')
        lines.append(f'| `{name}` | {", ".join(client.get(name, [])) or "—"} | {server.get(name, "—")} | {state} |')
    return '\n'.join(lines) + '\n'


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    report = render()
    if args.check:
        if not REPORT.exists() or REPORT.read_text('utf-8') != report:
            raise SystemExit('命令清单已过期，请重新生成并审查差异')
    else:
        REPORT.write_text(report, encoding='utf-8')
