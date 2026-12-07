import json
from pathlib import Path
import subprocess
import sys
import tempfile

console, games, runner = sys.argv[1:]
with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    subprocess.run([sys.executable, runner, '--console', console, '--games', games,
                    '--output', str(root), '--ticks', '8'], check=True, timeout=60)
    summary = json.loads((root / 'summary.json').read_text())
    assert summary['games']
    for record in summary['games']:
        assert record['samples'] == 8
        assert record['total_max_ms'] >= record['total_mean_ms'] >= 0
        assert abs(record['game_mean_ms'] + record['lower_mean_ms'] - record['total_mean_ms']) < 0.00001
        assert 0 <= record['over_16_667_ms'] <= 8
        assert record['process_sampled_peak_rss_bytes'] >= record['process_baseline_rss_bytes']
        assert record['package_bytes'] > 0
        assert (root / record['report']).is_file()
    # Second session creates a separate report instead of replacing the first.
    count = len(list(root.glob('moonlight-*.json')))
    subprocess.run([sys.executable, runner, '--console', console, '--games', games,
                    '--output', str(root), '--ticks', '2'], check=True, timeout=60)
    assert len(list(root.glob('moonlight-*.json'))) == count + 1
