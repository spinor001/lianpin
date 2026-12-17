import dbus
from dbus.mainloop.glib import DBusGMainLoop
from gi.repository import GLib
DBusGMainLoop(set_as_default=True)
bus=dbus.SessionBus()
svc='org.fcitx.Fcitx5'
def interface(path,name):
    return dbus.Interface(bus.get_object(svc,path),name)
ctrl=interface('/controller',svc.replace('.Fcitx5','.Fcitx.Controller1'))
p,_=interface('/org/freedesktop/portal/inputmethod','org.fcitx.Fcitx.InputMethod1').CreateInputContext([('program','lianpin-test')])
ic=interface(p,'org.fcitx.Fcitx.InputContext1')
commits=[]
cands=[]
def show(*args):
    cands[:]=[str(t) for _,t in args[4]]
ic.connect_to_signal('UpdateClientSideUI',show)
ic.connect_to_signal('CommitString',lambda s:commits.append(str(s)))
ic.SetCapability(1<<39)
ic.FocusIn()
ctrl.Activate()
ctrl.SetCurrentIM('lianpin')
print(ctrl.CurrentInputMethod())
def key(k,mod=0,release=False):
    result=ic.ProcessKeyEvent(ord(k) if isinstance(k,str) else k,0,mod,release,0)
    loop=GLib.MainContext.default()
    while loop.pending(): loop.iteration(False)
    return bool(result)
def typeword(word):
    for ch in word: key(ch)
def shift():
    key(0xffe1)
    key(0xffe1,1,True)
    print("shift",ctrl.CurrentInputMethod())
assert str(ctrl.CurrentInputMethod())=='lianpin'
def expect(word,expected,hint=None):
    typeword(word)
    assert cands[0]==expected,(word,cands)
    key(' ')
    assert commits[-1]==expected,commits[-1]
    if hint: assert cands[0]==hint,cands
    print(word,expected,'→',cands[:4])
expect('nihao','你好','世界')
key('1')
assert commits[-1]=='世界'
expect('zhongguo','中国','人民')
key('2')
assert commits[-1]=='银行'
expect('jintian','今天','天气')
expect('jiqiren','机器人','控制')
expect('rensheng','人生')
assert len(cands)>0
expect('shurufa','输入法','切换')
expect('jintiantianqihenhao','今天天气很好')
expect('nh','你好')
assert not key(' ')
assert not cands
typeword('nihap')
key(0xff08)
key('o')
assert cands[0]=='你好'
key(',')
assert commits[-1]=='你好，'
typeword('hello')
key(0xff0d)
assert commits[-1]=='hello'
typeword('shi')
first=cands[:]
key('=')
assert cands and cands!=first
key('-')
assert cands==first
key(0xff1b)
assert not cands
assert not key('c',4)
shift()
assert str(ctrl.CurrentInputMethod())=='keyboard-us'
assert not key('a')
shift()
assert str(ctrl.CurrentInputMethod())=='lianpin'
expect('nihao','你好')
key(0xff1b)
ic.SetCapability((1<<39)|8)
assert not key('a')
ic.FocusOut()
ic.DestroyIC()
print('PASS')
