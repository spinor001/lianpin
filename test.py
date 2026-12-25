import os
import re
import sys
import time
from pathlib import Path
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
if sys.argv[1:] == ['restart']:
    expect('fangzhen','方针')
    expect('nihoa','你好')
    expect('jintian','今天','机器人')
    expect('ceshidaoru','测试导入','成功')
    typeword('ceshi')
    assert '册式' in cands and cands[0] != '册式'
    key(0xff1b)
    shift()
    typeword('prog')
    assert cands[0]=='program', cands
    key(0xff1b)
    typeword('hello ')
    typeword('prog')
    assert cands[0]=='programming', cands
    key(0xff1b)
    typeword('rob')
    assert cands[0]=='robotics', cands
    ic.FocusOut()
    ic.DestroyIC()
    print('PASS after Fcitx restart')
    sys.exit()
if os.getenv('LIANPIN_TEST_PACK') == 'fixture':
    typeword('xingyulianpinciku')
    assert '星屿联拼词库' in cands, cands
    key(0xff1b)
elif os.getenv('LIANPIN_TEST_PACK'):
    for code, text in [('dashuju', '大数据'), ('liangzijiuchan', '量子纠缠'),
                       ('kaiyuanxiangmu', '开源项目'), ('tiduxiajiang', '梯度下降')]:
        typeword(code)
        assert text in cands, (code, text, cands)
        key(0xff1b)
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
# Switching with a pending composition commits its literal text exactly once.
for raw in ('nihao', 'hello', 'MuJoCo', 'ros2', "xi'an"):
    before=len(commits)
    typeword(raw)
    shift()
    assert str(ctrl.CurrentInputMethod())=='keyboard-us'
    assert commits[before:]==[raw], (raw,commits[before:])
    assert not cands
    shift()
    assert str(ctrl.CurrentInputMethod())=='lianpin'
    assert commits[before:]==[raw] and not cands
expect('nihao','你好')
before=len(commits)
shift()
shift()
assert len(commits)==before and not cands
typeword('abc')
ic.Reset()
shift()
assert commits[before:]==[]
shift()
typeword('hellox')
key(0xff08)
shift()
assert commits[before:]==['hello']
shift()
before=len(commits)
key(0xffe1)
key('A',1)
key(0xffe1,1,True)
assert str(ctrl.CurrentInputMethod())=='lianpin' and len(commits)==before
key(0xff0d)
assert commits[before:]==['A']
shift()
assert str(ctrl.CurrentInputMethod())=='keyboard-us'
assert not key('a')
assert not key(' ')
def english(prefix):
    for ch in prefix:
        assert not key(ch), ch
    return cands[:]
assert english('py') == []
assert english('th')[0:1] == ['python'], cands
assert key(0xff09) and commits[-1]=='on' and not cands
assert not key(0xff09)
assert english('Hel')[0]=='Hello',cands
assert key(0xff1b) and not cands
assert not key(0xff09)
assert english('PYT')[0]=='PYTHON',cands
assert key(0xff09) and commits[-1]=='HON'
assert english('gith')[0]=='github'
assert not key('1') and not cands
assert english('gith')[0]=='github'
assert not key(0xff08)
assert cands and not key(0xff08) and not cands
assert not key(' ')
before=len(commits)
assert english('compu')[0]=='computer'
assert not key(' ') and not cands and len(commits)==before
assert english('worl')[0]=='world'
assert not key(0xff0d) and not cands
assert english('prog')[0]=='program'
second=cands[1]
assert key(0xff54) and key(0xff09) and commits[-1]==second[4:]
assert english('hel')
assert not key('c',4) and not cands
for flag in (8, 1<<36, 1<<32, 1<<12, 1<<7):
    ic.SetCapability((1<<39)|flag)
    assert not english('pyth') and not key(0xff09)
    assert not english('simulation ')
ic.SetCapability(1<<39)
assert english('pyth')
ic.Reset()
assert not key(0xff09) and not cands
assert english('hel')
ic.FocusOut()
ic.FocusIn()
assert not key(0xff09)
assert english('hel')
key(0xff1b)
for _ in range(3):
    english('program ')
for _ in range(2):
    english('hello programming ')
english('robotics ')
english('zzzzzzqx ')
shift()
assert str(ctrl.CurrentInputMethod())=='lianpin'
expect('nihao','你好')
key(0xff1b)
if sys.argv[1:] == ['first']:
    entries = re.findall(r'\{"([^"]+)", "([^"]+)"\}', Path('terms.h').read_text())
    assert entries
    entries.extend(line.split('=', 1) for line in Path('phrases.txt').read_text().splitlines()
                   if line and not line.startswith('#'))
    for code, text in entries:
        typeword(code.replace("'", ""))
        assert cands[:1] == [text], (code, text, cands[:3])
        key(0xff1b)
    print('Checked', len(entries), 'technical terms, aliases and shortcuts')
    # Test actual keystrokes, including spelling errors across the two languages.
    for spelling, expected in [
        ('zhegeshurufanengwindwos','这个输入法能Windows'),
        ('zhegeshurufanengwindwosma','这个输入法能Windows吗'),
        ('woxiangwenwnekanzhegshurufanengbunyongzaiwindows',
         '我想问问看这个输入法能不能用在Windows'),
        ('woxiangwenwnekanzhegshurufanengbunyongzaiwindwosshangma',
         '我想问问看这个输入法能不能用在Windows上吗'),
        ('zhegeshurufanengzaiwindowsshangyongma','这个输入法能在Windows上用吗'),
        ('nihoawindwos','你好Windows'), ('woyongpyhtonxiedaima','我用Python写代码'),
        ('zaiWindows11shangyongPython','在Windows 11上用Python'),
        ('wozaiwindwosshang','我在Windows上'), ('windwos11','Windows 11'),
        ("wo'yong'windows'kaifa",'我用Windows开发'),
        ('shiyongsshlianjie','使用SSH链接'), ('woyongABCceshi','我用ABC测试'),
        ('women','我们'), ('womenjintianqushanghai','我们今天去上海'),
    ]:
        expect(spelling,expected)
    if Path('/usr/share/fcitx5/spell/en_dict.fscd').is_file():
        expect('wodecomputer','我的computer')
        expect('wodecomptuer','我的computer')
        expect('nihaohello','你好hello')
    typeword('zhegeshurufanengwindwosma')
    key('?',1)
    assert commits[-1]=='这个输入法能Windows吗？', commits[-1]
    typeword('windwos')
    key(0xff0d)
    assert commits[-1]=='windwos'
    typeword('windows11')
    key(0xff08)
    key(0xff08)
    assert cands[:1]==['Windows']
    key(0xff1b)
    for spelling, expected in [
        ('lunzujiqiren','轮足机器人'), ('qianghuaxuexi','强化学习'),
        ('yundongkongzhi','运动控制'), ('jiqirenfangzhen','机器人仿真'),
        ('shiyongros2fangzhen','使用ROS2仿真'), ('mujoco','MuJoCo'),
        ('isaacgym','Isaac Gym'), ('cpp','C++'), ('ROS2','ROS2'),
        ('C++','C++'), ('zaimujocozhongfangzhen','在MuJoCo中仿真'),
        ('shiyongcppkaifa','使用C++开发'), ('woyaozuofangzhen','我要做仿真'),
        ('gongzuofangzhen','工作方针'), ('shiyongisaacgymxunlian','使用Isaac Gym训练'),
        ('lzjqr','轮足机器人'), ('qhxx','强化学习'), ('r2','ROS2'),
    ]:
        expect(spelling,expected)
    for ch in 'C++':
        assert key(ch,1)
    key(' ')
    assert commits[-1]=='C++'
    typeword('ros2')
    key(0xff08)
    assert cands[0]=='ROS'
    key(0xff1b)
    typeword('MuJoCo')
    key(0xff0d)
    assert commits[-1]=='MuJoCo'
    typeword('lunzujiqiren')
    key(',')
    assert commits[-1]=='轮足机器人，'
    for typo in ['nihap','niihao','niho','nihoa','nihoa']:
        typeword(typo)
        assert '你好' in cands[:2], (typo,cands)
        key(str(1+cands.index('你好')))
        assert commits[-1]=='你好'
    for _ in range(2):
        typeword('fangzhen')
        assert '方针' in cands and '仿真' in cands
        key(str(1+cands.index('方针')))
        assert commits[-1]=='方针'
    for _ in range(2):
        expect('jintian','今天')
        expect('jiqiren','机器人')
        key(0xff1b)
    phrases=Path(os.environ['XDG_CONFIG_HOME'])/'lianpin/phrases.txt'
    phrases.write_text('zdy=私人短语\nzdy=备用词\nd2=ROS2 控制器\n无效格式\n')
    expect('zdy','私人短语')
    typeword('zdy')
    key('2')
    assert commits[-1]=='备用词'
    expect('d2','ROS2 控制器')
    phrases.write_text('zdy=修改后\n')
    expect('zdy','修改后')
    key(0xff1b)
    for flag in [8, 1<<36]:
        ic.SetCapability((1<<39)|flag)
        assert not key('a') and not key('1') and not cands
    history=Path(os.environ['XDG_DATA_HOME'])/'lianpin/frequency.tsv'
    for _ in range(45):
        if history.exists() and 'fangzhen\t方针\t2' in history.read_text(): break
        time.sleep(.1)
    assert (history.stat().st_mode & 0o077) == 0
    memory=history.with_name('memory.tsv')
    assert memory.stat().st_mode & 0o077 == 0
    stats=memory.read_text()
    assert 'en\trobotics\t1' in stats and '@hello\tprogramming\t2' in stats
    assert all(word not in stats for word in ('zzzzzzqx','私人短语','备用词','修改后','simulation','pyth\t'))
    saved=history.read_text()
    assert 'fangzhen\t方针\t2' in saved and 'nihoa\t你好\t2' in saved
    assert all(s not in saved for s in ('私人短语','备用词','修改后','hello','ROS2','windwos','Windows','computer'))
ic.FocusOut()
ic.DestroyIC()
print('PASS')
