"""Keep the virtual desktop extension out of the rendering process."""
import ctypes as c
from ctypes import wintypes as w
from pathlib import Path
import sys


dll=c.WinDLL(str(Path(__file__).resolve().parents[1]/'assets/VirtualDesktopAccessor.dll'))
dll.PinWindow.argtypes = dll.IsPinnedWindow.argtypes = [w.HWND]
user=c.windll.user32
parent=int(sys.argv[1])

@c.WINFUNCTYPE(w.BOOL,w.HWND,w.LPARAM)
def inspect(hwnd,_):
    owner=w.DWORD()
    user.GetWindowThreadProcessId(hwnd,c.byref(owner))
    if owner.value==parent:
        name=c.create_unicode_buffer(128)
        user.GetClassNameW(hwnd,name,128)
        if name.value=='Porthex.Corpo' and not dll.IsPinnedWindow(hwnd):
            dll.PinWindow(hwnd)
    return True

user.EnumWindows(inspect,0)
index=int(sys.argv[2])
if index!=-1:
    if not 0<=index<min(3,dll.GetDesktopCount()) or dll.GoToDesktopNumber(index)!=1:
        raise SystemExit(2)
