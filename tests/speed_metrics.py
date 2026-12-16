"""Extract the most recent pair of 14.1 or 14.2 speed sweeps."""
import sys
import csv
import json
from pathlib import Path
from statistics import median

root = Path(__file__).resolve().parents[1]
out = root / 'documentation'
version='142' if '--142' in sys.argv else '141'
rates=[1,2,4,10,50,100]+([0] if version=='142' else [])
runs = sorted((root / 'build').glob(f"speed{version}-render-20*"))[-2:]
assert len(runs) == 2
rows = []
for path in runs:
    log = (path / 'godot.log').read_text(encoding='utf-8')
    assert 'XY_SMOKE PASS' in log and 'SCRIPT ERROR' not in log
    with (path / 'process.csv').open(encoding='utf-8-sig') as src:
        samples = list(csv.DictReader(src))
    for line in log.splitlines():
        if not line.startswith("XY_SPEED "):
            continue
        r = json.loads(line[len("XY_SPEED "):])
        data = [i for i in samples if i['phase'] == str(r['rate'])]
        assert len(data) >= 2
        def diff(k):
            return float(data[-1][k].replace(',','.')) - float(data[0][k].replace(',','.'))
        r.update(run=path.name, cpu=100*diff('processor_time_ms')/diff('time_ms'),
                 rss_mib=sum(int(i['working_set_bytes']) for i in data)/len(data)/2**20,
                 peak_mib=max(int(i['peak_working_set_bytes']) for i in data)/2**20)
        r.update(r.pop('cost'))
        rows.append(r)
assert len(rows) == 2*len(rates)
with (out / f'velocidades-{version}.csv').open('w',newline='',encoding='utf8') as dst:
    w = csv.DictWriter(dst,fieldnames=rows[0].keys())
    w.writeheader()
    w.writerows(rows)

def fmt(v,n=2):
    return f'{v:.{n}f}'.replace('.',',')
def value(k):
    return median(x[k] for x in records)
def extrema(k):
    return max(x[k] for x in records)
def summary(fields):
    return ' | '.join(fmt(value(k)) for k in fields)
overview = ''
latency = ''
cost = ''
for rate in rates:
    records = [x for x in rows if x['rate']==rate]
    assert len(records)==2
    overview += f"| {rate}× | "+summary(['fps','low','ticks_s','effective','cpu','rss_mib'])+f" | {fmt(extrema('peak_mib'))} |\n"
    latency += f"| {rate}× | "+summary(['p99_ms','refresh_p95_ms'])+f" | {fmt(extrema('pause_ms'))} | {fmt(extrema('max_ms'))} | {extrema('max_pending')} | {extrema('pending')} | {fmt(extrema('limited_s'),3)} |\n"
    cost += f"| {rate}× | "+' | '.join(fmt(value(k),3) for k in
        ['mechanics','radiation','thermal','chemistry','atmosphere','hydrology','climate','last_soil_ms','biomes'])+" |\n"
if version=='142':
    for name in ['overview','latency','cost']:
        globals()[name]=globals()[name].replace('| 0× |','| Turbo |')
print(overview+latency+cost)
(root/f'build/speed-tables-{version}.txt').write_text('\n'.join([overview,latency,cost]),encoding='utf8')
