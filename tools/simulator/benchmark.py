#!/usr/bin/env python3
"""Measure each accepted local game in its own process, with isolated test saves."""
import argparse
import hashlib
import json
import platform
from pathlib import Path
import re
import subprocess
import tempfile
from datetime import datetime, timezone


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--console', type=Path, required=True)
    parser.add_argument('--games', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--ticks', type=int, default=3600)
    args = parser.parse_args()
    if not 1 <= args.ticks <= 100000:
        parser.error('--ticks must be 1..100000')
    args.output.mkdir(parents=True, exist_ok=True)
    console, games, output = (p.resolve() for p in (args.console, args.games, args.output))
    records = []
    with tempfile.TemporaryDirectory(prefix='pixelica-benchmark-') as saves:
        base = [str(console), '--games', str(games), '--save-root', saves, '--reports', str(output)]
        catalog = subprocess.run(base + ['--hidden'], capture_output=True, text=True, check=True, timeout=30)
        match = re.search(r'console: games=(\d+)', catalog.stdout)
        if not match:
            raise RuntimeError('Console did not return a catalog count')
        for index in range(int(match[1])):
            run = subprocess.run(base + ['--benchmark', str(args.ticks), '--select', str(index)],
                                 capture_output=True, text=True, timeout=max(120, args.ticks))
            report_match = re.search(r'console: report=(.+) samples=', run.stdout)
            if run.returncode or not report_match:
                raise RuntimeError(f'Game {index} failed: {run.stdout}\n{run.stderr}')
            report_path = Path(report_match[1])
            data = json.loads(report_path.read_text())
            if data['samples'] != args.ticks:
                raise RuntimeError(f'Incomplete report: {report_path}')
            # IDs, not folder names, identify packages.
            package = next((p.parent for p in games.glob('*/game.ini')
                            if f"id={data['game_id']}" in p.read_text().splitlines()), None)
            if package:
                data['package_bytes'] = sum(p.stat().st_size for p in package.rglob('*') if p.is_file())
                data['package_sha256'] = {str(p.relative_to(package)): hashlib.sha256(p.read_bytes()).hexdigest()
                                           for p in sorted(package.rglob('*')) if p.is_file()}
            data['report'] = report_path.name
            records.append(data)
            print(f"{data['game_id']}: mean={data['total_mean_ms']:.3f} ms, p95<={data['p95_upper_ms']:.1f} ms", flush=True)
    result = {'measured_at': datetime.now(timezone.utc).isoformat(),
              'machine': platform.platform(), 'architecture': platform.machine(),
              'cpu_count': __import__('os').cpu_count(),
              'console_sha256': hashlib.sha256(console.read_bytes()).hexdigest(),
              'limitations': 'Neutral input initial scene only. Excludes SDL presentation, pacing, and worst-case gameplay. '
                             'Existing native game binaries; optimization flags unknown. No hardware minimum inferred. '
                             'Memory is sampled whole-process RSS. Independent processes; temporary fresh saves deleted.',
              'games': records}
    destination = output / 'summary.json'
    temporary = destination.with_suffix('.tmp')
    temporary.write_text(json.dumps(result, indent=2, ensure_ascii=False) + '\n')
    temporary.replace(destination)
    print(destination)


if __name__ == '__main__':
    main()
