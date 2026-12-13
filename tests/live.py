from pathlib import Path
import time,os,ctypes,subprocess,threading,statistics,sys
import pywintypes,win32api,win32gui as g,win32process as wp,psutil
ctypes.windll.user32.SetProcessDPIAware()
base=Path(__file__).resolve().parents[1]
state=Path(os.environ['LOCALAPPDATA'])/'Porthex/Corpo'
keys=('Calendar','AIAccounts','Games','Field','TopBar')
ws={k:g.FindWindow('Porthex.Corpo',k) for k in keys}
assert all(ws.values()),ws
pids={wp.GetWindowThreadProcessId(h)[1] for h in ws.values()};assert len(pids)==1
app=psutil.Process(pids.pop());assert Path(app.exe())==base/'Porthex.exe'
bounds={k:g.GetWindowRect(h) for k,h in ws.items()};print(bounds)
primary=win32api.GetMonitorInfo(win32api.MonitorFromWindow(ws['TopBar']))
assert primary['Flags'] & 1 and bounds['TopBar']==(0,0,primary['Monitor'][2],36)
assert primary['Work'][1]==36
secondary=win32api.GetMonitorInfo(win32api.MonitorFromWindow(ws['Calendar']))
left,top,right,bottom=secondary['Work']
assert not secondary['Flags'] & 1
assert all(left<=x<r<=right and top<=y<b<=bottom for n,(x,y,r,b) in bounds.items() if n!='TopBar')

def click(k,x,y):
 h=ws[k];point=(y<<16)+x;g.PostMessage(h,513,1,point);time.sleep(.035);t=time.perf_counter();g.PostMessage(h,514,0,point);return t
if 'cursor' in sys.argv:
 import win32con as c
 # Run on an idle desktop with the cards visible and Game Vault on page one.
 arrow,hand=[g.LoadCursor(0,i) for i in (c.IDC_ARROW,c.IDC_HAND)]
 manifest=base/'games.tsv'
 if not manifest.exists():manifest=base/'games.example.tsv'
 next_cursor=hand if len(manifest.read_text(encoding='utf8').splitlines())>11 else arrow
 start=point=g.GetCursorPos()
 assert (win32api.GetTickCount()-win32api.GetLastInputInfo())%2**32>1500, 'desktop in use'
 try:
  for k,x,y,expected in [('Calendar',60,20,arrow),('Calendar',100,90,hand),('Calendar',100,180,arrow),
      ('AIAccounts',60,20,arrow),('AIAccounts',282,19,hand),('AIAccounts',221,60,arrow),
      ('AIAccounts',92,60,arrow),('AIAccounts',92,156,arrow),
      ('Games',33,65,hand),('Games',320,125,arrow),('Games',25,204,arrow),('Games',310,204,next_cursor),
      ('Games',165,204,arrow),('TopBar',151,20,arrow)]:
   assert g.GetCursorPos()==point, 'user moved pointer'
   dest=g.ClientToScreen(ws[k],(x,y));assert g.WindowFromPoint(dest)==ws[k],('obscured',k)
   win32api.SetCursorPos(dest);point=dest;time.sleep(.055)
   _,cursor,pos=g.GetCursorInfo();assert pos==point and cursor==expected,(k,x,y,cursor,expected)
  print('PASS: live arrows and hands on controls, spacing and disabled actions')
 finally:
  if g.GetCursorPos()==point:win32api.SetCursorPos(start)
if 'locks' in sys.argv:
 import win32con as c
 # Exercise the app's own native popup without sending keys to the foreground application.
 for k,h in ws.items():
  pt=g.ClientToScreen(h,(90,20) if k!='Field' else (120,90))
  assert not g.FindWindow('#32768',None), 'another menu is open'
  g.PostMessage(h,c.WM_CONTEXTMENU,h,win32api.MAKELONG(*pt))
  try:
   for _ in range(50):
    m=g.FindWindow('#32768',None)
    if m and wp.GetWindowThreadProcessId(m)[1]==app.pid:break
    time.sleep(.02)
   else:raise AssertionError(('popup not found',k))
   menu=g.SendMessage(m,0x1e1,0,0) # MN_GETHMENU
   label=ctypes.create_unicode_buffer(80)
   ctypes.windll.user32.GetMenuStringW(menu,6,label,len(label),c.MF_BYCOMMAND)
   text=label.value.replace('&','');print(k,text or 'no lock action')
   assert text in ('Lock widget','Unlock widget') if k!='TopBar' else not text
   if text:
    hit=g.SendMessage(h,c.WM_NCHITTEST,0,win32api.MAKELONG(*pt))
    assert hit==(c.HTCAPTION if text=='Lock widget' else c.HTCLIENT)
  finally:
   if m and g.IsWindow(m) and wp.GetWindowThreadProcessId(m)[1]==app.pid:
    g.PostMessage(m,c.WM_KEYDOWN,c.VK_ESCAPE,0);time.sleep(.1)
    assert not g.IsWindow(m)
if 'live' in sys.argv:
 f=state/'accounts.inc';t=f.stat().st_mtime_ns;click('AIAccounts',282,19);click('AIAccounts',282,19);time.sleep(.2)
 click('Field',120,80);time.sleep(.5);assert not any(g.IsWindowVisible(ws[k]) for k in keys[:3]);click('Field',120,80);time.sleep(.4);assert all(g.IsWindowVisible(h) for h in ws.values())
 for _ in range(120):
  if f.stat().st_mtime_ns!=t:break
  time.sleep(.5)
 assert f.stat().st_mtime_ns!=t
 print('Double refresh, focus during job, restore, fresh account snapshot')
 time.sleep(.7)
if 'pace' in sys.argv:
 probe=Path(os.environ['PORTHEX_PACE_PROBE'])
 assert probe.is_absolute() and probe.is_file(), 'Set PORTHEX_PACE_PROBE to a trusted local capture tool'
 for k in keys[:3]:
  x,y,r,b=bounds[k];assert g.WindowFromPoint((x+120,y+90))==ws[k],('obscured',k)
 proc=subprocess.Popen([str(probe),'16'],stdout=subprocess.PIPE,text=True);assert proc.stdout.readline().strip()=='ready';lines=[];reader=threading.Thread(target=lambda:lines.extend(proc.stdout));reader.start();time.sleep(.2);events=[]
 for i in range(8):
  for n,(x,y) in enumerate([(100,90),(110,86),((25 if i%2 else 310),204)]):events.append((n,click(keys[n],x,y)));time.sleep(.55)
 assert proc.wait(10)==0;reader.join();records=[tuple(map(float,s.split(','))) for s in lines];print('Accumulated',sum(f>1 for _,_,f in records))
 for n,k in enumerate(keys[:3]):
  runs=[[round((t-e)*1000,2) for idx,t,f in records if n==idx and e<=t<e+.48] for j,e in events if n==j];deltas=[b-a for r in runs for a,b in zip(r,r[1:])];assert min(map(len,runs))>1,(k,list(map(len,runs)));print(k,'samples',list(map(len,runs)),'p95 gap ms',round(statistics.quantiles(deltas,n=100)[94],2),'over25',sum(x>25 for x in deltas))
if 'idle' in sys.argv:
 print('20 s idle, CPU % machine, MiB RSS',round(app.cpu_percent(20)/psutil.cpu_count(),4),round(app.memory_info().rss/1048576,1))
assert app.is_running() and all(g.IsWindowVisible(h) for h in ws.values())
