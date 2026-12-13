from pathlib import Path
import os,sys,subprocess
root=Path(__file__).resolve().parents[1]
code='\n'.join(p.read_text(encoding='utf8') for pattern in ['*.cpp','*.h','providers/*.py','games.tsv'] for p in root.glob(pattern))
assert 'rainmeter' not in code.lower(), 'legacy runtime reference'
manifest = root / 'games.tsv'
if not manifest.exists():
    manifest = root / 'games.example.tsv'
items = manifest.read_text(encoding='utf8').splitlines()
assert items and len(items)==len(set(items))
for line in items:
    title,icon,target,args=line.split('\t');assert (root/'assets'/icon).is_file() and title
    if target.endswith('.lnk'):assert (root/'assets'/target).is_file()
assert all((root/'assets'/p).is_file() for p in ('Emblem.png','Corpo.png','VirtualDesktopAccessor.dll'))
assert 'JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE' in code and 'CREATE_SUSPENDED' in code
assert 'WM_DISPLAYCHANGE' in code and 'ABM_REMOVE' in code
subprocess.run([sys.executable,str(root/'providers/accounts.py'),'--self-test'],check=True)
subprocess.run([root/'Porthex.exe','--self-test'],timeout=20,check=True,
               env={**os.environ,'PORTHEX_PYTHON':sys.executable})
print(f'PASS: {manifest.name}, {len(items)} bindings, assets, provider checks, widget input and worker limits')
