import ctypes as c,sys,pathlib
from ctypes import wintypes as w
u=c.windll.user32
k=c.windll.kernel32
pid=int(sys.argv[1])
p=k.OpenProcess(0x1000,False,pid)
buf=c.create_unicode_buffer(4096)
assert p and k.QueryFullProcessImageNameW(p,0,buf,c.byref(w.DWORD(len(buf))))
assert pathlib.Path(buf.value).resolve()==(pathlib.Path(sys.argv[2])/'bin/64bit/obs64.exe').resolve()
@c.WINFUNCTYPE(w.BOOL,w.HWND,w.LPARAM)
def visit(hwnd,_):
    ident=w.DWORD()
    u.GetWindowThreadProcessId(hwnd,c.byref(ident))
    if ident.value==pid:
        u.GetWindowTextW(hwnd,buf,len(buf))
        if 'OBS ' in buf.value and 'ExplosionTest' in buf.value:
            print('Closing test window',hwnd)
            u.PostMessageW(hwnd,16,0,0)
    return True
u.EnumWindows(visit,0)
