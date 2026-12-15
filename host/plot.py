import csv
from pathlib import Path
base=Path(__file__).resolve().parent
rows=list(csv.DictReader((base/'trace.csv').read_text().splitlines()))
assert len(rows)==16
s=['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 940 464" font-family="Arial,sans-serif" fill="#183448"><rect width="940" height="432" rx="14" fill="#f5f8fa"/>']
def txt(x,y,label,size=14,color='#183448'):
    s.append(f'<text x="{x}" y="{y}" font-size="{size}" fill="{color}">{label}</text>')
txt(30,37,'Irrigation control  /  16 simulated samples',23)
txt(168,70,'Raw (%)',15,'#73879b');txt(340,70,'3-point mean (%)',15,'#006f67');txt(595,70,'Fault at 14 resets history',15,'#aa4027')
for v in (20,30,45,55):
    y=300-3.6*v
    txt(120,y+5,v)
    s.append(f'<path d="M156 {y} H913" stroke="#acbfc8" stroke-dasharray="5 5"/>')
for field,color in [('relative_pct','#91a1b7'),('mean_pct','#00796b')]:
    last=None
    for i,r in enumerate(rows):
        x=180+47*i;v=int(r[field]);y=300-3.6*v
        if v<0:last=None;continue
        if last:s.append(f'<path d="M{last} L{x} {y}" stroke="{color}" stroke-width="3"/>')
        s.append(f'<circle cx="{x}" cy="{y}" r="4" fill="{color}"/>')
        last=f'{x} {y}'
for j,(k,label) in enumerate([('naive_pump','Single threshold'),('pump','Mean + hysteresis'),('link_input','Link input')]):
    y=266+36*j
    txt(19,y+17,label)
    for i,r in enumerate(rows):
        c=('#08776f' if j<2 else '#375d94') if int(r[k]) else '#d8e3e9'
        s.append(f'<rect x="{158+47*i}" y="{y}" width="44" height="23" rx="3" fill="{c}"/>')
        if j==2:txt(173+47*i,384,i)
txt(19,384,'Sample');txt(158,416,'Dark = ON / connected      Light = OFF / offline      Inputs are synthetic, not hardware measurements.',13)
s.append('<rect y="432" width="940" height="32" fill="#f5f9fb"/><text x="926" y="454" font-size="16" font-family="Microsoft YaHei, sans-serif" text-anchor="end" opacity=".68" fill="#082d44">张鑫溢 · github.com/zxinyi467-jpg</text>')
(base/'trace.svg').write_text('\n'.join(s+['</svg>']), encoding='utf-8')
